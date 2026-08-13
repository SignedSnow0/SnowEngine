#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/AssetLoader.h"
#include "Core/Components.h"
#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {
Graphics::Graphics(
    const std::shared_ptr<VkRenderPass> &renderPass,
    const std::vector<VkShader *> &shaders,
    const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers,
    FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {
    mPipeline = std::make_shared<VkGraphicsPipeline>(
        Application::Get()->GraphicsCore(), shaders, mFramebuffers[0]->Extent(),
        mRenderPass);
}

void Graphics::OnAttach() {
    mResizedSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    std::shared_ptr<SnowEngine::VkCore> core =
        SnowEngine::Application::Get()->GraphicsCore();

    mCameraUniformBuffer = std::make_unique<VkUniformBuffer<Camera>>(core);

    mGlobalDescriptorSet = std::make_unique<VkDescriptorSet>(
        core, mPipeline, 0, Application::Get()->Surface()->ImageCount());

    for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount(); i++) {
        mGlobalDescriptorSet->BindUniformBuffer("Camera",
                                                mCameraUniformBuffer.get(), i);
    }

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
        core, mSkyPipeline, 0, Application::Get()->Surface()->ImageCount());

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

    commandBuffer->BindPipeline(
        mPipeline.get(), Application::Get()->Surface()->Extent(), {0, 0});

    commandBuffer->BindDescriptorSet(mPipeline.get(),
                                     mGlobalDescriptorSet.get());

    scene->ForEach<TransformComponent, ModelComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const ModelComponent &model) {
            glm::mat4 modelMatrix = transform.Model();

            commandBuffer->PushConstant(mPipeline.get(), "pushConstants",
                                        modelMatrix);

            model.Model->Draw(commandBuffer.get());
        });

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