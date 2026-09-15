#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/Types.h"
#include "Core/Window.h"
#include "Graphics/Graphics.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Surface.h"
#include "Graphics/Renderer/Texture.h"
#include "Graphics/Renderer/Types.h"
#include "Scripting/ScriptingCore.h"

namespace SnowEngine {
class Window;
class CommandBuffer;
class Surface;
class Scene;
class Graphics;
class ILayer;

namespace Vulkan {
class VkCore;
} // namespace Vulkan

struct ApplicationSettings {
    std::string WindowTitle{"SnowEngine App"};
    u32 WindowWidth{1280};
    u32 WindowHeight{720};
    b8 WindowResizable{true};
    b8 WindowFullscreen{false};
    b8 WindowDecorated{true};
    ColorSpace WindowColorSpace{ColorSpace::sRGB};

    b8 UseDepth{false};
};

class Application;

class SceneChangedEvent
    : public IEvent<Application, const std::shared_ptr<Scene> &> {};

/**
 *@brief Represents the main class that runs the application loop. It is
 * implemented as a singleton accessed by the static method Application::Get().
 *
 * To handle creation/destruction of resources use the appropriate virtual
 * methods:
 *
 * - OnInit() - called after the application is initialized, use this to create
 * resources.
 *
 * - OnShutdown() - called before the application is destroyed, use this to
 * destroy resources.
 *
 * To add custom behavior to the application create a custom ILayer and add it
 * to the application using AddLayer().
 */
class Application {
public:
    virtual ~Application() = default;

    SceneChangedEvent &GetSceneChangedEvent() { return mSceneChangedEvent; }

    const std::shared_ptr<Window> &GetWindow() const { return mWindow; }
    const std::shared_ptr<CommandBuffer> &GetCommandBuffer() const {
        return mCommandBuffer;
    }
    const std::shared_ptr<Surface> &GetSurface() const { return mSurface; }
    const std::shared_ptr<Scene> &GetActiveScene() const { return mScene; }
    const std::shared_ptr<Vulkan::VkCore> &GetGraphicsCore() const {
        return mVulkan;
    }
    Graphics *GetGraphicsLayer() const { return mGraphicsLayer; }

    void SetActiveScene(const std::shared_ptr<Scene> &scene);

    /**
     * @brief Start the application loop. This method will run until the default
     * window is closed.
     *
     */
    void Run();
    /**
     * @brief Blocks CPU execution until the GPU has finished executing all
     * submitted commands.
     */
    void WaitGpuIdle();

    static Application *Get() { return sInstance; }

protected:
    virtual void OnUpdate(f32 dt) {};
    virtual void OnRender(f32 dt) {};

    virtual void OnInit() {};
    virtual void OnShutdown() {};

    void AddGraphicsLayer(Graphics *graphicsLayer);

    void AddLayer(ILayer *layer);
    void RemoveLayer(ILayer *layer);

    virtual ApplicationSettings CreateSettings() {
        return ApplicationSettings();
    };

private:
    void Init(ApplicationSettings settings);
    void Shutdown();

    std::shared_ptr<Window> mWindow;

    std::shared_ptr<Vulkan::VkCore> mVulkan;
    std::shared_ptr<Surface> mSurface;
    std::shared_ptr<CommandBuffer> mCommandBuffer;

    std::shared_ptr<Scene> mScene;

    std::vector<ILayer *> mLayers;
    Graphics *mGraphicsLayer;

    SceneChangedEvent mSceneChangedEvent;

    static Application *sInstance;
};

/**
 * @brief Create a Application object. This function must be implemented by the
 * user in order to create a custom application class that inherits from
 * Application.
 */
Application *CreateApplication();
} // namespace SnowEngine