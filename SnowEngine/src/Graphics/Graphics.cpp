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

Graphics::Graphics(
    const std::shared_ptr<RenderPass> &renderPass,
    const std::vector<std::shared_ptr<Framebuffer>> &framebuffers,
    FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void Graphics::OnAttach() {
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

    Asset<Shader> postProcessComputeShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/grayscale.comp", ShaderStage::Compute);
    mPostProcessPipeline = std::shared_ptr<ComputePipeline>(
        ComputePipeline::Create(postProcessComputeShader));

    mPostProcessDescriptorSet =
        std::shared_ptr<DescriptorSet>(DescriptorSet::Create(
            mPostProcessPipeline.get(), 0,
            Application::Get()->GetSurface()->GetImageCount()));

    OnResize(mFramebuffers);
}

void Graphics::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mResizedSubscriptionId);
}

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

    if (!mEnablePostProcessing) {
        return;
    }

    mPostProcessImages[commandBuffer->GetCurrentFrameIndex()]->ChangeLayout(
        commandBuffer, ImageLayout::General, RenderStage::Graphics,
        RenderStage::Compute);

    mPostProcessPipeline->Bind(commandBuffer);
    mPostProcessPipeline->BindDescriptorSet(commandBuffer,
                                            mPostProcessDescriptorSet);

    uvec2 extent = Application::Get()->GetSurface()->GetExtent();
    uvec2 groupCount = {(extent.x + 7) / 8, (extent.y + 7) / 8};

    mPostProcessPipeline->Dispatch(commandBuffer, groupCount);

    mPostProcessImages[commandBuffer->GetCurrentFrameIndex()]->CopyTo(
        commandBuffer,
        mFramebuffers[commandBuffer->GetCurrentFrameIndex()]->GetColorImage());

    mFramebuffers[commandBuffer->GetCurrentFrameIndex()]
        ->GetColorImage()
        ->ChangeLayout(commandBuffer, ImageLayout::ShaderReadOnly,
                       RenderStage::Compute, RenderStage::Graphics);
}

void Graphics::OnResize(
    const std::vector<std::shared_ptr<Framebuffer>> &framebuffers) {
    mFramebuffers = framebuffers;

    u32 width = mFramebuffers[0]->GetExtent().x;
    u32 height = mFramebuffers[0]->GetExtent().y;

    mPostProcessImages.resize(mFramebuffers.size());
    mSceneTextures.resize(mFramebuffers.size());
    for (u32 i = 0; i < mFramebuffers.size(); ++i) {
        mPostProcessImages[i] = std::unique_ptr<Image>(
            Image::Create(width, height, ImageFormat::R8G8B8A8_UNORM));

        mSceneTextures[i] = new Texture(
            std::shared_ptr<Image>(mFramebuffers[i]->GetColorImage()));

        mPostProcessDescriptorSet->BindImage("uOutputImage",
                                             mPostProcessImages[i].get(), i);

        mPostProcessDescriptorSet->BindTexture("uInputTexture",
                                               mSceneTextures[i], i);
    }
}
} // namespace SnowEngine