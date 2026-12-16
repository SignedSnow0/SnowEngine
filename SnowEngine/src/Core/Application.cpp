#include "Application.h"

#include <algorithm>
#include <utility>

#include "Core/ILayer.h"
#include "Core/Logger.h"
#include "Core/Profiler.h"
#include "Core/Scene.h"
#include "Graphics/Graphics.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
Application *Application::sInstance{nullptr};

b8 Application::Initialize(uvec2 extent, u32 imageCount,
                           b8 enableValidation) {
    Profiler::Init();
    Logger::Init("SnowEngine.log");

    if (sInstance) {
        LOG_ERROR("Application instance already exists!");
        return false;
    }
    sInstance = this;

    mExtent = extent;
    mImageCount = std::max(1u, imageCount);

    mVulkan = std::make_shared<Vulkan::VkCore>(enableValidation);
    if (!mVulkan->IsValid()) {
        LOG_ERROR("Failed to initialize the Vulkan device");
        return false;
    }

    mCommandBuffer = std::shared_ptr<CommandBuffer>(
        CommandBuffer::Create(mImageCount));

    mScene = std::make_shared<Scene>();

    OnInit();
    return true;
}

b8 Application::InitHeadless(u32 width, u32 height, u32 imageCount,
                             b8 enableValidation) {
    return Initialize(uvec2{std::max(1u, width), std::max(1u, height)},
                      imageCount, enableValidation);
}

void Application::SetActiveScene(const std::shared_ptr<Scene> &scene) {
    mScene = scene;

    mSceneChangedEvent(this, mScene);
}

void Application::Step(u32 frameIndex, f32 dt) {
    if (!mCommandBuffer || !mVulkan || !mVulkan->IsValid()) {
        return;
    }

    if (frameIndex >= mImageCount) {
        frameIndex = 0;
    }

    mCommandBuffer->Begin(frameIndex);

    {
        auto globalUpdateScope = Profiler::Get().StartScoped("Global Update");
        OnUpdate(dt);
        for (ILayer *layer : mLayers) {
            layer->OnUpdate(dt);
        }
    }

    {
        auto globalRenderScope = Profiler::Get().StartScoped("Global Render");
        OnRender(dt);
        for (ILayer *layer : mLayers) {
            layer->OnRender(dt);
        }
    }

    mCommandBuffer->End();

    auto vkCommandBuffer =
        std::dynamic_pointer_cast<Vulkan::VkCommandBuffer>(mCommandBuffer);
    if (vkCommandBuffer) {
        auto gpuWaitScope = Profiler::Get().StartScoped("GPU wait");
        mVulkan->SubmitAndWait(vkCommandBuffer->GetCommandBuffer(frameIndex));
    }
}

void Application::Shutdown() {
    OnShutdown();

    if (mVulkan) {
        mVulkan->WaitIdle();
    }

    for (ILayer *layer : mLayers) {
        layer->OnDetach();
    }

    // To avoid referencing deleted layers, we delete them after detaching
    for (ILayer *layer : mLayers) {
        delete layer;
    }
    mLayers.clear();
    mGraphicsLayer = nullptr;

    mCommandBuffer.reset();
    mScene.reset();
    mVulkan.reset();

    if (sInstance == this) {
        sInstance = nullptr;
    }

    Logger::Shutdown();
    Profiler::Shutdown();
}

void Application::WaitGpuIdle() {
    if (mVulkan) {
        mVulkan->WaitIdle();
    }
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
