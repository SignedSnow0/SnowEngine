#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {

struct DrawData {
    Asset<VkGraphicsPipeline> pipeline;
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

void DrawMinBindings(VkCommandBuffer *commandBuffer,
                     const std::unique_ptr<VkDescriptorSet> &descriptorSet,
                     const std::vector<DrawData> &drawData) {
    Asset<VkGraphicsPipeline> currentPipeline;
    Asset<Material> currentMaterial;
    Asset<Mesh> currentMesh;

    for (const DrawData &data : drawData) {
        if (data.pipeline != currentPipeline) {
            commandBuffer->BindPipeline(data.pipeline.Get(),
                                        Application::Get()->Surface()->Extent(),
                                        {0, 0});
            currentPipeline = data.pipeline;

            commandBuffer->BindDescriptorSet(currentPipeline.Get(),
                                             descriptorSet.get());
        }

        if (data.material != currentMaterial) {
            data.material->Bind(commandBuffer);
            currentMaterial = data.material;
        }

        if (data.mesh != currentMesh) {
            data.mesh->Bind(commandBuffer);
            currentMesh = data.mesh;
        }

        commandBuffer->PushConstant(currentPipeline.Get(), "pushConstants",
                                    data.pushConstants);

        data.mesh->Draw(commandBuffer);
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
    const std::shared_ptr<VkRenderPass> &renderPass,
    const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers,
    FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void Graphics::OnAttach() {
    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    std::shared_ptr<SnowEngine::VkCore> core =
        SnowEngine::Application::Get()->GraphicsCore();

    mCameraUniformBuffer = std::make_unique<VkUniformBuffer<Camera>>(core);
    mCameraFragUniformBuffer =
        std::make_unique<VkUniformBuffer<glm::vec3>>(core);

    Asset<VkShader> skyVertexShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.vert", VK_SHADER_STAGE_VERTEX_BIT);
    Asset<VkShader> skyFragmentShader = AssetLoader::LoadShader(
        "SnowEngine/assets/shaders/sky.frag", VK_SHADER_STAGE_FRAGMENT_BIT);

    VkGraphicsPipeline::Settings skySettings;
    skySettings.CullMode = VkGraphicsPipeline::CullMode::None;
    skySettings.DepthTest = VkGraphicsPipeline::DepthTest::LessEqual;
    skySettings.DepthWrite = VkGraphicsPipeline::DepthWrite::None;
    skySettings.VertexType = new EmptyVertex();

    VkGraphicsPipeline *skyPipeline = new VkGraphicsPipeline(
        core, {skyVertexShader.Get(), skyFragmentShader.Get()},
        Application::Get()->Surface()->Extent(), mRenderPass, skySettings);
    mSkyPipeline = std::shared_ptr<VkGraphicsPipeline>(std::move(skyPipeline));

    mSkyUniformBuffer = std::make_unique<VkUniformBuffer<SkySettings>>(core);
    mSkyDescriptorSet = std::make_unique<VkDescriptorSet>(
        core, mSkyPipeline.get(), 0,
        Application::Get()->Surface()->ImageCount());

    for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount(); i++) {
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
    std::shared_ptr<SnowEngine::VkCommandBuffer> commandBuffer =
        Application::Get()->CommandBuffer();

    commandBuffer->BeginRenderPass(
        mRenderPass.get(),
        mFramebuffers[commandBuffer->CurrentCommandBufferIndex()].get(),
        {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0}});

    std::shared_ptr<SnowEngine::Scene> scene =
        Application::Get()->ActiveScene();

    std::vector<DrawData> drawData;
    scene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            FlattenModel(model.Model, transform.Model(), drawData);
        });

    if (!drawData.empty()) {
        SortDrawData(drawData);

        if (!mGlobalDescriptorSet) {
            std::shared_ptr<SnowEngine::VkCore> core =
                SnowEngine::Application::Get()->GraphicsCore();
            mGlobalDescriptorSet = std::make_unique<VkDescriptorSet>(
                core, drawData[0].pipeline.Get(), 0,
                Application::Get()->Surface()->ImageCount());

            for (uint32_t i = 0;
                 i < Application::Get()->Surface()->ImageCount(); i++) {
                mGlobalDescriptorSet->BindUniformBuffer(
                    "Camera", mCameraUniformBuffer.get(), i);

                mGlobalDescriptorSet->BindUniformBuffer(
                    "CameraFrag", mCameraFragUniformBuffer.get(), i);
            }
        }

        DrawMinBindings(commandBuffer.get(), mGlobalDescriptorSet, drawData);
    }

    commandBuffer->BindPipeline(
        mSkyPipeline.get(), Application::Get()->Surface()->Extent(), {0, 0});

    commandBuffer->BindDescriptorSet(mSkyPipeline.get(),
                                     mSkyDescriptorSet.get());

    commandBuffer->Draw(3);

    commandBuffer->EndRenderPass();
}

void Graphics::OnResize(
    const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers) {
    mFramebuffers = framebuffers;
}
} // namespace SnowEngine