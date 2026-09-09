#include "ShadowMapping.h"

#include <cstddef>
#include <functional>

#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Graphics/Graphics.h"

namespace SnowEngine {
struct PushConstants {
    mat4 Model;
    mat4 TransposeInverseModel;
    u32 TotalMeshlets;
    vec3 _padding;
    mat4 LightSpaceMatrix;
};

ShadowMapping::ShadowMapping(u32 resolution, u32 cascadeCount)
    : mResolution(resolution), mCascadeCount(cascadeCount) {
    std::vector<RenderPassAttachment> attachments;
    attachments.push_back({ImageFormat::D32_SFLOAT, ImageLayout::ShaderReadOnly,
                           AttachmentUsage::Depth, true});

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    mShadowFramebuffer.reserve(imageCount * mCascadeCount);
    mShadowMaps.resize(imageCount);

    for (u32 frame = 0; frame < imageCount; frame++) {
        auto [framebuffers, renderPass] = Framebuffer::Create(
            attachments, mResolution, mResolution, 1, mCascadeCount);
        for (auto &framebuffer : framebuffers) {
            mShadowFramebuffer.push_back(
                std::shared_ptr<Framebuffer>(framebuffer));
        }
        mShadowRenderPass = renderPass;

        mShadowMaps[frame] = std::shared_ptr<Texture>(new Texture(
            framebuffers[0]->GetDepthImage(),
            ImageSampler::Create(AddressMode::ClampToBorder, FilterMode::Linear,
                                 BorderColor::OpaqueWhite,
                                 CompareOp::LessOrEqual)));
    }

    Asset<Shader> shadowTaskShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/meshletCuller.task", ShaderStage::Task);
    Asset<Shader> shadowMeshShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/shadow.mesh", ShaderStage::Mesh);

    Settings settings{};
    settings.CullMode = CullMode::None;

    mShadowPipeline = std::unique_ptr<Pipeline>(
        Pipeline::Create({shadowTaskShader, shadowMeshShader},
                         mShadowRenderPass.get(), settings));
}

void FlattenModel(const std::shared_ptr<CommandBuffer> &commandBuffer,
                  const Pipeline *pipeline, const Asset<Model> &model,
                  PushConstants pushConstants, mat4 viewProj) {
    for (const auto &mesh : model->Meshes()) {
        pushConstants.TotalMeshlets = mesh->GetMeshletCount();

        mesh->Bind(commandBuffer, pipeline, viewProj);

        pipeline->PushConstant(commandBuffer, "pc", &pushConstants,
                               sizeof(PushConstants));
        pipeline->DrawMeshTasks(commandBuffer, {mesh->GetMeshletCount(), 1, 1});
    }

    for (const auto &child : model->Children()) {
        FlattenModel(commandBuffer, pipeline, child, pushConstants, viewProj);
    }
}

void ShadowMapping::Render(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           const std::shared_ptr<Scene> &scene,
                           const std::shared_ptr<ICamera> &camera,
                           const DirectionalLight &light) {
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    mShadowPipeline->Bind(commandBuffer,
                          mShadowFramebuffer[frameIndex]->GetExtent(), {0, 0});

    mCascadeData = GetCascadeData(camera, light);

    for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount; cascadeIndex++) {
        mShadowRenderPass->Begin(
            commandBuffer,
            mShadowFramebuffer[frameIndex * mCascadeCount + cascadeIndex],
            {ClearDepthStencilValue{1.0f, 0}});

        scene->ForEach<TransformComponent, ModelComponent>(
            [&](Entity entity, const TransformComponent &transform,
                const ModelComponent &model) {
                PushConstants pushConstants;
                pushConstants.Model = transform.Model();
                pushConstants.TransposeInverseModel =
                    glm::transpose(glm::inverse(transform.Model()));
                pushConstants.LightSpaceMatrix =
                    mCascadeData.lightSpaceMatrices[cascadeIndex];

                FlattenModel(commandBuffer, mShadowPipeline.get(), model.Model,
                             pushConstants,
                             mCascadeData.lightSpaceMatrices[cascadeIndex]);
            });

        mShadowRenderPass->End(commandBuffer);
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