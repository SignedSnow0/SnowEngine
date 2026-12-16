#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class CommandBuffer;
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
    b8 UseDepth{false};
};

class Application;

class SceneChangedEvent
    : public IEvent<Application, const std::shared_ptr<Scene> &> {};

/**
 *@brief Represents the engine runtime. In the editor the application is
 * headless: it owns the Vulkan device, a fixed set of command buffers and the
 * registered layers, and renders one offscreen frame per Step() call instead
 * of running a window event loop.
 */
class Application {
public:
    virtual ~Application() = default;

    SceneChangedEvent &GetSceneChangedEvent() { return mSceneChangedEvent; }

    const std::shared_ptr<CommandBuffer> &GetCommandBuffer() const {
        return mCommandBuffer;
    }
    u32 GetFrameCount() const { return mImageCount; }
    uvec2 GetViewportExtent() const { return mExtent; }
    const std::shared_ptr<Scene> &GetActiveScene() const { return mScene; }
    const std::shared_ptr<Vulkan::VkCore> &GetGraphicsCore() const {
        return mVulkan;
    }
    Graphics *GetGraphicsLayer() const { return mGraphicsLayer; }

    void SetActiveScene(const std::shared_ptr<Scene> &scene);
    void SetViewportExtent(uvec2 extent) { mExtent = extent; }

    /**
     * @brief Initializes a headless application with an offscreen viewport.
     *
     * There is no swapchain or window: rendering targets are provided by the
     * layer render graph and read back through the C ABI. Returns false when
     * the Vulkan device could not be created.
     */
    b8 InitHeadless(u32 width, u32 height, u32 imageCount,
                    b8 enableValidation = false);

    /** Renders a single frame into the layer render graph. */
    void Step(u32 frameIndex, f32 dt);

    /**
     * @brief Blocks CPU execution until the GPU has finished executing all
     * submitted commands.
     */
    void WaitGpuIdle();

    void Shutdown();

    static Application *Get() { return sInstance; }

protected:
    virtual void OnUpdate(f32 dt) {};
    virtual void OnRender(f32 dt) {};

    virtual void OnInit() {};
    virtual void OnShutdown() {};

    void AddGraphicsLayer(Graphics *graphicsLayer);

    void AddLayer(ILayer *layer);
    void RemoveLayer(ILayer *layer);

private:
    b8 Initialize(uvec2 extent, u32 imageCount, b8 enableValidation);

    std::shared_ptr<Vulkan::VkCore> mVulkan;
    std::shared_ptr<CommandBuffer> mCommandBuffer;

    std::shared_ptr<Scene> mScene;

    std::vector<ILayer *> mLayers;
    Graphics *mGraphicsLayer{nullptr};

    uvec2 mExtent{1280, 720};
    u32 mImageCount{2};

    SceneChangedEvent mSceneChangedEvent;

    static Application *sInstance;
};

/**
 * @brief Create an Application object. This function must be implemented by a
 * standalone entry point in order to create a custom application class that
 * inherits from Application.
 */
Application *CreateApplication();
} // namespace SnowEngine
