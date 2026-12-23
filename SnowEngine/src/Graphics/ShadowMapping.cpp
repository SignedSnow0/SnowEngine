#include "ShadowMapping.h"

#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/Assets/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Scene.h"
#include "Graphics/GpuCulling.h"
#include "Graphics/GpuScene.h"
#include "Graphics/Material.h"
#include "Graphics/MaterialManager.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
struct ShadowMeshPush {
    mat4 LightSpaceMatrix;
};

void ShadowMapping::EnsureCapacity(u32 frameIndex, u32 imageCount,
                                   u32 drawCount) {
    mShadowDrawBuffers.EnsureCapacity(frameIndex, imageCount, drawCount);
    EnsureResources(imageCount);
}

void ShadowMapping::EnsureResources(u32 imageCount) {
    if (mTaskCameraBuffers.size() < imageCount) {
        mTaskCameraBuffers.resize(imageCount);
    }
    for (u32 f = 0; f < imageCount; f++) {
        if (mTaskCameraBuffers[f].size() < mCascadeCount) {
            mTaskCameraBuffers[f].resize(mCascadeCount);
        }
        for (u32 c = 0; c < mCascadeCount; c++) {
            if (!mTaskCameraBuffers[f][c]) {
                mTaskCameraBuffers[f][c] =
                    std::unique_ptr<UniformBuffer<TaskCameraData>>(
                        UniformBuffer<TaskCameraData>::Create());
            }
        }
    }
    if (mDescriptorSets.size() != mCascadeCount ||
        mAlphaMaskDescriptorSets.size() != mCascadeCount ||
        mInstanceDescriptorImageCount != imageCount) {
        mDescriptorSets.clear();
        mAlphaMaskDescriptorSets.clear();
        for (u32 c = 0; c < mCascadeCount; c++) {
            mDescriptorSets.push_back(std::shared_ptr<DescriptorSet>(
                DescriptorSet::Create(mShadowPipeline.get(), 0, imageCount)));
            mAlphaMaskDescriptorSets.push_back(std::shared_ptr<DescriptorSet>(
                DescriptorSet::Create(mShadowAlphaMaskPipeline.get(), 0,
                                      imageCount)));
        }
        mInstanceDescriptorImageCount = imageCount;
    }
}

ShadowMapping::ShadowMapping(u32 resolution, u32 cascadeCount)
    : mResolution(std::max(1u, resolution)),
      mCascadeCount(std::clamp(cascadeCount, 1u, 4u)) {
    Asset<Shader> shadowTaskShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/meshletCuller.task", ShaderStage::Task);
    Asset<Shader> shadowMeshShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/shadow.mesh", ShaderStage::Mesh);
    Asset<Shader> shadowAlphaFragShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/shadowAlpha.frag", ShaderStage::Fragment);

    PipelineSettings settings{};
    settings.CullMode = CullMode::None;
    settings.DepthClampEnable = true;
    settings.DepthBiasConstant = 0.75f;
    settings.DepthBiasSlope = 1.25f;

    PipelineDynamicInfo dynamicInfo{
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    mShadowPipeline = std::unique_ptr<Pipeline>(Pipeline::CreateDynamic(
        {shadowTaskShader, shadowMeshShader}, dynamicInfo, settings,
        "ShadowPipeline"));

    mShadowAlphaMaskPipeline = std::unique_ptr<Pipeline>(
        Pipeline::CreateDynamic(
            {shadowTaskShader, shadowMeshShader, shadowAlphaFragShader},
            dynamicInfo, settings, "ShadowAlphaMaskPipeline"));
}

ImageSampler *ShadowMapping::GetShadowSampler() const {
    return ImageSampler::Create(AddressMode::ClampToBorder, FilterMode::Linear,
                                BorderColor::OpaqueWhite,
                                CompareOp::LessOrEqual);
}

void ShadowMapping::Render(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           const std::shared_ptr<Scene> &scene,
                           const std::shared_ptr<ICamera> &camera,
                           const DirectionalLight &light, Image *shadowMap,
                           GpuScene *gpuScene, GpuCulling *gpuCulling) {
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();
    u32 imageCount = Application::Get()->GetFrameCount();

    vec3 sceneCenter(0.0f);
    f32 sceneRadius = 0.0f;
    if (scene) {
        ComputeSceneBounds(scene, sceneCenter, sceneRadius);
    }
    mCascadeData = GetCascadeData(camera, light, sceneCenter, sceneRadius);

    if (!scene) {
        for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount;
             ++cascadeIndex) {
            commandBuffer->BeginRendering(
                {
                    .DepthTarget{
                        .Image = shadowMap,
                        .ClearValue = {{1.0f, 0}},
                        .ArrayLayer = cascadeIndex,
                    },
                },
                {mResolution, mResolution}, {0, 0});
            commandBuffer->EndRendering();
        }
        return;
    }

    const b8 useGpuCulling = gpuCulling != nullptr && gpuScene != nullptr;
    u32 cpuOpaqueDrawCount = 0;
    u32 cpuAlphaMaskDrawCount = 0;

    if (!useGpuCulling) {
        // CPU fallback: flatten the scene into opaque and alpha-mask caster lists.
        struct ShadowDrawItem {
            Asset<Mesh> mesh;
            u32 materialIndex;
            mat4 model;
            mat4 transposeInverse;
        };
        std::vector<ShadowDrawItem> opaqueDraws;
        std::vector<ShadowDrawItem> alphaMaskDraws;
        scene->ForEach<TransformComponent, ModelComponent>(
            [&](Entity entity, const TransformComponent &transform,
                const ModelComponent &model) {
                if (!model.Model.IsValid()) {
                    return;
                }
                if (entity.HasComponent<TagComponent>() &&
                    !entity.GetComponent<TagComponent>().Visible) {
                    return;
                }
                const b8 hasWorld =
                    entity.HasComponent<WorldTransformComponent>();
                const mat4 currentModel =
                    hasWorld
                        ? entity.GetComponent<WorldTransformComponent>().Current
                        : transform.LocalMatrix();
                const mat4 transposeInverse =
                    hasWorld ? entity.GetComponent<WorldTransformComponent>()
                                   .InverseTranspose
                             : glm::transpose(glm::inverse(currentModel));
                ModelVisitor::ForEachNodeWithTransform(
                    model.Model, currentModel,
                    [&](const Asset<Model> &node, const mat4 &nodeWorld) {
                        const auto &meshes = node->Meshes();
                        const auto &materials = node->Materials();
                        const u32 count = static_cast<u32>(
                            std::min(meshes.size(), materials.size()));
                        for (u32 i = 0; i < count; ++i) {
                            const auto &mesh = meshes[i];
                            const auto &mat = materials[i];
                            if (!mesh.IsValid() || !mat.IsValid()) {
                                continue;
                            }
                            const AlphaMode mode =
                                mat->GetMaterialSettings().AlphaMode;
                            if (mode == AlphaMode::Blend) {
                                continue;
                            }
                            ShadowDrawItem item{mesh, mat->GetMaterialIndex(),
                                                nodeWorld, transposeInverse};
                            if (mode == AlphaMode::Mask) {
                                alphaMaskDraws.push_back(item);
                            } else {
                                opaqueDraws.push_back(item);
                            }
                        }
                    });
            });

        cpuOpaqueDrawCount = static_cast<u32>(opaqueDraws.size());
        cpuAlphaMaskDrawCount = static_cast<u32>(alphaMaskDraws.size());
        EnsureCapacity(frameIndex, imageCount, cpuOpaqueDrawCount);
        mShadowAlphaMaskDrawBuffers.EnsureCapacity(frameIndex, imageCount,
                                                   cpuAlphaMaskDrawCount);

        auto uploadDraws =
            [frameIndex](const std::vector<ShadowDrawItem> &draws,
                         DrawBufferSet<MeshDrawInstance,
                                       MeshTasksIndirectCommand> &bufSet) {
                if (draws.empty()) {
                    return;
                }
                const u32 n = static_cast<u32>(draws.size());
                std::vector<MeshDrawInstance> instances(n);
                std::vector<MeshTasksIndirectCommand> commands(n);
                for (u32 i = 0; i < n; i++) {
                    instances[i].Model = draws[i].model;
                    instances[i].TransposeInverseModel =
                        draws[i].transposeInverse;
                    instances[i].PrevModel = draws[i].model;
                    instances[i].MeshletCount =
                        draws[i].mesh->GetMeshletCount();
                    instances[i].MaterialIndex = draws[i].materialIndex;
                    instances[i].MeshIndex = draws[i].mesh->GetMeshIndex();
                    commands[i].GroupCountX =
                        (draws[i].mesh->GetMeshletCount() + 31) / 32;
                    commands[i].GroupCountY = 1;
                    commands[i].GroupCountZ = 1;
                }
                bufSet.GetInstance(frameIndex)->Update(instances.data(), 0, n);
                bufSet.GetIndirect(frameIndex)->Update(commands.data(), 0, n);
            };

        uploadDraws(opaqueDraws, mShadowDrawBuffers);
        uploadDraws(alphaMaskDraws, mShadowAlphaMaskDrawBuffers);
    } else {
        // The GPU scene was uploaded once for the frame; only per-cascade
        // resources (UBOs, descriptor sets) are needed here.
        EnsureResources(imageCount);
    }

    StorageBuffer<MeshBufferAddresses> *meshAddresses =
        MeshManager::Get().GetAddressBuffer(frameIndex);
    StorageBuffer<GpuMaterial> *materialsBuffer =
        MaterialManager::Get().GetMaterialsBuffer(frameIndex);
    auto alphaBindlessSet =
        MaterialManager::Get().GetOrCreateBindlessTextureSet(
            mShadowAlphaMaskPipeline.get());

    // Update cascade task cameras and batch all cascade GPU cull dispatches
    // upfront so shadow render passes run back-to-back without interleaved
    // compute-to-graphics pipeline bubbles.
    for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount; cascadeIndex++) {
        mat4 lightSpaceMatrix = mCascadeData.lightSpaceMatrices[cascadeIndex];

        TaskCameraData taskCamera{
            .ViewProj = lightSpaceMatrix,
            .FrustumPlanes = ICamera::ComputeFrustumPlanes(lightSpaceMatrix),
            .CameraPos = vec4(0.0f, 0.0f, 0.0f, 0.0f),
        };
        mTaskCameraBuffers[frameIndex][cascadeIndex]->Update(&taskCamera);

        if (useGpuCulling) {
            const u32 opaqueViewIndex =
                GpuCulling::kFirstCascadeView + cascadeIndex;
            gpuCulling->Record(
                commandBuffer, opaqueViewIndex, frameIndex, lightSpaceMatrix,
                mat4(1.0f), mat4(1.0f), taskCamera.FrustumPlanes, *gpuScene,
                gpuScene->GetEntityCount(), nullptr, {0, 0}, 0, false,
                kGpuEntityFlagOpaque | kGpuEntityFlagOpaqueDoubleSided);

            const u32 maskViewIndex =
                GpuCulling::kFirstCascadeAlphaMaskView + cascadeIndex;
            gpuCulling->Record(
                commandBuffer, maskViewIndex, frameIndex, lightSpaceMatrix,
                mat4(1.0f), mat4(1.0f), taskCamera.FrustumPlanes, *gpuScene,
                gpuScene->GetEntityCount(), nullptr, {0, 0}, 0, false,
                kGpuEntityFlagAlphaMask);
        }
    }

    for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount; cascadeIndex++) {
        mat4 lightSpaceMatrix = mCascadeData.lightSpaceMatrices[cascadeIndex];
        ShadowMeshPush meshPush{.LightSpaceMatrix = lightSpaceMatrix};

        commandBuffer->BeginDebugLabel("Shadow Cascade " +
                                       std::to_string(cascadeIndex));
        commandBuffer->BeginRendering(
            {
                .DepthTarget{
                    .Image = shadowMap,
                    .ClearValue = {{1.0f, 0}},
                    .ArrayLayer = cascadeIndex,
                },
            },
            {mResolution, mResolution}, {0, 0});

        // 1. Opaque shadow casters (fast depth-only mesh shader pipeline).
        {
            StorageBuffer<MeshDrawInstance> *instances = nullptr;
            IndirectBuffer<MeshTasksIndirectCommand> *indirect = nullptr;
            IndirectBuffer<u32> *drawCount = nullptr;
            b8 hasOpaque = false;

            if (useGpuCulling) {
                const u32 viewIndex =
                    GpuCulling::kFirstCascadeView + cascadeIndex;
                instances = gpuCulling->GetDrawInstances(viewIndex, frameIndex);
                indirect = gpuCulling->GetIndirect(viewIndex, frameIndex);
                drawCount = gpuCulling->GetDrawCount(viewIndex, frameIndex);
                hasOpaque = instances && indirect && drawCount;
            } else {
                instances = mShadowDrawBuffers.GetInstance(frameIndex);
                indirect = mShadowDrawBuffers.GetIndirect(frameIndex);
                hasOpaque = cpuOpaqueDrawCount > 0 && instances && indirect;
            }

            if (hasOpaque) {
                mShadowPipeline->Bind(commandBuffer, {mResolution, mResolution},
                                      {0, 0});

                const std::shared_ptr<DescriptorSet> &descriptorSet =
                    mDescriptorSets[cascadeIndex];
                descriptorSet->BindStorageBuffer("DrawInstances", instances,
                                                 frameIndex);
                if (meshAddresses) {
                    descriptorSet->BindStorageBuffer("MeshAddresses",
                                                     meshAddresses, frameIndex);
                }
                descriptorSet->BindUniformBuffer(
                    "TaskCamera",
                    mTaskCameraBuffers[frameIndex][cascadeIndex].get(),
                    frameIndex);

                if (useGpuCulling) {
                    descriptorSet->BindIndirectBuffer(17, drawCount,
                                                      frameIndex);
                } else if (gpuCulling) {
                    if (auto *fallbackStats =
                            gpuCulling->GetFallbackStats(frameIndex)) {
                        descriptorSet->BindIndirectBuffer(17, fallbackStats,
                                                          frameIndex);
                    }
                }

                mShadowPipeline->BindDescriptorSet(commandBuffer, descriptorSet,
                                                   frameIndex);
                mShadowPipeline->PushConstant(commandBuffer, "PushConstants",
                                              &meshPush,
                                              sizeof(ShadowMeshPush));

                if (useGpuCulling) {
                    commandBuffer->DrawMeshTasksIndirectCount(
                        *indirect, indirect->GetCapacity(), *drawCount);
                } else {
                    commandBuffer->DrawMeshTasksIndirect(
                        *indirect, cpuOpaqueDrawCount, 0);
                }
            }
        }

        // 2. Alpha-cutout shadow casters (samples albedo alpha and discards).
        {
            StorageBuffer<MeshDrawInstance> *instances = nullptr;
            IndirectBuffer<MeshTasksIndirectCommand> *indirect = nullptr;
            IndirectBuffer<u32> *drawCount = nullptr;
            b8 hasAlphaMask = false;

            if (useGpuCulling) {
                const u32 viewIndex =
                    GpuCulling::kFirstCascadeAlphaMaskView + cascadeIndex;
                instances = gpuCulling->GetDrawInstances(viewIndex, frameIndex);
                indirect = gpuCulling->GetIndirect(viewIndex, frameIndex);
                drawCount = gpuCulling->GetDrawCount(viewIndex, frameIndex);
                hasAlphaMask = instances && indirect && drawCount;
            } else {
                instances = mShadowAlphaMaskDrawBuffers.GetInstance(frameIndex);
                indirect = mShadowAlphaMaskDrawBuffers.GetIndirect(frameIndex);
                hasAlphaMask =
                    cpuAlphaMaskDrawCount > 0 && instances && indirect;
            }

            if (hasAlphaMask && mShadowAlphaMaskPipeline && materialsBuffer) {
                mShadowAlphaMaskPipeline->Bind(
                    commandBuffer, {mResolution, mResolution}, {0, 0});

                const std::shared_ptr<DescriptorSet> &descriptorSet =
                    mAlphaMaskDescriptorSets[cascadeIndex];
                descriptorSet->BindStorageBuffer("DrawInstances", instances,
                                                 frameIndex);
                if (meshAddresses) {
                    descriptorSet->BindStorageBuffer("MeshAddresses",
                                                     meshAddresses, frameIndex);
                }
                descriptorSet->BindUniformBuffer(
                    "TaskCamera",
                    mTaskCameraBuffers[frameIndex][cascadeIndex].get(),
                    frameIndex);
                descriptorSet->BindStorageBuffer("Materials", materialsBuffer,
                                                 frameIndex);

                if (useGpuCulling) {
                    descriptorSet->BindIndirectBuffer(17, drawCount,
                                                      frameIndex);
                } else if (gpuCulling) {
                    if (auto *fallbackStats =
                            gpuCulling->GetFallbackStats(frameIndex)) {
                        descriptorSet->BindIndirectBuffer(17, fallbackStats,
                                                          frameIndex);
                    }
                }

                mShadowAlphaMaskPipeline->BindDescriptorSet(
                    commandBuffer, descriptorSet, frameIndex);
                if (alphaBindlessSet) {
                    mShadowAlphaMaskPipeline->BindDescriptorSet(
                        commandBuffer, alphaBindlessSet, frameIndex);
                }
                mShadowAlphaMaskPipeline->PushConstant(
                    commandBuffer, "PushConstants", &meshPush,
                    sizeof(ShadowMeshPush));

                if (useGpuCulling) {
                    commandBuffer->DrawMeshTasksIndirectCount(
                        *indirect, indirect->GetCapacity(), *drawCount);
                } else {
                    commandBuffer->DrawMeshTasksIndirect(
                        *indirect, cpuAlphaMaskDrawCount, 0);
                }
            }
        }

        commandBuffer->EndRendering();
        commandBuffer->EndDebugLabel();
    }
}

std::vector<f32>
ShadowMapping::GetCascadeSplitDepths(const std::shared_ptr<ICamera> &camera) {
    f32 nearClip = std::max(camera->GetNearPlane(), 1e-4f);
    f32 farClip = std::max(camera->GetFarPlane(), nearClip + 1e-3f);
    f32 clipRange = farClip - nearClip;

    f32 minZ = nearClip;
    f32 maxZ = nearClip + clipRange;

    f32 range = maxZ - minZ;
    f32 ratio = maxZ / minZ;

    std::vector<f32> cascadeSplits(mCascadeCount);

    for (u32 i = 0; i < mCascadeCount; i++) {
        f32 p = (i + 1) / static_cast<f32>(mCascadeCount);
        f32 log = minZ * std::pow(ratio, p);
        f32 uniform = minZ + range * p;
        f32 d = mSplitLambda * (log - uniform) + uniform;

        cascadeSplits[i] = (d - nearClip) / clipRange;
    }

    return cascadeSplits;
}

std::vector<vec3> ShadowMapping::GetFrustumCornersWorldSpace(
    const std::shared_ptr<ICamera> &camera, f32 splitDist, f32 lastSplitDist) {
    // Main camera uses Reversed-Z (near = 1.0, far = 0.0).
    std::vector<vec3> frustumCorners = {
        vec3(-1.0f, 1.0f, 1.0f), vec3(1.0f, 1.0f, 1.0f),
        vec3(1.0f, -1.0f, 1.0f), vec3(-1.0f, -1.0f, 1.0f),
        vec3(-1.0f, 1.0f, 0.0f), vec3(1.0f, 1.0f, 0.0f),
        vec3(1.0f, -1.0f, 0.0f), vec3(-1.0f, -1.0f, 0.0f),
    };

    glm::mat4 invCam =
        glm::inverse(camera->GetProjectionMatrix() * camera->GetViewMatrix());
    for (uint32_t j = 0; j < 8; j++) {
        glm::vec4 invCorner = invCam * glm::vec4(frustumCorners[j], 1.0f);
        frustumCorners[j] = invCorner / invCorner.w;
    }

    for (uint32_t j = 0; j < 4; j++) {
        glm::vec3 dist = frustumCorners[j + 4] - frustumCorners[j];
        frustumCorners[j + 4] = frustumCorners[j] + (dist * splitDist);
        frustumCorners[j] = frustumCorners[j] + (dist * lastSplitDist);
    }

    return frustumCorners;
}

CascadeData
ShadowMapping::GetCascadeData(const std::shared_ptr<ICamera> &camera,
                              const DirectionalLight &light,
                              const vec3 &sceneCenter, f32 sceneRadius) {
    CascadeData cascades{};

    const f32 nearClip = std::max(camera->GetNearPlane(), 1e-4f);
    const f32 farClip = std::max(camera->GetFarPlane(), nearClip + 1e-3f);
    const f32 clipRange = farClip - nearClip;

    const std::vector<f32> cascadeSplits = GetCascadeSplitDepths(camera);
    const f32 dirLen = glm::length(light.Direction);
    const vec3 lightDir =
        dirLen > 1e-5f ? (-light.Direction / dirLen) : vec3(0.0f, 1.0f, 0.0f);

    f32 lastSplitDist = 0.0f;
    for (u32 i = 0; i < mCascadeCount; i++) {
        const f32 splitDist = cascadeSplits[i];

        const std::vector<vec3> frustumCorners =
            GetFrustumCornersWorldSpace(camera, splitDist, lastSplitDist);

        vec3 frustumCenter(0.0f);
        for (u32 j = 0; j < 8; j++) {
            frustumCenter += frustumCorners[j];
        }
        frustumCenter /= 8.0f;

        f32 radius = 0.0f;
        for (u32 j = 0; j < 8; j++) {
            radius = glm::max(radius,
                              glm::length(frustumCorners[j] - frustumCenter));
        }
        radius = std::ceil(radius * 16.0f) / 16.0f;

        // Casters between the sun and the visible slice (roofs, ceilings,
        // overhangs) must still be rasterised into the shadow map. Extend the
        // light-space near plane towards the light until it covers the whole
        // scene bounds. The light-space origin sits `radius` towards the sun
        // from the cascade centre, so the depth range grows accordingly.
        const f32 towardLight =
            glm::dot(sceneCenter - frustumCenter, lightDir) + sceneRadius;
        const f32 casterExtent =
            sceneRadius > 0.0f ? glm::max(0.0f, towardLight - radius) : 0.0f;
        const f32 lightDepthRange = 2.0f * radius + casterExtent;

        // A sun exactly overhead makes the default up vector parallel to the
        // view direction and produces a degenerate view matrix.
        vec3 up(0.0f, 1.0f, 0.0f);
        if (glm::abs(glm::dot(lightDir, up)) > 0.999f) {
            up = glm::vec3(0.0f, 0.0f, 1.0f);
        }

        mat4 lightView =
            glm::lookAt(frustumCenter + lightDir * radius, frustumCenter, up);

        // Snap the light-space projection to whole shadow texels so it does
        // not swim when the camera moves. The reference must be a world-fixed
        // point (here the origin): the cascade centre always maps to the view
        // centre, so snapping it would be a no-op.
        if (mResolution > 0 && radius > 0.0f) {
            const f32 texelSize =
                (2.0f * radius) / static_cast<f32>(mResolution);
            const vec4 originLightSpace =
                lightView * vec4(0.0f, 0.0f, 0.0f, 1.0f);
            const vec3 snapDelta(
                std::floor(originLightSpace.x / texelSize) * texelSize -
                    originLightSpace.x,
                std::floor(originLightSpace.y / texelSize) * texelSize -
                    originLightSpace.y,
                0.0f);
            lightView = glm::translate(mat4(1.0f), snapDelta) * lightView;
        }

        const mat4 lightProjection = glm::ortho(
            -radius, radius, -radius, radius, -casterExtent, 2.0f * radius);

        cascades.lightSpaceMatrices[i] = lightProjection * lightView;
        cascades.cascadeParams[i] =
            vec4((nearClip + splitDist * clipRange) * -1.0f, 2.0f * radius,
                 lightDepthRange, static_cast<f32>(mResolution));

        lastSplitDist = splitDist;
    }

    return cascades;
}

b8 ShadowMapping::ComputeSceneBounds(const std::shared_ptr<Scene> &scene,
                                     vec3 &sceneCenter,
                                     f32 &sceneRadius) const {
    vec3 boundsMin(std::numeric_limits<f32>::max());
    vec3 boundsMax(std::numeric_limits<f32>::lowest());
    b8 hasBounds = false;

    scene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            if (!model.Model.IsValid()) {
                return;
            }
            if (entity.HasComponent<TagComponent>() &&
                !entity.GetComponent<TagComponent>().Visible) {
                return;
            }
            const mat4 currentModel =
                entity.HasComponent<WorldTransformComponent>()
                    ? entity.GetComponent<WorldTransformComponent>().Current
                    : transform.LocalMatrix();
            ModelVisitor::ForEachNodeWithTransform(
                model.Model, currentModel,
                [&](const Asset<Model> &node, const mat4 &nodeWorld) {
                    // Longest model column so non-uniform scales never
                    // under-estimate the world-space radius.
                    const f32 scale =
                        glm::max(glm::length(vec3(nodeWorld[0])),
                                 glm::max(glm::length(vec3(nodeWorld[1])),
                                          glm::length(vec3(nodeWorld[2]))));
                    for (const auto &mesh : node->Meshes()) {
                        if (!mesh.IsValid()) {
                            continue;
                        }
                        const vec4 localBounds = mesh->GetBounds();
                        if (localBounds.w <= 0.0f) {
                            continue;
                        }

                        const vec3 worldCenter =
                            vec3(nodeWorld * vec4(vec3(localBounds), 1.0f));
                        const vec3 extent(localBounds.w * scale);

                        boundsMin = glm::min(boundsMin, worldCenter - extent);
                        boundsMax = glm::max(boundsMax, worldCenter + extent);
                        hasBounds = true;
                    }
                });
        });

    if (!hasBounds) {
        return false;
    }

    sceneCenter = (boundsMin + boundsMax) * 0.5f;
    sceneRadius = glm::length((boundsMax - boundsMin) * 0.5f);
    return true;
}
} // namespace SnowEngine