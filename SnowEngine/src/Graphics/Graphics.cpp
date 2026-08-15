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
    Asset<Vulkan::VkGraphicsPipeline> pipeline;
    Asset<Material> material;
    Asset<Mesh> mesh;

    struct PushConstants {
        glm::mat4 Model;
        glm::mat4 TransposeInverseModel;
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

void DrawMinBindings(
    std::shared_ptr<Vulkan::VkCommandBuffer> &commandBuffer,
    const std::shared_ptr<Vulkan::VkDescriptorSet> &descriptorSet,
    const std::vector<DrawData> &drawData) {
    Asset<Vulkan::VkGraphicsPipeline> currentPipeline;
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
                                      data.pushConstants);

        currentMesh->Draw(commandBuffer);
    }
}

void FlattenModel(const Asset<Model> &model, const glm::mat4 &parentTransform,
                  std::vector<DrawData> &drawList) {
    const auto &meshes = model->Meshes();
    const auto &materials = model->Materials();
    const auto &children = model->Children();

    for (size_t i = 0; i < meshes.size(); ++i) {
        const auto &mesh = meshes[i];
        const auto &material = materials[i];
        const auto &pipeline = material->Pipeline();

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
    const std::shared_ptr<Vulkan::VkRenderPass> &renderPass,
    const std::vector<std::shared_ptr<Vulkan::VkFramebuffer>> &framebuffers,
    Vulkan::FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void Graphics::OnAttach() {
    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    std::shared_ptr<Vulkan::VkCore> core =
        SnowEngine::Application::Get()->GetGraphicsCore();

    mCameraUniformBuffer =
        std::make_unique<Vulkan::VkUniformBuffer<Camera>>(core);
    mCameraFragUniformBuffer =
        std::make_unique<Vulkan::VkUniformBuffer<glm::vec3>>(core);

    Asset<Vulkan::VkShader> skyVertexShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.vert", VK_SHADER_STAGE_VERTEX_BIT);
    Asset<Vulkan::VkShader> skyFragmentShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.frag", VK_SHADER_STAGE_FRAGMENT_BIT);

    Vulkan::VkGraphicsPipeline::Settings skySettings;
    skySettings.CullMode = Vulkan::VkGraphicsPipeline::CullMode::None;
    skySettings.DepthTest = Vulkan::VkGraphicsPipeline::DepthTest::LessEqual;
    skySettings.DepthWrite = Vulkan::VkGraphicsPipeline::DepthWrite::None;
    skySettings.VertexType = new Vulkan::EmptyVertex();

    Vulkan::VkGraphicsPipeline *skyPipeline = new Vulkan::VkGraphicsPipeline(
        core, {skyVertexShader.Get(), skyFragmentShader.Get()},
        Application::Get()->GetSurface()->GetExtent(), mRenderPass,
        skySettings);
    mSkyPipeline =
        std::shared_ptr<Vulkan::VkGraphicsPipeline>(std::move(skyPipeline));

    mSkyUniformBuffer =
        std::make_unique<Vulkan::VkUniformBuffer<SkySettings>>(core);
    mSkyDescriptorSet = std::make_shared<Vulkan::VkDescriptorSet>(
        core, mSkyPipeline.get(), 0,
        Application::Get()->GetSurface()->GetImageCount());

    for (uint32_t i = 0; i < Application::Get()->GetSurface()->GetImageCount();
         i++) {
        mSkyDescriptorSet->BindUniformBuffer("SkySettings",
                                             mSkyUniformBuffer.get(), i);
    }
}

void Graphics::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mResizedSubscriptionId);
}

void Graphics::OnUpdate(float dt) {
    mCameraUniformBuffer->Update(&mCameraData);

    glm::vec3 cameraPosition = glm::vec3(glm::inverse(mCameraData.View)[3]);
    mCameraFragUniformBuffer->Update(&cameraPosition);

    mSkySettings.InverseViewProjection =
        glm::inverse(mCameraData.Projection * mCameraData.View);

    mSkySettings.SunDirection = glm::normalize(glm::vec3(0.0f, 1.0f, 0.0f));
    mSkySettings.Time += dt;

    mSkyUniformBuffer->Update(&mSkySettings);
}

void Graphics::OnRender() {
    std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer =
        Application::Get()->GetCommandBuffer();

    mRenderPass->Begin(commandBuffer,
                       mFramebuffers[commandBuffer->GetCurrentFrameIndex()],
                       {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0}});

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
            std::shared_ptr<Vulkan::VkCore> core =
                Application::Get()->GetGraphicsCore();
            mGlobalDescriptorSet = std::make_shared<Vulkan::VkDescriptorSet>(
                core, drawData[0].pipeline.Get(), 0,
                Application::Get()->GetSurface()->GetImageCount());

            for (uint32_t i = 0;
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
}

void Graphics::OnResize(
    const std::vector<std::shared_ptr<Vulkan::VkFramebuffer>> &framebuffers) {
    mFramebuffers = framebuffers;
}
} // namespace SnowEngine