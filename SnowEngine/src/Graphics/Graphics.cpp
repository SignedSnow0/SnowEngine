#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {
Graphics::Graphics(
    const std::shared_ptr<VkRenderPass> &renderPass,
    const std::vector<std::shared_ptr<VkShader>> &shaders,
    const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers,
    FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {
    mPipeline = std::make_shared<VkGraphicsPipeline>(
        Application::Get()->GraphicsCore(), shaders, mFramebuffers[0]->Extent(),
        mRenderPass);
}

void Graphics::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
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
}

void Graphics::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);
}

void Graphics::OnUpdate(float dt) {
    mCameraData.view =
        glm::lookAt(glm::vec3(0.0f, 0.0f, 5.0f), glm::vec3(0.0f, 0.0f, 0.0f),
                    glm::vec3(0.0f, 1.0f, 0.0f));

    float aspectRatio = mFramebuffers[0]->Extent().width /
                        static_cast<float>(mFramebuffers[0]->Extent().height);
    mCameraData.projection =
        glm::perspective(glm::radians(45.0f), aspectRatio, 0.1f, 100.0f);
    mCameraData.projection[1][1] *= -1;

    mCameraUniformBuffer->Update(&mCameraData);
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

    commandBuffer->EndRenderPass();
}

void Graphics::OnResize(
    const std::vector<std::shared_ptr<VkFramebuffer>> &framebuffers) {
    mFramebuffers = framebuffers;
}
} // namespace SnowEngine