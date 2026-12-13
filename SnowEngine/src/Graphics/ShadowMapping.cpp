#include "ShadowMapping.h"

#include <cstddef>
#include <functional>

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/ICamera.h"
#include "Core/Scene.h"
#include "Graphics/GpuCulling.h"
#include "Graphics/GpuScene.h"
#include "Graphics/Mesh.h"
#include "Graphics/MeshManager.h"
#include "Graphics/Model.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Pipeline.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Shader.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
struct ShadowMeshPush {
    mat4 LightSpaceMatrix;
};

void ShadowMapping::EnsureCapacity(u32 frameIndex, u32 imageCount,
                                   u32 drawCount) {
    mShadowDrawBuffers.EnsureCapacity(frameIndex, imageCount, drawCount);
    EnsureResources(frameIndex, imageCount);
}

void ShadowMapping::EnsureResources(u32 frameIndex, u32 imageCount) {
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
        mInstanceDescriptorImageCount != imageCount) {
        mDescriptorSets.clear();
        for (u32 c = 0; c < mCascadeCount; c++) {
            mDescriptorSets.push_back(std::shared_ptr<DescriptorSet>(
                DescriptorSet::Create(mShadowPipeline.get(), 0, imageCount)));
        }
        mInstanceDescriptorImageCount = imageCount;
    }
}

ShadowMapping::ShadowMapping(u32 resolution, u32 cascadeCount)
    : mResolution(resolution), mCascadeCount(cascadeCount) {
    std::vector<RenderPassAttachment> attachments;
    attachments.push_back({ImageFormat::D32_SFLOAT, ImageLayout::ShaderReadOnly,
                           AttachmentUsage::Depth, true});

    Asset<Shader> shadowTaskShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/meshletCuller.task", ShaderStage::Task);
    Asset<Shader> shadowMeshShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/shadow.mesh", ShaderStage::Mesh);

    PipelineSettings settings{};
    settings.CullMode = CullMode::None;

    PipelineDynamicInfo dynamicInfo{
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    mShadowPipeline = std::unique_ptr<Pipeline>(Pipeline::CreateDynamic(
        {shadowTaskShader, shadowMeshShader}, dynamicInfo, settings));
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
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    mCascadeData = GetCascadeData(camera, light);

    if (!scene) {
        return;
    }

    const b8 useGpuCulling = gpuCulling != nullptr && gpuScene != nullptr;
    u32 cpuDrawCount = 0;

    if (!useGpuCulling) {
        // CPU fallback: flatten the scene and build one full draw list shared
        // by every cascade.
        struct ShadowDrawItem {
            Asset<Mesh> mesh;
            mat4 model;
            mat4 transposeInverse;
        };
        std::vector<ShadowDrawItem> draws;
        scene->ForEach<TransformComponent, ModelComponent>(
            [&](Entity entity, const TransformComponent &transform,
                const ModelComponent &model) {
                const mat4 currentModel = transform.Model();
                const mat4 transposeInverse =
                    glm::transpose(glm::inverse(currentModel));
                auto meshes = ModelVisitor::TraverseModel<Asset<Mesh>>(
                    model.Model,
                    [](const Asset<Model> &m) -> std::vector<Asset<Mesh>> {
                        return m->Meshes();
                    });
                for (const auto &mesh : meshes) {
                    draws.push_back({mesh, currentModel, transposeInverse});
                }
            });

        cpuDrawCount = static_cast<u32>(draws.size());
        EnsureCapacity(frameIndex, imageCount, cpuDrawCount);

        if (cpuDrawCount > 0) {
            std::vector<MeshDrawInstance> instances(cpuDrawCount);
            std::vector<MeshTasksIndirectCommand> commands(cpuDrawCount);
            for (u32 i = 0; i < cpuDrawCount; i++) {
                instances[i].Model = draws[i].model;
                instances[i].TransposeInverseModel = draws[i].transposeInverse;
                instances[i].PrevModel = draws[i].model;
                instances[i].MeshletCount = draws[i].mesh->GetMeshletCount();
                instances[i].MaterialIndex = 0;
                instances[i].MeshIndex = draws[i].mesh->GetMeshIndex();
                instances[i]._padding = 0;
                commands[i].GroupCountX =
                    (draws[i].mesh->GetMeshletCount() + 31) / 32;
                commands[i].GroupCountY = 1;
                commands[i].GroupCountZ = 1;
            }
            mShadowDrawBuffers.GetInstance(frameIndex)
                ->Update(instances.data(), 0, cpuDrawCount);
            mShadowDrawBuffers.GetIndirect(frameIndex)
                ->Update(commands.data(), 0, cpuDrawCount);
        }
    } else {
        // The GPU scene was uploaded once for the frame; only per-cascade
        // resources (UBOs, descriptor sets) are needed here.
        EnsureResources(frameIndex, imageCount);
    }

    StorageBuffer<MeshBufferAddresses> *meshAddresses =
        MeshManager::Get().GetAddressBuffer();

    mShadowPipeline->Bind(commandBuffer, {mResolution, mResolution}, {0, 0});

    for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount; cascadeIndex++) {
        mat4 lightSpaceMatrix = mCascadeData.lightSpaceMatrices[cascadeIndex];

        TaskCameraData taskCamera{
            .ViewProj = lightSpaceMatrix,
            .FrustumPlanes = ICamera::ComputeFrustumPlanes(lightSpaceMatrix),
        };
        mTaskCameraBuffers[frameIndex][cascadeIndex]->Update(&taskCamera);

        StorageBuffer<MeshDrawInstance> *instances = nullptr;
        IndirectBuffer<MeshTasksIndirectCommand> *indirect = nullptr;
        IndirectBuffer<u32> *drawCount = nullptr;

        if (useGpuCulling) {
            u32 viewIndex = GpuCulling::kFirstCascadeView + cascadeIndex;
            gpuCulling->Record(commandBuffer, viewIndex, frameIndex,
                               lightSpaceMatrix, mat4(1.0f), mat4(1.0f),
                               taskCamera.FrustumPlanes, *gpuScene,
                               gpuScene->GetEntityCount(), nullptr, {0, 0},
                               0, false);
            instances = gpuCulling->GetDrawInstances(viewIndex, frameIndex);
            indirect = gpuCulling->GetIndirect(viewIndex, frameIndex);
            drawCount = gpuCulling->GetDrawCount(viewIndex, frameIndex);
            if (!instances || !indirect || !drawCount) {
                continue;
            }
        } else {
            instances = mShadowDrawBuffers.GetInstance(frameIndex);
            indirect = mShadowDrawBuffers.GetIndirect(frameIndex);
            if (cpuDrawCount == 0) {
                continue;
            }
        }

        const std::shared_ptr<DescriptorSet> &descriptorSet =
            mDescriptorSets[cascadeIndex];
        descriptorSet->BindStorageBuffer("DrawInstances", instances,
                                         frameIndex);
        if (meshAddresses) {
            descriptorSet->BindStorageBuffer("MeshAddresses", meshAddresses,
                                             frameIndex);
        }
        descriptorSet->BindUniformBuffer(
            "TaskCamera", mTaskCameraBuffers[frameIndex][cascadeIndex].get(),
            frameIndex);

        // The task shader always records exact meshlet/vertex counters into
        // binding 17, so it must point at this cascade's count buffer under
        // GPU culling or at a throwaway buffer on the CPU path.
        if (useGpuCulling) {
            descriptorSet->BindIndirectBuffer(17, drawCount, frameIndex);
        } else if (gpuCulling) {
            if (auto *fallbackStats = gpuCulling->GetFallbackStats(frameIndex)) {
                descriptorSet->BindIndirectBuffer(17, fallbackStats,
                                                  frameIndex);
            }
        }

        mShadowPipeline->BindDescriptorSet(commandBuffer, descriptorSet,
                                           frameIndex);

        ShadowMeshPush meshPush{.LightSpaceMatrix = lightSpaceMatrix};
        mShadowPipeline->PushConstant(commandBuffer, "PushConstants", &meshPush,
                                      sizeof(ShadowMeshPush));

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

        if (useGpuCulling) {
            commandBuffer->DrawMeshTasksIndirectCount(
                *indirect, indirect->GetCapacity(), *drawCount);
        } else {
            commandBuffer->DrawMeshTasksIndirect(*indirect, cpuDrawCount, 0);
        }

        commandBuffer->EndRendering();
        commandBuffer->EndDebugLabel();
    }
}

std::vector<f32>
ShadowMapping::GetCascadeSplitDepths(const std::shared_ptr<ICamera> &camera) {
    f32 nearClip = camera->GetNearPlane();
    f32 farClip = camera->GetFarPlane();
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
    std::vector<vec3> frustumCorners = {
        vec3(-1.0f, 1.0f, 0.0f), vec3(1.0f, 1.0f, 0.0f),
        vec3(1.0f, -1.0f, 0.0f), vec3(-1.0f, -1.0f, 0.0f),
        vec3(-1.0f, 1.0f, 1.0f), vec3(1.0f, 1.0f, 1.0f),
        vec3(1.0f, -1.0f, 1.0f), vec3(-1.0f, -1.0f, 1.0f),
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
                              const DirectionalLight &light) {
    CascadeData cascades;

    f32 farClip = camera->GetFarPlane();
    f32 nearClip = camera->GetNearPlane();
    f32 clipRange = farClip - nearClip;

    f32 minZ = nearClip;
    f32 maxZ = nearClip + clipRange;

    f32 range = maxZ - minZ;
    f32 ratio = maxZ / minZ;

    std::vector<f32> cascadeSplits = GetCascadeSplitDepths(camera);

    f32 lastSplitDist = 0.0;
    for (u32 i = 0; i < mCascadeCount; i++) {
        f32 splitDist = cascadeSplits[i];

        std::vector<vec3> frustumCorners =
            GetFrustumCornersWorldSpace(camera, splitDist, lastSplitDist);

        glm::vec3 frustumCenter = glm::vec3(0.0f);
        for (u32 j = 0; j < 8; j++) {
            frustumCenter += frustumCorners[j];
        }
        frustumCenter /= 8.0f;

        f32 radius = 0.0f;
        for (u32 j = 0; j < 8; j++) {
            f32 distance = glm::length(frustumCorners[j] - frustumCenter);
            radius = glm::max(radius, distance);
        }
        radius = std::ceil(radius * 16.0f) / 16.0f;

        vec3 maxExtents = glm::vec3(radius);
        vec3 minExtents = -maxExtents;

        vec3 lightDir = glm::normalize(-light.Direction);
        mat4 lightView =
            glm::lookAt(frustumCenter + lightDir * -minExtents.z, frustumCenter,
                        glm::vec3(0.0f, 1.0f, 0.0f));
        mat4 lightProjection =
            glm::ortho(minExtents.x, maxExtents.x, minExtents.y, maxExtents.y,
                       0.0f, maxExtents.z - minExtents.z);

        cascades.lightSpaceMatrices[i] = lightProjection * lightView;
        cascades.cascadeWorldSize[i] = 2.0f * radius;

        cascades.splitDepths[i].x =
            (camera->GetNearPlane() + splitDist * clipRange) * -1.0f;
        cascades.splitDepths[i].y = 0.0f;
        cascades.splitDepths[i].z = 0.0f;
        cascades.splitDepths[i].w = 0.0f;

        lastSplitDist = cascadeSplits[i];
    }

    return cascades;
}
} // namespace SnowEngine