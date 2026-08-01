#include "Application.h"

#include "Core/Logger.h"
#include "imgui.h"

namespace SnowEngine {
Application::Application() {
    Logger::Init("SnowEngine.log");

    Window::Init();

    mWindow = new Window("SnowEngine", 1280, 720, true);
    mVulkan = new VkCore(*mWindow);

    auto [surface, guiRenderPass] = VkSurface::CreateSurface(mVulkan, mWindow);
    mSurface = surface;
    mGuiRenderPass = guiRenderPass;

    mSceneExtent = mSurface->Extent();
    CreateSceneImages(mSceneExtent);

    mSceneRenderPass = new VkRenderPass(mVulkan, mSceneImages.front());
    CreateSceneFramebuffers();

    mVertexShader = new VkShader("SnowEngine/assets/shaders/default.vert",
                                 mVulkan, VK_SHADER_STAGE_VERTEX_BIT);
    mFragmentShader = new VkShader("SnowEngine/assets/shaders/default.frag",
                                   mVulkan, VK_SHADER_STAGE_FRAGMENT_BIT);

    mGraphicsPipeline =
        new VkGraphicsPipeline({mVertexShader, mFragmentShader}, mVulkan,
                               mSurface->Extent(), mSceneRenderPass);

    mCommandBuffer = new VkCommandBuffer(
        mVulkan, mVulkan->GraphicsQueue().Index, mSurface->ImageCount());

    mGui = new VkGui(mVulkan, mGuiRenderPass, mWindow, mSceneFramebuffers);
}

Application::~Application() {
    delete mGui;
    delete mCommandBuffer;
    delete mGraphicsPipeline;
    delete mFragmentShader;
    delete mVertexShader;
    DestroySceneTargets();
    delete mGuiRenderPass;
    delete mSceneRenderPass;

    delete mSurface;
    delete mVulkan;
    delete mWindow;

    Window::Shutdown();

    Logger::Shutdown();
}

void Application::Run() {
    while (!mWindow->ShouldClose()) {
        Window::PollEvents();

        uint32_t imageIndex = mSurface->AcquireNextImage();

        mCommandBuffer->BeginCommandBuffer(imageIndex);

        VkExtent2D viewportExtent = mGui->ViewportExtent();
        if (viewportExtent.width != mSceneExtent.width ||
            viewportExtent.height != mSceneExtent.height) {
            ResizeSceneTargets(viewportExtent);
        }

        mGui->Begin(mCommandBuffer);

        mCommandBuffer->BeginRenderPass(mSceneRenderPass,
                                        mSceneFramebuffers[imageIndex],
                                        {{0.0f, 0.0f, 0.0f, 1.0f}});

        mCommandBuffer->BindPipeline(mGraphicsPipeline,
                                     mSceneFramebuffers[imageIndex]->Extent(),
                                     {0, 0});
        mCommandBuffer->Draw(3);

        mCommandBuffer->EndRenderPass();
        mCommandBuffer->BeginRenderPass(mGuiRenderPass, mSurface,
                                        {{0.0f, 0.0f, 0.0f, 1.0f}});

        if (ImGui::Begin("Scene")) {
            ImGui::Text("Hello, SnowEngine!");
            ImGui::Text("Viewport size: %d x %d", viewportExtent.width,
                        viewportExtent.height);
        }
        ImGui::End();

        mGui->End(mCommandBuffer);
        mCommandBuffer->EndRenderPass();
        mCommandBuffer->EndCommandBuffer();

        mSurface->SubmitCommandBuffer(mCommandBuffer);
    }

    mVulkan->WaitIdle();
}

void Application::CreateSceneTargets(VkExtent2D extent) {
    CreateSceneImages(extent);
    CreateSceneFramebuffers();

    if (mGui) {
        mGui->SetSceneFramebuffers(mSceneFramebuffers);
    }
}

void Application::CreateSceneImages(VkExtent2D extent) {
    for (uint32_t i = 0; i < mSurface->ImageCount(); ++i) {
        mSceneImages.push_back(new VkImage(
            mVulkan, extent.width, extent.height, VK_FORMAT_R8G8B8A8_SRGB,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    }
}

void Application::CreateSceneFramebuffers() {
    for (uint32_t i = 0; i < mSurface->ImageCount(); ++i) {
        mSceneFramebuffers.push_back(
            new VkFramebuffer(mVulkan, mSceneRenderPass, mSceneImages[i]));
    }
}

void Application::DestroySceneTargets() {
    for (auto *framebuffer : mSceneFramebuffers) {
        delete framebuffer;
    }
    mSceneFramebuffers.clear();

    for (auto *image : mSceneImages) {
        delete image;
    }
    mSceneImages.clear();
}

void Application::ResizeSceneTargets(VkExtent2D extent) {
    mVulkan->WaitIdle();

    DestroySceneTargets();
    mSceneExtent = extent;
    CreateSceneTargets(mSceneExtent);
}
} // namespace SnowEngine