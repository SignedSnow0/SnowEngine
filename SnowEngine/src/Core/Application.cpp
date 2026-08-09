#include "Application.h"

#include <chrono>

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "Core/Logger.h"
#include "RHI/VkRenderPass.h"

namespace SnowEngine {
Application *Application::sInstance{nullptr};

VkFormat getImageFormat(ColorSpace colorSpace) {
    switch (colorSpace) {
    case ColorSpace::Linear:
        return VK_FORMAT_B8G8R8A8_UNORM;
    case ColorSpace::sRGB:
        return VK_FORMAT_B8G8R8A8_SRGB;
    default:
        LOG_ERROR("Unsupported color space");
        return VK_FORMAT_UNDEFINED;
    }
}

void Application::Init(ApplicationSettings settings) {
    Logger::Init("SnowEngine.log");

    if (sInstance) {
        LOG_ERROR("Application instance already exists!");
        return;
    }
    sInstance = this;

    Window::Init();
    mWindow = new Window(settings.WindowTitle, settings.WindowWidth,
                         settings.WindowHeight, settings.WindowResizable,
                         settings.WindowDecorated);

    mVulkan = new VkCore(mWindow);

    auto [surface, renderPass] =
        VkSurface::CreateSurface(mVulkan, mWindow, settings.UseDepth,
                                 getImageFormat(settings.WindowColorSpace));
    mSurface = surface;
    mRenderPass = renderPass;

    mCommandBuffer = new VkCommandBuffer(
        mVulkan, mVulkan->GraphicsQueue().Index, mSurface->ImageCount());

    mScene = new Scene();

    OnInit();
}

void Application::Shutdown() {
    OnShutdown();

    for (ILayer *layer : mLayers) {
        layer->OnDetach();
    }

    // To avoid referencing deleted layers, we delete them after detaching
    for (ILayer *layer : mLayers) {
        delete layer;
    }

    delete mCommandBuffer;
    delete mSurface;
    delete mRenderPass;
    delete mVulkan;

    delete mWindow;

    Window::Shutdown();
    Logger::Shutdown();

    sInstance = nullptr;
}

void Application::Run() {
    Init(CreateSettings());

    std::chrono::high_resolution_clock::time_point lastTime =
        std::chrono::high_resolution_clock::now();

    while (!mWindow->ShouldClose()) {
        Window::PollEvents();

        std::chrono::high_resolution_clock::time_point currentTime =
            std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> dt = currentTime - lastTime;
        lastTime = currentTime;

        uint32_t width = mWindow->Width();
        uint32_t height = mWindow->Height();
        if (width == 0 || height == 0) {
            continue;
        }

        uint32_t imageIndex = mSurface->AcquireNextImage();
        mCommandBuffer->BeginCommandBuffer(imageIndex);

        for (ILayer *layer : mLayers) {
            layer->OnUpdate(dt.count());
        }

        for (ILayer *layer : mLayers) {
            layer->OnRender();
        }

        mCommandBuffer->EndCommandBuffer();
        mSurface->SubmitCommandBuffer(mCommandBuffer);
    }

    mVulkan->WaitIdle();
    Shutdown();
}

void Application::AddGraphicsLayer(Graphics *graphicsLayer) {
    mGraphicsLayer = graphicsLayer;
    AddLayer(graphicsLayer);
}

void Application::AddLayer(ILayer *layer) {
    mLayers.push_back(layer);
    layer->OnAttach();
}

void Application::RemoveLayer(ILayer *layer) {
    auto it = std::find(mLayers.begin(), mLayers.end(), layer);
    if (it != mLayers.end()) {
        mLayers.erase(it);
        layer->OnDetach();
    }
}
} // namespace SnowEngine