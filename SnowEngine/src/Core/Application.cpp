#include "Application.h"

#include <chrono>

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "Core/Logger.h"

namespace SnowEngine {
Application *Application::sInstance{nullptr};

ImageFormat getImageFormat(ColorSpace colorSpace) {
    switch (colorSpace) {
    case ColorSpace::Linear:
        return ImageFormat::B8G8R8A8_UNORM;
    case ColorSpace::sRGB:
        return ImageFormat::B8G8R8A8_SRGB;
    default:
        LOG_ERROR("Unsupported color space");
        return ImageFormat::Undefined;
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
    mWindow = std::make_shared<Window>(
        settings.WindowTitle, settings.WindowWidth, settings.WindowHeight,
        settings.WindowResizable, settings.WindowDecorated);

    mVulkan = std::make_shared<Vulkan::VkCore>(mWindow);

    auto [surface, renderPass] = Surface::CreateFromWindow(
        mWindow, settings.UseDepth, getImageFormat(settings.WindowColorSpace));
    mSurface = std::shared_ptr<Surface>(surface);
    mRenderPass = renderPass;

    mCommandBuffer = std::shared_ptr<CommandBuffer>(
        CommandBuffer::Create(mSurface->GetImageCount()));

    mScene = std::make_shared<Scene>();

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

    Window::Shutdown();
    Logger::Shutdown();

    sInstance = nullptr;
}

void Application::Run() {
    Init(CreateSettings());

    std::chrono::high_resolution_clock::time_point lastTime =
        std::chrono::high_resolution_clock::now();

    while (!mWindow->ShouldClose()) {
        mWindow->PollEvents();

        std::chrono::high_resolution_clock::time_point currentTime =
            std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> dt = currentTime - lastTime;
        lastTime = currentTime;

        uint32_t width = mWindow->GetWidth();
        uint32_t height = mWindow->GetHeight();
        if (width == 0 || height == 0) {
            continue;
        }

        uint32_t imageIndex = mSurface->AcquireNextImage();
        mCommandBuffer->Begin(imageIndex);

        for (ILayer *layer : mLayers) {
            layer->OnUpdate(dt.count());
        }

        for (ILayer *layer : mLayers) {
            layer->OnRender();
        }

        mCommandBuffer->End();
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