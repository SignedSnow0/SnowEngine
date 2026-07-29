#include "Application.h"

#include "Core/Logger.h"

namespace SnowEngine {
Application::Application() {
    Logger::Init("SnowEngine.log");

    Window::Init();

    mWindow = new Window("SnowEngine", 1920, 1080, false);
    mVulkan = new VkCore(*mWindow);
    mRenderPass = new VkRenderPass(mVulkan);

    mSurface = new VkSurface(mWindow, mVulkan, mRenderPass);

    mVertexShader = new VkShader("SnowEngine/assets/shaders/default.vert",
                                 mVulkan, VK_SHADER_STAGE_VERTEX_BIT);
    mFragmentShader = new VkShader("SnowEngine/assets/shaders/default.frag",
                                   mVulkan, VK_SHADER_STAGE_FRAGMENT_BIT);

    mGraphicsPipeline =
        new VkGraphicsPipeline({mVertexShader, mFragmentShader}, mVulkan,
                               mSurface->Extent(), mRenderPass);

    mCommandBuffer = new VkCommandBuffer(
        mVulkan, mVulkan->GraphicsQueue().Index, mSurface->ImageCount());
}

Application::~Application() {
    delete mCommandBuffer;
    delete mGraphicsPipeline;
    delete mFragmentShader;
    delete mVertexShader;
    delete mRenderPass;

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

        mCommandBuffer->BeginRenderPass(mRenderPass, mSurface,
                                        {{0.0f, 0.0f, 0.0f, 1.0f}});

        mCommandBuffer->BindPipeline(mGraphicsPipeline, mSurface->Extent(),
                                     {0, 0});

        mCommandBuffer->Draw(3);

        mCommandBuffer->EndRenderPass();
        mCommandBuffer->EndCommandBuffer();

        mSurface->SubmitCommandBuffer(mCommandBuffer);
    }

    mVulkan->WaitIdle();
}
} // namespace SnowEngine