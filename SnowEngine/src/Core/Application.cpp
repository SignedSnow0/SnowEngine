#include "Application.h"

#include <chrono>

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "Core/Components.h"
#include "Core/Logger.h"
#include "Core/Profiler.h"
#include "RHI/VkCore.h"

namespace SnowEngine {
Application *Application::sInstance{nullptr};

void OnDirectionalLightRemoved(Entity entity) {
    DirectionalLightComponent &lightComponent =
        entity.GetComponent<DirectionalLightComponent>();
    SnowEngine::Application::Get()->GetGraphicsLayer()->RemoveDirectionalLight(
        lightComponent);
}

void OnPointLightRemoved(Entity entity) {
    PointLightComponent &lightComponent =
        entity.GetComponent<PointLightComponent>();
    SnowEngine::Application::Get()->GetGraphicsLayer()->RemovePointLight(
        lightComponent);
}

void OnSpotLightRemoved(Entity entity) {
    SpotLightComponent &lightComponent =
        entity.GetComponent<SpotLightComponent>();
    SnowEngine::Application::Get()->GetGraphicsLayer()->RemoveSpotLight(
        lightComponent);
}

void Application::SetActiveScene(const std::shared_ptr<Scene> &scene) {
    mScene = scene;

    mScene->GlobalOnRemove<DirectionalLightComponent,
                           &OnDirectionalLightRemoved>();

    mScene->GlobalOnRemove<PointLightComponent, &OnPointLightRemoved>();

    mScene->GlobalOnRemove<SpotLightComponent, &OnSpotLightRemoved>();
}

void Application::Init(ApplicationSettings settings) {
    Profiler::Init();
    Logger::Init("SnowEngine.log");
    Scripting::Initialize();

    if (sInstance) {
        LOG_ERROR("Application instance already exists!");
        return;
    }
    sInstance = this;

    Window::Init();
    mWindow = std::make_shared<Window>(
        settings.WindowTitle, settings.WindowWidth, settings.WindowHeight,
        settings.WindowResizable, settings.WindowFullscreen,
        settings.WindowDecorated);

    mVulkan = std::make_shared<Vulkan::VkCore>(mWindow);

    mSurface = std::shared_ptr<Surface>(Surface::CreateDynamic(
        mWindow, settings.UseDepth,
        ColorSpaceToImageFormat(settings.WindowColorSpace)));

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
    Scripting::Shutdown();
    Logger::Shutdown();
    Profiler::Shutdown();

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
        std::chrono::duration<f32> dt = currentTime - lastTime;
        lastTime = currentTime;

        uvec2 windowSize = mWindow->GetSize();
        if (windowSize.x == 0 || windowSize.y == 0) {
            continue;
        }

        Profiler::Get().Start("GPU wait");
        u32 imageIndex = mSurface->AcquireNextImage();
        Profiler::Get().Stop("GPU wait");

        mCommandBuffer->Begin(imageIndex);

        Profiler::Get().Start("Global Update");
        Scripting::Get()->GetScriptApi().OnUpdate(dt.count());

        for (ILayer *layer : mLayers) {
            layer->OnUpdate(dt.count());
        }
        Profiler::Get().Stop("Global Update");

        Profiler::Get().Start("Global Render");
        for (ILayer *layer : mLayers) {
            layer->OnRender(dt.count());
        }
        Profiler::Get().Stop("Global Render");

        mCommandBuffer->End();
        mSurface->SubmitCommandBuffer(mCommandBuffer);
    }

    mVulkan->WaitIdle();
    Shutdown();
}

void Application::WaitGpuIdle() { mVulkan->WaitIdle(); }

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