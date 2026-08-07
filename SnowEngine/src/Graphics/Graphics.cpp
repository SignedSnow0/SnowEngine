#include "Graphics.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {
Graphics::Graphics(VkRenderPass *renderPass, std::vector<VkShader *> shaders,
                   const std::vector<VkFramebuffer *> &framebuffers,
                   FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {
    mPipeline =
        new VkGraphicsPipeline(Application::Get()->GraphicsCore(), shaders,
                               mFramebuffers[0]->Extent(), mRenderPass);
}

void Graphics::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&Graphics::OnResize, this, std::placeholders::_1));

    SnowEngine::VkCore *core = SnowEngine::Application::Get()->GraphicsCore();

    mCameraUniformBuffer = new VkUniformBuffer<Camera>(core);

    mGlobalDescriptorSet = new VkDescriptorSet(
        core, mPipeline, 0, Application::Get()->Surface()->ImageCount());

    for (uint32_t i = 0; i < Application::Get()->Surface()->ImageCount(); i++) {
        mGlobalDescriptorSet->BindUniformBuffer("Camera", mCameraUniformBuffer,
                                                i);
    }
}

void Graphics::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);

    delete mPipeline;
    delete mCameraUniformBuffer;
    delete mGlobalDescriptorSet;
    delete mRenderPass;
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
    VkCommandBuffer *commandBuffer = Application::Get()->CommandBuffer();

    commandBuffer->BeginRenderPass(
        mRenderPass, mFramebuffers[commandBuffer->CurrentCommandBufferIndex()],
        {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0}});

    Scene *scene = Application::Get()->ActiveScene();

    commandBuffer->BindPipeline(
        mPipeline, Application::Get()->Surface()->Extent(), {0, 0});

    commandBuffer->BindDescriptorSet(mPipeline, mGlobalDescriptorSet);

    scene->ForEach<TransformComponent, MeshComponent, MaterialComponent>(
        [&](Entity entity, const TransformComponent &transform,
            const MeshComponent &mesh, const MaterialComponent &material) {
            glm::mat4 modelMatrix = transform.Model();

            commandBuffer->PushConstant(material.Material->Pipeline(),
                                        "pushConstants", modelMatrix);

            material.Material->Bind(commandBuffer);
            mesh.Mesh->Draw(commandBuffer);
        });

    commandBuffer->EndRenderPass();
}

void Graphics::OnResize(std::vector<VkFramebuffer *> framebuffers) {
    mFramebuffers = framebuffers;
}
} // namespace SnowEngine