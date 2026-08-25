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

    struct VertexPushConstants {
        mat4 Model;
        mat4 TransposeInverseModel;
    } vertexPushConstants;

    struct FragmentPushConstants {
        u32 numDirectionalLights;
        u32 numPointLights;
        u32 numSpotLights;
    } fragmentPushConstants;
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

void DrawMinBindings(
    std::shared_ptr<CommandBuffer> &commandBuffer,
    const std::shared_ptr<DescriptorSet> &descriptorSet,
    const std::vector<DrawData> &drawData,
    const DrawData::FragmentPushConstants &fragmentPushConstants) {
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

        currentPipeline->PushConstant(commandBuffer, "vertexPushConstants",
                                      &data.vertexPushConstants,
                                      sizeof(DrawData::VertexPushConstants));

        currentPipeline->PushConstant(commandBuffer, "fragmentPushConstants",
                                      &fragmentPushConstants,
                                      sizeof(DrawData::FragmentPushConstants));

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
                     DrawData::VertexPushConstants{
                         parentTransform,
                         glm::transpose(glm::inverse(parentTransform))}};

        drawList.push_back(cmd);
    }

    for (const auto &child : children) {
        FlattenModel(child, parentTransform, drawList);
    }
}

Graphics::Graphics(SceneResizedEvent *framebufferResizedEvent)
    : mFramebufferResizedEvent(framebufferResizedEvent), mBloomPass(10) {}

DirectionalLightComponent Graphics::AddDirectionalLight() {
    auto component =
        DirectionalLightComponent(mDirectionalLightStorageBuffer->GetCount());

    mDirectionalLightStorageBuffer->PushBack(&component.Light);
    return component;
}

PointLightComponent Graphics::AddPointLight() {
    auto component = PointLightComponent(mPointLightStorageBuffer->GetCount());

    mPointLightStorageBuffer->PushBack(&component.Light);

    return component;
}

SpotLightComponent Graphics::AddSpotLight() {
    auto component = SpotLightComponent(mSpotLightStorageBuffer->GetCount());

    mSpotLightStorageBuffer->PushBack(&component.Light);
    return component;
}

void Graphics::RemoveDirectionalLight(
    DirectionalLightComponent &lightComponent) {
    mDirectionalLightStorageBuffer->Remove(lightComponent.Index);
}

void Graphics::RemovePointLight(PointLightComponent &lightComponent) {
    mPointLightStorageBuffer->Remove(lightComponent.Index);
}

void Graphics::RemoveSpotLight(SpotLightComponent &lightComponent) {
    mSpotLightStorageBuffer->Remove(lightComponent.Index);
}

void Graphics::OnAttach() {
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    uvec2 framebufferSize = Application::Get()->GetSurface()->GetExtent();

    auto [framebuffers, renderPass] = SnowEngine::Framebuffer::Create(
        framebufferSize.x, framebufferSize.y,
        SnowEngine::ImageFormat::R16G16B16A16_SFLOAT,
        SnowEngine::ImageFormat::D32_SFLOAT, imageCount);
    mRenderPass = renderPass;
    mFramebuffers.resize(imageCount);
    for (u32 i = 0; i < imageCount; i++) {
        mFramebuffers[i] =
            std::shared_ptr<SnowEngine::Framebuffer>(framebuffers[i]);
    }

    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    mCameraUniformBuffer =
        std::unique_ptr<UniformBuffer<Camera>>(UniformBuffer<Camera>::Create());
    mCameraFragUniformBuffer =
        std::unique_ptr<UniformBuffer<vec3>>(UniformBuffer<vec3>::Create());

    mAmbientLightUniformBuffer = std::unique_ptr<UniformBuffer<AmbientLight>>(
        UniformBuffer<AmbientLight>::Create());

    mDirectionalLightStorageBuffer =
        std::unique_ptr<StorageBuffer<DirectionalLight>>(
            StorageBuffer<DirectionalLight>::Create(1024));

    mPointLightStorageBuffer = std::unique_ptr<StorageBuffer<PointLight>>(
        StorageBuffer<PointLight>::Create(1024));

    mSpotLightStorageBuffer = std::unique_ptr<StorageBuffer<SpotLight>>(
        StorageBuffer<SpotLight>::Create(1024));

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
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    mCameraUniformBuffer->Update(&mCameraData);

    glm::vec3 cameraPosition = glm::vec3(glm::inverse(mCameraData.View)[3]);
    mCameraFragUniformBuffer->Update(&cameraPosition);

    mSkySettings.InverseViewProjection =
        glm::inverse(mCameraData.Projection * mCameraData.View);

    mSkyUniformBuffer->Update(&mSkySettings);

    auto scene = Application::Get()->GetActiveScene();
    scene->ForEach<DirectionalLightComponent>(
        [&](Entity entity, DirectionalLightComponent &light) {
            if (light.Modified) {
                mDirectionalLightStorageBuffer->Update(&light.Light,
                                                       light.Index);
                light.Modified = false;
            }
        });

    scene->ForEach<PointLightComponent>(
        [&](Entity entity, PointLightComponent &light) {
            if (light.Modified) {
                mPointLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });

    scene->ForEach<SpotLightComponent>(
        [&](Entity entity, SpotLightComponent &light) {
            if (light.Modified) {
                mSpotLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });
}

void Graphics::OnRender() {
    std::shared_ptr<CommandBuffer> commandBuffer =
        Application::Get()->GetCommandBuffer();
    uvec2 extent =
        mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetExtent();
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    mRenderPass->Begin(commandBuffer,
                       mFramebuffers[commandBuffer->GetCurrentFrameIndex()],
                       {ClearColorValue{0.0f, 0.0f, 0.0f, 1.0f},
                        ClearDepthStencilValue{1.0f, 0}});

    auto scene = Application::Get()->GetActiveScene();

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
                    drawData[0].pipeline.Get(), 0, imageCount));

            for (u32 i = 0; i < imageCount; i++) {
                mGlobalDescriptorSet->BindUniformBuffer(
                    "Camera", mCameraUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "CameraFrag", mCameraFragUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "AmbientLight", mAmbientLightUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "DirectionalLights", mDirectionalLightStorageBuffer.get(),
                    i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "PointLights", mPointLightStorageBuffer.get(), i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "SpotLights", mSpotLightStorageBuffer.get(), i);
            }
        }

        DrawData::FragmentPushConstants fragmentPushConstants;
        fragmentPushConstants.numDirectionalLights =
            mDirectionalLightStorageBuffer->GetCount();
        fragmentPushConstants.numPointLights =
            mPointLightStorageBuffer->GetCount();
        fragmentPushConstants.numSpotLights =
            mSpotLightStorageBuffer->GetCount();

        DrawMinBindings(commandBuffer, mGlobalDescriptorSet, drawData,
                        fragmentPushConstants);
    }

    mSkyPipeline->Bind(commandBuffer, extent, {0, 0});

    mSkyPipeline->BindDescriptorSet(commandBuffer, mSkyDescriptorSet);

    commandBuffer->Draw(3);

    mRenderPass->End(commandBuffer);

    mBloomPass.Render(commandBuffer);

    mCompositeImages[frameIndex]->ChangeLayout(commandBuffer,
                                               ImageLayout::General);

    mCompositePipeline->Bind(commandBuffer);

    mCompositePipeline->PushConstant(commandBuffer, "uParams",
                                     &mCompositeSettings,
                                     sizeof(CompositeSettings));

    mCompositePipeline->BindDescriptorSet(commandBuffer,
                                          mCompositeDescriptorSet);

    uvec2 groupCount{(extent.x + 15) / 16, (extent.y + 15) / 16};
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
    mCompositeImages.resize(imageCount);
    for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
        mFramebuffers[frameIndex] =
            std::shared_ptr<SnowEngine::Framebuffer>(framebuffers[frameIndex]);

        mSceneTextures[frameIndex] = std::make_shared<Texture>(
            mFramebuffers[frameIndex]->GetColorImage());

        mCompositeImages[frameIndex] = std::shared_ptr<Image>(
            Image::Create(newSize.x, newSize.y, ImageFormat::R8G8B8A8_UNORM));
        mCompositeImages[frameIndex]->ChangeLayout(ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindTexture(
            "uSceneColorTexture", mSceneTextures[frameIndex].get(), frameIndex,
            ImageLayout::ShaderReadOnly);
    }

    mBloomPass.SetSceneTextures(mSceneTextures, newSize);
    mBloomTextures = mBloomPass.GetBloomTextures();

    for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
        mCompositeDescriptorSet->BindTexture(
            "uBloomTexture", mBloomTextures[frameIndex].get(), frameIndex,
            ImageLayout::ShaderReadOnly);

        mCompositeDescriptorSet->BindImage("uOutputImage",
                                           mCompositeImages[frameIndex].get(),
                                           frameIndex, ImageLayout::General);
    }
}
} // namespace SnowEngine