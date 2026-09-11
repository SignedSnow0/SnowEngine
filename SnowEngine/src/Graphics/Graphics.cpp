#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Core/Profiler.h"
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
        u32 TotalMeshlets;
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
    const DrawData::FragmentPushConstants &fragmentPushConstants,
    const std::shared_ptr<ICamera> &camera) {
    Asset<Pipeline> currentPipeline;
    Asset<Material> currentMaterial;
    Asset<Mesh> currentMesh;
    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();

    for (const DrawData &data : drawData) {
        if (data.pipeline != currentPipeline) {
            currentPipeline = data.pipeline;

            currentPipeline->Bind(commandBuffer,
                                  Application::Get()->GetSurface()->GetExtent(),
                                  {0, 0});

            currentPipeline->BindDescriptorSet(commandBuffer, descriptorSet,
                                               frameIndex);
        }

        if (data.material != currentMaterial) {
            currentMaterial = data.material;

            currentMaterial->Bind(commandBuffer);
        }

        if (data.mesh != currentMesh) {
            currentMesh = data.mesh;

            currentMesh->Bind(commandBuffer, currentPipeline.Get(), camera);
        }

        currentPipeline->PushConstant(commandBuffer, "pc",
                                      &data.vertexPushConstants,
                                      sizeof(DrawData::VertexPushConstants));

        currentPipeline->PushConstant(commandBuffer, "fragmentPushConstants",
                                      &fragmentPushConstants,
                                      sizeof(DrawData::FragmentPushConstants));

        currentMesh->Draw(commandBuffer, currentPipeline.Get());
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

        DrawData cmd = DrawData{
            pipeline, material, mesh,
            DrawData::VertexPushConstants{
                parentTransform, glm::transpose(glm::inverse(parentTransform)),
                mesh->GetMeshletCount()}};

        drawList.push_back(cmd);
    }

    for (const auto &child : children) {
        FlattenModel(child, parentTransform, drawList);
    }
}

Graphics::Graphics(SceneResizedEvent *framebufferResizedEvent)
    : mFramebufferResizedEvent(framebufferResizedEvent), mBloomPass(10),
      mShadowMapping(2048, 4) {}

void Graphics::SetSkySettings(const SkySettings &skySettings) {
    mSkySettings = skySettings;

    mSkyDirectionalLight->Light.Direction =
        glm::normalize(-mSkySettings.SunPosition);
    mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;

    mDirectionalLightStorageBuffer->Update(&mSkyDirectionalLight->Light,
                                           mSkyDirectionalLight->Index);
}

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

void Graphics::SetAmbientLightSettings(const AmbientLight &ambientLight) {
    mAmbientLight = ambientLight;
    mAmbientLightUniformBuffer->Update(&mAmbientLight);
}

void Graphics::OnAttach() {
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    uvec2 framebufferSize = Application::Get()->GetSurface()->GetExtent();

    mColorImages.reserve(imageCount);
    mDepthImages.reserve(imageCount);
    for (u32 i = 0; i < imageCount; ++i) {
        mColorImages.push_back(std::shared_ptr<Image>(
            Image::Create(framebufferSize.x, framebufferSize.y,
                          SnowEngine::ImageFormat::R16G16B16A16_SFLOAT,
                          ImageLayout::ColorAttachment)));
        mDepthImages.push_back(std::shared_ptr<Image>(
            Image::Create(framebufferSize.x, framebufferSize.y,
                          SnowEngine::ImageFormat::D32_SFLOAT,
                          ImageLayout::DepthStencilAttachment)));
    }

    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mCameraUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CameraVert>>(
                UniformBuffer<CameraVert>::Create()));

        mCameraFragUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CameraFrag>>(
                UniformBuffer<CameraFrag>::Create()));
    }

    mAmbientLightUniformBuffer = std::unique_ptr<UniformBuffer<AmbientLight>>(
        UniformBuffer<AmbientLight>::Create());
    mAmbientLightUniformBuffer->Update(&mAmbientLight);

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

    PipelineSettings skySettings{};
    skySettings.CullMode = CullMode::None;
    skySettings.DepthTest = DepthTest::LessEqual;
    skySettings.DepthWrite = DepthWrite::None;
    skySettings.VertexDescription = {};

    PipelineDynamicInfo dynamicInfo{
        .ColorAttachmentFormats = {ImageFormat::R16G16B16A16_SFLOAT},
        .DepthAttachmentFormat = ImageFormat::D32_SFLOAT,
    };

    Pipeline *skyPipeline = Pipeline::CreateDynamic(
        {skyVertexShader, skyFragmentShader}, dynamicInfo, skySettings);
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

    for (u32 i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mCascadeDataUniformBuffers.push_back(
            std::unique_ptr<UniformBuffer<CascadeData>>(
                UniformBuffer<CascadeData>::Create()));
    }

    mSkyDirectionalLight = new DirectionalLightComponent(
        mDirectionalLightStorageBuffer->GetCount());

    mSkyDirectionalLight->Light.Direction =
        glm::normalize(-mSkySettings.SunPosition);
    mSkyDirectionalLight->Light.Color = vec3(1.0f, 0.98f, 0.95f);
    mSkyDirectionalLight->Light.Intensity = mSkySettings.SunIntensity;
    mSkyDirectionalLight->Light.ShadowMapIndex = 0;
    mSkyDirectionalLight->Modified = true;

    mDirectionalLightStorageBuffer->PushBack(&(mSkyDirectionalLight->Light));

    OnResize(framebufferSize);
}

void Graphics::OnDetach() {}

void Graphics::OnUpdate(f32 dt) {
    Profiler::Get().StartScoped("Graphics Update");

    u32 frameIndex =
        Application::Get()->GetCommandBuffer()->GetCurrentFrameIndex();

    CameraVert cameraData{.ViewProj = mCamera->GetProjectionMatrix() *
                                      mCamera->GetViewMatrix()};

    mCameraUniformBuffers[frameIndex]->Update(&cameraData);

    CameraFrag cameraFrag;
    cameraFrag.View = mCamera->GetViewMatrix();
    cameraFrag.Position = mCamera->GetPosition();
    mCameraFragUniformBuffers[frameIndex]->Update(&cameraFrag);

    mSkySettings.InverseViewProjection = glm::inverse(cameraData.ViewProj);

    mSkyUniformBuffer->Update(&mSkySettings);

    auto scene = Application::Get()->GetActiveScene();
    scene->ForEach<TransformComponent, DirectionalLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            DirectionalLightComponent &light) {
            vec3 direction = transform.Direction();
            if (light.Light.Direction != direction || light.Modified) {
                light.Light.Direction = direction;

                light.Light.Direction = direction;
                mDirectionalLightStorageBuffer->Update(&light.Light,
                                                       light.Index);

                light.Modified = false;
            }
        });

    scene->ForEach<TransformComponent, PointLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            PointLightComponent &light) {
            if (light.Light.Position != transform.Position || light.Modified) {
                light.Light.Position = transform.Position;

                mPointLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });

    scene->ForEach<TransformComponent, SpotLightComponent>(
        [&](Entity entity, const TransformComponent &transform,
            SpotLightComponent &light) {
            vec3 direction = transform.Direction();

            if (light.Light.Position != transform.Position ||
                light.Light.Direction != direction || light.Modified) {
                light.Light.Position = transform.Position;
                light.Light.Direction = direction;

                mSpotLightStorageBuffer->Update(&light.Light, light.Index);
                light.Modified = false;
            }
        });
}

void Graphics::OnRender(f32 dt) {
    Profiler::Get().StartScoped("Graphics Render");

    if (!mCamera) {
        return;
    }

    std::shared_ptr<CommandBuffer> commandBuffer =
        Application::Get()->GetCommandBuffer();
    uvec2 extent =
        mColorImages[commandBuffer->GetCurrentFrameIndex()]->GetExtent();

    u32 frameIndex = commandBuffer->GetCurrentFrameIndex();
    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();
    auto scene = Application::Get()->GetActiveScene();

    mShadowMapping.Render(commandBuffer, scene, mCamera,
                          mSkyDirectionalLight->Light);
    CascadeData cascadeData = mShadowMapping.GetCascadeData();
    mCascadeDataUniformBuffers[frameIndex]->Update(&cascadeData);

    mColorImages[frameIndex]->ChangeLayout(commandBuffer,
                                           ImageLayout::ColorAttachment);

    commandBuffer->BeginRendering(
        {
            .ColorTargets{{
                .Image = mColorImages[frameIndex].get(),
                .ClearValue = {{0.0f, 0.0f, 0.0f, 1.0f}},
            }},
            .DepthTarget{.Image = mDepthImages[frameIndex].get(),
                         .ClearValue = {{1.0f, 0}}},
        },
        extent);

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
                    "Camera", mCameraUniformBuffers[i].get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "CameraFrag", mCameraFragUniformBuffers[i].get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "AmbientLight", mAmbientLightUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "DirectionalLights", mDirectionalLightStorageBuffer.get(),
                    i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "PointLights", mPointLightStorageBuffer.get(), i);

                mGlobalDescriptorSet->BindStorageBuffer(
                    "SpotLights", mSpotLightStorageBuffer.get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "CascadeData", mCascadeDataUniformBuffers[i].get(), i);

                mGlobalDescriptorSet->BindTexture(
                    "shadowMap", mShadowMapping.GetShadowMaps(i).get(), i);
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
                        fragmentPushConstants, mCamera);
    }

    mSkyPipeline->Bind(commandBuffer, extent, {0, 0});

    mSkyPipeline->BindDescriptorSet(commandBuffer, mSkyDescriptorSet,
                                    frameIndex);

    commandBuffer->Draw(3);

    commandBuffer->EndRendering();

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

    mColorImages.reserve(imageCount);
    mDepthImages.reserve(imageCount);
    mSceneTextures.resize(imageCount);
    mCompositeImages.resize(imageCount);
    for (u32 frameIndex = 0; frameIndex < imageCount; ++frameIndex) {
        mColorImages[frameIndex] = std::shared_ptr<Image>(Image::Create(
            newSize.x, newSize.y, SnowEngine::ImageFormat::R16G16B16A16_SFLOAT,
            ImageLayout::ColorAttachment));
        mDepthImages[frameIndex] = std::shared_ptr<Image>(Image::Create(
            newSize.x, newSize.y, SnowEngine::ImageFormat::D32_SFLOAT,
            ImageLayout::DepthStencilAttachment));

        mSceneTextures[frameIndex] =
            std::make_shared<Texture>(mColorImages[frameIndex]);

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