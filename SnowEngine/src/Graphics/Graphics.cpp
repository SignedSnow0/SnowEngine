#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
struct DrawData {
    Asset<Pipeline> pipeline;
    Asset<Material> material;
    Asset<Mesh> mesh;

    struct PushConstants {
        mat4 Model;
        mat4 TransposeInverseModel;
    } pushConstants;
};

void SortDrawData(std::vector<DrawData> &drawData) {
    std::sort(drawData.begin(), drawData.end(),
              [](const DrawData &a, const DrawData &b) {
                  if (a.pipeline.GetId() != b.pipeline.GetId())
                      return a.pipeline.GetId() < b.pipeline.GetId();
                  if (a.material.GetId() != b.material.GetId())
                      return a.material.GetId() < b.material.GetId();
                  return a.mesh.GetId() < b.mesh.GetId();
              });
}

void DrawMinBindings(std::shared_ptr<CommandBuffer> &commandBuffer,
                     const std::shared_ptr<DescriptorSet> &descriptorSet,
                     const std::vector<DrawData> &drawData) {
    Asset<Pipeline> currentPipeline;
    Asset<Material> currentMaterial;
    Asset<Mesh> currentMesh;

    for (const DrawData &data : drawData) {
        if (data.pipeline != currentPipeline) {
            currentPipeline = data.pipeline;

            currentPipeline->Bind(commandBuffer,
                                  Application::Get()->GetSurface()->GetExtent(),
                                  {0, 0});

            currentPipeline->BindDescriptorSet(commandBuffer, descriptorSet);
        }

        if (data.material != currentMaterial) {
            currentMaterial = data.material;

            currentMaterial->Bind(commandBuffer);
        }

        if (data.mesh != currentMesh) {
            currentMesh = data.mesh;

            currentMesh->Bind(commandBuffer);
        }

        currentPipeline->PushConstant(commandBuffer, "pushConstants",
                                      &data.pushConstants,
                                      sizeof(DrawData::PushConstants));

        currentMesh->Draw(commandBuffer);
    }
}

void FlattenModel(const Asset<Model> &model, const mat4 &parentTransform,
                  std::vector<DrawData> &drawList) {
    const auto &meshes = model->Meshes();
    const auto &materials = model->Materials();
    const auto &children = model->Children();

    for (u32 i = 0; i < meshes.size(); ++i) {
        const auto &mesh = meshes[i];
        const auto &material = materials[i];
        const auto &pipeline = material->GetPipeline();

        DrawData cmd =
            DrawData{pipeline, material, mesh,
                     DrawData::PushConstants{
                         parentTransform,
                         glm::transpose(glm::inverse(parentTransform))}};

        drawList.push_back(cmd);
    }

    for (const auto &child : children) {
        FlattenModel(child, parentTransform, drawList);
    }
}

Graphics::Graphics(SceneResizedEvent *framebufferResizedEvent)
    : mFramebufferResizedEvent(framebufferResizedEvent) {}

void Graphics::OnAttach() {
    uint32_t imageCount = Application::Get()->GetSurface()->GetImageCount();
    uvec2 framebufferSize = Application::Get()->GetSurface()->GetExtent();

    auto [framebuffers, renderPass] = SnowEngine::Framebuffer::Create(
        framebufferSize.x, framebufferSize.y,
        SnowEngine::ImageFormat::R16G16B16A16_SFLOAT,
        SnowEngine::ImageFormat::D32_SFLOAT, imageCount);
    mRenderPass = renderPass;
    mFramebuffers.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        mFramebuffers[i] =
            std::shared_ptr<SnowEngine::Framebuffer>(framebuffers[i]);
    }

    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    std::shared_ptr<Vulkan::VkCore> core =
        SnowEngine::Application::Get()->GetGraphicsCore();

    mCameraUniformBuffer =
        std::unique_ptr<UniformBuffer<Camera>>(UniformBuffer<Camera>::Create());
    mCameraFragUniformBuffer = std::unique_ptr<UniformBuffer<glm::vec3>>(
        UniformBuffer<glm::vec3>::Create());

    Asset<Shader> skyVertexShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.vert", ShaderStage::Vertex);
    Asset<Shader> skyFragmentShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.frag", ShaderStage::Fragment);

    Settings skySettings;
    skySettings.CullMode = CullMode::None;
    skySettings.DepthTest = DepthTest::LessEqual;
    skySettings.DepthWrite = DepthWrite::None;
    skySettings.VertexType = new Vulkan::EmptyVertex();

    Pipeline *skyPipeline = Pipeline::Create(
        {skyVertexShader, skyFragmentShader}, mRenderPass.get(), skySettings);
    mSkyPipeline = std::shared_ptr<Pipeline>(std::move(skyPipeline));

    mSkyUniformBuffer = std::unique_ptr<UniformBuffer<SkySettings>>(
        UniformBuffer<SkySettings>::Create());
    mSkyDescriptorSet = std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
        mSkyPipeline.get(), 0,
        Application::Get()->GetSurface()->GetImageCount()));

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mSkyDescriptorSet->BindUniformBuffer("SkySettings",
                                             mSkyUniformBuffer.get(), i);
    }

    Asset<Shader> bloomDownsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomDownsample.comp", ShaderStage::Compute);
    Asset<Shader> bloomUpsampleShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/bloomUpsample.comp", ShaderStage::Compute);

    mBloomDownsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomDownsampleShader));
    mBloomUpsamplePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(bloomUpsampleShader));

    Asset<Shader> compositeShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/composite.comp", ShaderStage::Compute);

    mCompositePipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(compositeShader));

    mCompositeDescriptorSet =
        std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
            mCompositePipeline.get(), 0,
            Application::Get()->GetSurface()->GetImageCount()));

    OnResize(framebufferSize);
}

void Graphics::OnDetach() {}

void Graphics::OnUpdate(f32 dt) {
    mCameraUniformBuffer->Update(&mCameraData);

    glm::vec3 cameraPosition = glm::vec3(glm::inverse(mCameraData.View)[3]);
    mCameraFragUniformBuffer->Update(&cameraPosition);

    mSkySettings.InverseViewProjection =
        glm::inverse(mCameraData.Projection * mCameraData.View);

    mSkyUniformBuffer->Update(&mSkySettings);
}

void Graphics::OnRender() {
    std::shared_ptr<CommandBuffer> commandBuffer =
        Application::Get()->GetCommandBuffer();

    mRenderPass->Begin(commandBuffer,
                       mFramebuffers[commandBuffer->GetCurrentFrameIndex()],
                       {ClearColorValue{0.0f, 0.0f, 0.0f, 1.0f},
                        ClearDepthStencilValue{1.0f, 0}});

    std::shared_ptr<SnowEngine::Scene> scene =
        Application::Get()->GetActiveScene();

    std::vector<DrawData> drawData;
    scene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            FlattenModel(model.Model, transform.Model(), drawData);
        });

    if (!drawData.empty()) {
        SortDrawData(drawData);

        if (!mGlobalDescriptorSet) {
            mGlobalDescriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    drawData[0].pipeline.Get(), 0,
                    Application::Get()->GetSurface()->GetImageCount()));

            for (u32 i = 0;
                 i < Application::Get()->GetSurface()->GetImageCount(); i++) {
                mGlobalDescriptorSet->BindUniformBuffer(
                    "Camera", mCameraUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "CameraFrag", mCameraFragUniformBuffer.get(), i);
            }
        }

        DrawMinBindings(commandBuffer, mGlobalDescriptorSet, drawData);
    }

    mSkyPipeline->Bind(commandBuffer,
                       Application::Get()->GetSurface()->GetExtent(), {0, 0});

    mSkyPipeline->BindDescriptorSet(commandBuffer, mSkyDescriptorSet);

    commandBuffer->Draw(3);

    mRenderPass->End(commandBuffer);

    u32 width =
        mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetExtent().x;
    u32 height =
        mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetExtent().y;
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();
    Texture *bloomTexture = mBloomTextures[frameIndex];

    mSceneTextures[frameIndex]->GetImage()->ChangeLayout(
        commandBuffer, ImageLayout::ShaderReadOnly);

    bloomTexture->GetImage()->ChangeLayout(commandBuffer,
                                           ImageLayout::ShaderReadOnly);

    mBloomDownsamplePipeline->Bind(commandBuffer);

    for (u32 mipLevel = 0; mipLevel < mBloomMipLevels; mipLevel++) {
        u32 currentWidth = std::max(1u, width >> mipLevel);
        u32 currentHeight = std::max(1u, height >> mipLevel);

        bloomTexture->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, mipLevel, 1);

        u32 groupCountX = (currentWidth + 15) / 16;
        u32 groupCountY = (currentHeight + 15) / 16;

        struct DownSampleSettings {
            i32 uMipLevel;
            f32 treshold;
        } settings;
        settings.uMipLevel = static_cast<i32>(mipLevel);
        settings.treshold = mBloomSettings.Treshold;

        mBloomDownsamplePipeline->PushConstant(
            commandBuffer, "settings", &settings, sizeof(DownSampleSettings));
        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomDownsampleDescriptorSets[frameIndex][mipLevel];
        mBloomDownsamplePipeline->BindDescriptorSet(commandBuffer,
                                                    descriptorSet);

        mBloomDownsamplePipeline->Dispatch(commandBuffer,
                                           {groupCountX, groupCountY});

        bloomTexture->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, mipLevel, 1);
    }

    bloomTexture->GetImage()->ChangeLayout(commandBuffer,
                                           ImageLayout::ShaderReadOnly);

    mBloomUpsamplePipeline->Bind(commandBuffer);

    width = mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetExtent().x;
    height =
        mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetExtent().y;

    for (u32 mipLevel = mBloomMipLevels - 1; mipLevel > 0; mipLevel--) {
        u32 targetMip = mipLevel - 1;
        u32 targetWidth = width >> targetMip;
        u32 targetHeight = height >> targetMip;

        bloomTexture->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::General, targetMip, 1);

        u32 groupCountX = (targetWidth + 15) / 16;
        u32 groupCountY = (targetHeight + 15) / 16;

        struct UpSampleSettings {
            uvec2 uFilterRadius;
        } settings;
        f32 aspectRatio = static_cast<f32>(targetWidth) / targetHeight;
        u32 filterRadiusX = mBloomSettings.Radius * aspectRatio;
        u32 filterRadiusY = mBloomSettings.Radius;

        mBloomUpsamplePipeline->PushConstant(
            commandBuffer, "settings", &settings, sizeof(UpSampleSettings));
        std::shared_ptr<DescriptorSet> descriptorSet =
            mBloomUpsampleDescriptorSets[frameIndex][targetMip];
        mBloomUpsamplePipeline->BindDescriptorSet(commandBuffer, descriptorSet);

        mBloomUpsamplePipeline->Dispatch(commandBuffer,
                                         {groupCountX, groupCountY});

        bloomTexture->GetImage()->ChangeLayout(
            commandBuffer, ImageLayout::ShaderReadOnly, targetMip, 1);
    }

    mCompositeImages[frameIndex]->ChangeLayout(commandBuffer,
                                               ImageLayout::General);

    mCompositePipeline->Bind(commandBuffer);

    struct CompositeSettings {
        f32 uBloomIntensity;
        f32 uExposure;
    } settings;
    settings.uBloomIntensity = mBloomSettings.Intensity;
    settings.uExposure = mBloomSettings.Exposure;

    mCompositePipeline->PushConstant(commandBuffer, "uParams", &settings,
                                     sizeof(CompositeSettings));

    mCompositePipeline->BindDescriptorSet(commandBuffer,
                                          mCompositeDescriptorSet);

    uvec2 groupCount{(width + 15) / 16, (height + 15) / 16};
    mCompositePipeline->Dispatch(commandBuffer, groupCount);

    mCompositeImages[frameIndex]->ChangeLayout(commandBuffer,
                                               ImageLayout::ShaderReadOnly);
}

void Graphics::OnResize(uvec2 newSize) {
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    auto [framebuffers, renderPass] = SnowEngine::Framebuffer::Create(
        newSize.x, newSize.y, SnowEngine::ImageFormat::R16G16B16A16_SFLOAT,
        SnowEngine::ImageFormat::D32_SFLOAT, imageCount);

    mRenderPass = renderPass;

    mFramebuffers.resize(imageCount);
    mSceneTextures.resize(imageCount);
    mBloomTextures.resize(imageCount);
    mCompositeImages.resize(imageCount);
    mBloomDownsampleDescriptorSets.resize(imageCount);
    mBloomUpsampleDescriptorSets.resize(imageCount);

    for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
        mFramebuffers[frameIndex] =
            std::shared_ptr<SnowEngine::Framebuffer>(framebuffers[frameIndex]);

        Texture *&sceneTexture = mSceneTextures[frameIndex];
        Texture *&bloomTexture = mBloomTextures[frameIndex];
        std::shared_ptr<Image> &compositeImage = mCompositeImages[frameIndex];

        // Scene color image
        sceneTexture = new Texture(
            std::shared_ptr<Image>(mFramebuffers[frameIndex]->GetColorImage()));

        // Bloom image used to downsample & upsample the scene color image
        Image *bloomImage = Image::Create(newSize.x, newSize.y,
                                          ImageFormat::R16G16B16A16_SFLOAT,
                                          mBloomMipLevels, true);
        bloomTexture = new Texture(std::shared_ptr<Image>(bloomImage));

        // Final image render + post processing
        compositeImage = std::shared_ptr<Image>(
            Image::Create(newSize.x, newSize.y, ImageFormat::R8G8B8A8_UNORM));
        compositeImage->ChangeLayout(ImageLayout::ShaderReadOnly);

        mBloomDownsampleDescriptorSets[frameIndex].resize(mBloomMipLevels);
        mBloomUpsampleDescriptorSets[frameIndex].resize(mBloomMipLevels - 1);

        mCompositeDescriptorSet->BindTexture("uSceneColorTexture", sceneTexture,
                                             frameIndex);
        mCompositeDescriptorSet->BindTexture("uBloomTexture", bloomTexture,
                                             frameIndex,
                                             ImageLayout::ShaderReadOnly);
        mCompositeDescriptorSet->BindImage("uOutputImage",
                                           mCompositeImages[frameIndex].get(),
                                           frameIndex, ImageLayout::General);

        bloomTexture->GetImage()->ChangeLayout(ImageLayout::General);

        for (u32 mip = 0; mip < mBloomMipLevels; mip++) {
            std::shared_ptr<DescriptorSet> &descriptorSet =
                mBloomDownsampleDescriptorSets[frameIndex][mip];

            descriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    mBloomDownsamplePipeline.get(), 0,
                    Application::Get()->GetSurface()->GetImageCount()));

            if (mip == 0) {
                descriptorSet->BindTexture("uSourceTexture", sceneTexture,
                                           frameIndex,
                                           ImageLayout::ShaderReadOnly, 0);
            } else {
                descriptorSet->BindTexture(
                    "uSourceTexture", bloomTexture, frameIndex,
                    ImageLayout::ShaderReadOnly, mip - 1);
            }

            descriptorSet->BindImage("uOutputImage", bloomTexture->GetImage(),
                                     frameIndex, ImageLayout::General, mip);
        }

        for (u32 mip = mBloomMipLevels - 1; mip > 0; mip--) {
            u32 targetMip = mip - 1;
            std::shared_ptr<DescriptorSet> &descriptorSet =
                mBloomUpsampleDescriptorSets[frameIndex][targetMip];

            descriptorSet =
                std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
                    mBloomUpsamplePipeline.get(), 0,
                    Application::Get()->GetSurface()->GetImageCount()));

            descriptorSet->BindTexture("uLowerMipTexture", bloomTexture,
                                       frameIndex, ImageLayout::ShaderReadOnly,
                                       mip);

            descriptorSet->BindImage("uTargetMipImage",
                                     bloomTexture->GetImage(), frameIndex,
                                     ImageLayout::General, targetMip);
        }
    }
}
} // namespace SnowEngine