#include "ShadowMapping.h"

#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Graphics/Graphics.h"

namespace SnowEngine {
std::vector<f32> GetSplitDepths(const std::shared_ptr<ICamera> &camera,
                                f32 lambda) {
    static constexpr u32 CASCADE_COUNT = 4;

    f32 nearClip = camera->GetNearPlane();
    f32 farClip = camera->GetFarPlane();
    f32 clipRange = farClip - nearClip;

    f32 minZ = nearClip;
    f32 maxZ = nearClip + clipRange;

    f32 range = maxZ - minZ;
    f32 ratio = maxZ / minZ;

    std::vector<f32> cascadeSplits(CASCADE_COUNT);

    for (u32 i = 0; i < CASCADE_COUNT; i++) {
        f32 p = (i + 1) / static_cast<f32>(CASCADE_COUNT);
        f32 log = minZ * std::pow(ratio, p);
        f32 uniform = minZ + range * p;
        f32 d = lambda * (log - uniform) + uniform;

        cascadeSplits[i] = d;
    }

    return cascadeSplits;
}

std::vector<vec3>
GetFrustumCornersWorldSpace(const std::shared_ptr<ICamera> &camera,
                            f32 nearPlane, f32 farPlane) {
    mat4 proj = camera->GetProjectionMatrix();
    f32 range = farPlane - nearPlane;

    proj[2][2] = -(farPlane + nearPlane) / range;
    proj[3][2] = -2.0f * farPlane * nearPlane / range;

    mat4 invCam = glm::inverse(proj * camera->GetViewMatrix());

    std::vector<vec4> clipCoords = {
        {-1, -1, -1, 1}, {1, -1, -1, 1}, {1, 1, -1, 1}, {-1, 1, -1, 1},
        {-1, -1, 1, 1},  {1, -1, 1, 1},  {1, 1, 1, 1},  {-1, 1, 1, 1},
    };

    std::vector<vec3> frustumCorners;
    frustumCorners.reserve(8);
    for (auto &corner : clipCoords) {
        vec4 invCorner = invCam * corner;
        frustumCorners.push_back(invCorner / invCorner.w);
    }

    return frustumCorners;
}

CascadeData UpdateCascades(const std::shared_ptr<ICamera> &camera,
                           const DirectionalLight &light) {
    static constexpr u32 SHADOW_MAP_CASCADE_COUNT = 4;
    static constexpr f32 cascadeSplitLambda = 0.95f;

    CascadeData cascades;

    float cascadeSplits[SHADOW_MAP_CASCADE_COUNT];

    float nearClip = camera->GetNearPlane();
    float farClip = camera->GetFarPlane();
    float clipRange = farClip - nearClip;

    float minZ = nearClip;
    float maxZ = nearClip + clipRange;

    float range = maxZ - minZ;
    float ratio = maxZ / minZ;

    // Calculate split depths based on view camera frustum
    // Based on method presented in
    // https://developer.nvidia.com/gpugems/GPUGems3/gpugems3_ch10.html
    for (uint32_t i = 0; i < SHADOW_MAP_CASCADE_COUNT; i++) {
        float p = (i + 1) / static_cast<float>(SHADOW_MAP_CASCADE_COUNT);
        float log = minZ * std::pow(ratio, p);
        float uniform = minZ + range * p;
        float d = cascadeSplitLambda * (log - uniform) + uniform;
        cascadeSplits[i] = (d - nearClip) / clipRange;
    }

    // Calculate orthographic projection matrix for each cascade
    float lastSplitDist = 0.0;
    for (uint32_t i = 0; i < SHADOW_MAP_CASCADE_COUNT; i++) {
        float splitDist = cascadeSplits[i];

        glm::vec3 frustumCorners[8] = {
            glm::vec3(-1.0f, 1.0f, 0.0f), glm::vec3(1.0f, 1.0f, 0.0f),
            glm::vec3(1.0f, -1.0f, 0.0f), glm::vec3(-1.0f, -1.0f, 0.0f),
            glm::vec3(-1.0f, 1.0f, 1.0f), glm::vec3(1.0f, 1.0f, 1.0f),
            glm::vec3(1.0f, -1.0f, 1.0f), glm::vec3(-1.0f, -1.0f, 1.0f),
        };

        // Project frustum corners into world space
        glm::mat4 invCam = glm::inverse(camera->GetProjectionMatrix() *
                                        camera->GetViewMatrix());
        for (uint32_t j = 0; j < 8; j++) {
            glm::vec4 invCorner = invCam * glm::vec4(frustumCorners[j], 1.0f);
            frustumCorners[j] = invCorner / invCorner.w;
        }

        for (uint32_t j = 0; j < 4; j++) {
            glm::vec3 dist = frustumCorners[j + 4] - frustumCorners[j];
            frustumCorners[j + 4] = frustumCorners[j] + (dist * splitDist);
            frustumCorners[j] = frustumCorners[j] + (dist * lastSplitDist);
        }

        // Get frustum center
        glm::vec3 frustumCenter = glm::vec3(0.0f);
        for (uint32_t j = 0; j < 8; j++) {
            frustumCenter += frustumCorners[j];
        }
        frustumCenter /= 8.0f;

        float radius = 0.0f;
        for (uint32_t j = 0; j < 8; j++) {
            float distance = glm::length(frustumCorners[j] - frustumCenter);
            radius = glm::max(radius, distance);
        }
        radius = std::ceil(radius * 16.0f) / 16.0f;

        glm::vec3 maxExtents = glm::vec3(radius);
        glm::vec3 minExtents = -maxExtents;

        glm::vec3 lightDir = glm::normalize(-light.Direction);
        glm::mat4 lightView =
            glm::lookAt(frustumCenter + lightDir * -minExtents.z, frustumCenter,
                        glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 lightProjection =
            glm::ortho(minExtents.x, maxExtents.x, minExtents.y, maxExtents.y,
                       0.0f, maxExtents.z - minExtents.z);
        cascades.splitDepths[i].x =
            (camera->GetNearPlane() + splitDist * clipRange) * -1.0f;
        cascades.lightSpaceMatrices[i] = lightProjection * lightView;

        lastSplitDist = cascadeSplits[i];
    }

    return cascades;
}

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

    Asset<Shader> shadowVertexShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/shadow.vert", ShaderStage::Vertex);

    Settings settings{};
    settings.CullMode = CullMode::None;

    mShadowPipeline = std::unique_ptr<Pipeline>(Pipeline::Create(
        {shadowVertexShader}, mShadowRenderPass.get(), settings));
}

void ShadowMapping::Render(const std::shared_ptr<CommandBuffer> &commandBuffer,
                           const std::shared_ptr<Scene> &scene,
                           const std::shared_ptr<ICamera> &camera,
                           const DirectionalLight &light) {
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    mShadowPipeline->Bind(commandBuffer,
                          mShadowFramebuffer[frameIndex]->GetExtent(), {0, 0});

    mCascadeData = UpdateCascades(camera, light);

    for (u32 cascadeIndex = 0; cascadeIndex < mCascadeCount; cascadeIndex++) {
        mShadowRenderPass->Begin(
            commandBuffer,
            mShadowFramebuffer[frameIndex * mCascadeCount + cascadeIndex],
            {ClearDepthStencilValue{1.0f, 0}});

        scene->ForEach<TransformComponent, ModelComponent>(
            [&](Entity entity, const TransformComponent &transform,
                const ModelComponent &model) {
                mat4 modelMatrix = transform.Model();

                struct PushConstants {
                    mat4 Model;
                    mat4 LightSpaceMatrix;
                } pushConstants;
                pushConstants.Model = modelMatrix;
                pushConstants.LightSpaceMatrix =
                    mCascadeData.lightSpaceMatrices[cascadeIndex];

                mShadowPipeline->PushConstant(commandBuffer, "data",
                                              &pushConstants,
                                              sizeof(PushConstants));

                model.Model->Draw(commandBuffer, true, false);
            });

        mShadowRenderPass->End(commandBuffer);
    }
}
} // namespace SnowEngine