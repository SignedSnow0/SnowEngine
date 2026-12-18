#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/ISystem.h"
#include "Core/Types.h"

namespace SnowEngine {
class CommandBuffer;
class IRenderDevice;
class JobSystem;
class Scene;
class TransformPropagationSystem;
class Application;

class SceneChangedEvent
    : public IEvent<Application, const std::shared_ptr<Scene> &> {};

/**
 * @brief Modular engine runtime.
 *
 * Owns the render device, command buffers, active scene, runtime mode
 * (`Edit` / `Play` / `Paused`), fixed-timestep accumulator, and ordered
 * `ISystem` pipeline (`PreUpdate -> FixedUpdate -> Update -> PostUpdate ->
 * Extract -> Render`). Subsystems such as Rendering, Physics, Audio, Animation,
 * and Scripting register as `ISystem` modules without Core depending on them.
 */
class Application {
public:
    Application();
    virtual ~Application();

    SceneChangedEvent &GetSceneChangedEvent() { return mSceneChangedEvent; }

    const std::shared_ptr<CommandBuffer> &GetCommandBuffer() const {
        return mCommandBuffer;
    }
    u32 GetFrameCount() const { return mImageCount; }
    uvec2 GetViewportExtent() const { return mExtent; }
    const std::shared_ptr<Scene> &GetActiveScene() const { return mScene; }
    const std::shared_ptr<IRenderDevice> &GetRenderDevice() const {
        return mRenderDevice;
    }
    JobSystem *GetJobSystem() const { return mJobSystem.get(); }

    EngineMode GetMode() const { return mMode; }
    f32 GetFixedDeltaTime() const { return mFixedDeltaTime; }
    void SetFixedDeltaTime(f32 fixedDt);

    /** Transitions from Edit -> Play by cloning the active scene so runtime
     *  simulation never corrupts authored Edit-mode state. */
    b8 EnterPlayMode();
    void PausePlayMode();
    void ResumePlayMode();
    /** Transitions Play/Paused -> Edit, restoring the pre-Play scene snapshot. */
    void ExitPlayMode();

    void SetActiveScene(const std::shared_ptr<Scene> &scene);
    void SetViewportExtent(uvec2 extent) { mExtent = extent; }

    /** Registers a subsystem (takes ownership; detached and deleted on
     *  Shutdown in reverse registration order). */
    void AddSystem(ISystem *system);
    void RemoveSystem(ISystem *system);

    /** Registers a cleanup hook invoked during Shutdown after all systems are
     *  destroyed but while IRenderDevice is still alive (e.g. singleton GPU
     *  manager teardown). */
    void AddShutdownHook(std::function<void()> hook);

    /**
     * @brief Initializes a headless application with an offscreen viewport.
     */
    b8 InitHeadless(u32 width, u32 height, u32 imageCount,
                    b8 enableValidation = false);

    /** Waits for the GPU fence of @p frameIndex and flushes its deferred
     * deletions before recording the next frame into that slot. */
    void WaitForFrame(u32 frameIndex);

    /** Executes one full phase-driven frame (`PreUpdate -> FixedUpdate* ->
     *  Update -> PostUpdate -> Extract -> Render`) and submits it using
     *  @p frameIndex's fence. */
    void Step(u32 frameIndex, f32 dt,
              std::function<void(const std::shared_ptr<CommandBuffer> &)>
                  postRenderRecord = nullptr,
              b8 waitBeforeBegin = true);

    /** Blocks CPU execution until the GPU finishes all submitted commands. */
    void WaitGpuIdle();

    void Shutdown();

    static Application *Get() { return sInstance; }

protected:
    virtual void OnUpdate([[maybe_unused]] f32 dt) {}
    virtual void OnRender([[maybe_unused]] f32 dt) {}

    virtual void OnInit() {}
    virtual void OnShutdown() {}

    void AddLayer(ISystem *layer) { AddSystem(layer); }
    void RemoveLayer(ISystem *layer) { RemoveSystem(layer); }

private:
    b8 Initialize(uvec2 extent, u32 imageCount, b8 enableValidation);

    std::shared_ptr<IRenderDevice> mRenderDevice;
    std::shared_ptr<CommandBuffer> mCommandBuffer;
    std::unique_ptr<JobSystem> mJobSystem;

    std::shared_ptr<Scene> mScene;
    std::shared_ptr<Scene> mEditSceneSnapshot;

    std::unique_ptr<TransformPropagationSystem> mTransformSystem;
    std::vector<ISystem *> mSystems;
    std::vector<std::function<void()>> mShutdownHooks;

    EngineMode mMode{EngineMode::Edit};
    f32 mFixedDeltaTime{1.0f / 60.0f};
    f32 mFixedAccumulator{0.0f};
    u32 mMaxFixedStepsPerFrame{4};

    uvec2 mExtent{1280, 720};
    u32 mImageCount{2};

    SceneChangedEvent mSceneChangedEvent;

    static Application *sInstance;
};
} // namespace SnowEngine
