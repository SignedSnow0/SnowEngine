#include "Editor.h"

#include <functional>

#include <EntryPoint.h>

SnowEngine::Application *SnowEngine::CreateApplication() {
    return new SnowEditor::Editor();
}

namespace SnowEditor {
void Editor::OnInit() {
    SnowEditor::GuiLayer *guiLayer = new SnowEditor::GuiLayer(
        RenderPass(), Framebuffers(), &Surface()->FramebufferResized());
    AddLayer(guiLayer);

    SnowEngine::Graphics *graphicsLayer = new SnowEngine::Graphics(
        guiLayer->RenderPass(), guiLayer->Framebuffers(),
        &guiLayer->ViewportResized());
    AddLayer(graphicsLayer);
}

void Editor::OnShutdown() {}

GuiLayer::GuiLayer(SnowEngine::VkRenderPass *renderPass,
                   const std::vector<SnowEngine::VkFramebuffer *> &framebuffers,
                   SnowEngine::FramebufferResizedEvent *framebufferResizedEvent)
    : mRenderPass(renderPass), mFramebuffers(framebuffers),
      mFramebufferResizedEvent(framebufferResizedEvent) {}

void GuiLayer::OnAttach() {
    mSubscriptionId = mFramebufferResizedEvent->Subscribe(
        std::bind(&GuiLayer::OnResize, this, std::placeholders::_1));

    uint32_t imageCount =
        SnowEngine::Application::Get()->Surface()->ImageCount();
    SnowEngine::VkCore *core = SnowEngine::Application::Get()->GraphicsCore();

    mSceneImages.resize(imageCount);
    mSceneDepthImages.resize(imageCount);
    mSceneFramebuffers.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneImages[i] = new SnowEngine::VkImage(
            core, 1920, 1080, VK_FORMAT_R8G8B8A8_SRGB,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        mSceneDepthImages[i] = new SnowEngine::VkImage(
            core, 1920, 1080, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    mSceneRenderPass = new SnowEngine::VkRenderPass(core, mSceneImages[0],
                                                    mSceneDepthImages[0]);

    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneFramebuffers[i] = new SnowEngine::VkFramebuffer(
            core, mSceneRenderPass, mSceneImages[i], mSceneDepthImages[i]);
    }

    mGui = new SnowEngine::VkGui(
        core, SnowEngine::Application::Get()->GetWindow(), mRenderPass);

    mSceneTextureIds.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        mSceneTextureIds[i] = mGui->SetSceneFramebuffer(mSceneFramebuffers[i]);
    }
}

void GuiLayer::OnDetach() {
    mFramebufferResizedEvent->Unsubscribe(mSubscriptionId);

    for (uint32_t i = 0; i < mSceneImages.size(); i++) {
        delete mSceneImages[i];
        delete mSceneDepthImages[i];
        delete mSceneFramebuffers[i];
    }

    for (ImTextureID textureId : mSceneTextureIds) {
        mGui->DeregisterSceneFramebuffer(textureId);
    }

    delete mGui;
}

void GuiLayer::OnUpdate(float dt) {}

void GuiLayer::OnRender() {
    SnowEngine::VkCommandBuffer *commandBuffer =
        SnowEngine::Application::Get()->CommandBuffer();

    commandBuffer->BeginRenderPass(
        mRenderPass, mFramebuffers[commandBuffer->CurrentCommandBufferIndex()],
        {{0.1f, 0.1f, 0.1f, 1.0f}});

    mGui->Begin(commandBuffer);

    ImGui::DockSpaceOverViewport();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

    if (ImGui::Begin("Viewport")) {
        ImVec2 viewportSize = ImGui::GetContentRegionAvail();
        ImVec2 frambufferSize =
            ImVec2(static_cast<float>(mSceneFramebuffers[0]->Extent().width),
                   static_cast<float>(mSceneFramebuffers[0]->Extent().height));

        if (viewportSize.x != frambufferSize.x ||
            viewportSize.y != frambufferSize.y) {
            ResizeViewport(viewportSize);
        }

        ImGui::Image(
            mSceneTextureIds[commandBuffer->CurrentCommandBufferIndex()],
            viewportSize);
    }
    ImGui::End();

    if (ImGui::Begin("Scene")) {
    }
    ImGui::End();

    ImGui::PopStyleVar(3);

    mGui->End(commandBuffer);

    commandBuffer->EndRenderPass();
}

void GuiLayer::OnResize(std::vector<SnowEngine::VkFramebuffer *> framebuffers) {
    mFramebuffers = framebuffers;
}

void GuiLayer::ResizeViewport(const ImVec2 &size) {
    SnowEngine::VkCore *core = SnowEngine::Application::Get()->GraphicsCore();
    core->WaitIdle();

    for (uint32_t i = 0; i < mSceneImages.size(); i++) {
        delete mSceneImages[i];
        delete mSceneDepthImages[i];
        delete mSceneFramebuffers[i];
    }

    mSceneImages.resize(mSceneImages.size());
    mSceneDepthImages.resize(mSceneDepthImages.size());
    mSceneFramebuffers.resize(mSceneFramebuffers.size());

    for (uint32_t i = 0; i < mSceneImages.size(); i++) {
        mSceneImages[i] = new SnowEngine::VkImage(
            core, size.x, size.y, VK_FORMAT_R8G8B8A8_SRGB,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        mSceneDepthImages[i] = new SnowEngine::VkImage(
            core, size.x, size.y, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    for (uint32_t i = 0; i < mSceneFramebuffers.size(); i++) {
        mSceneFramebuffers[i] = new SnowEngine::VkFramebuffer(
            core, mSceneRenderPass, mSceneImages[i], mSceneDepthImages[i]);
    }

    SnowEngine::VkSurface *surface = SnowEngine::Application::Get()->Surface();
    mViewportResizedEvent(mSceneFramebuffers);

    for (uint32_t i = 0; i < mSceneFramebuffers.size(); i++) {
        mSceneTextureIds[i] = mGui->SetSceneFramebuffer(mSceneFramebuffers[i]);
    }
}
} // namespace SnowEditor