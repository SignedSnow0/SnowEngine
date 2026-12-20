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

/**
 * @brief Event emitted when the application switches to a new scene.
 */
class SceneChangedEvent
    : public IEvent<Application, const std::shared_ptr<Scene> &> {};

/**
 * @brief The main class for the engine. It manages the lifecycle of the
 * subsystems, the active scene, and the render device. It also provides a main
 * loop for stepping through frames and handling updates.
 *
 * The Application class is responsible for initializing the engine, managing
 * the active scene, and coordinating the various subsystems. It provides a
 * main loop that handles updates, rendering, and synchronization between the
 * CPU and GPU. The Application class also allows for the addition of custom
 * systems and shutdown hooks, enabling developers to extend the engine's
 * functionality and perform cleanup tasks during shutdown.
 *
 * @note The Application class is designed to be a singleton, and only one
 * instance should exist at any given time. Use Application::Get() to access the
 * singleton instance.
 */
class Application {
public:
    /** @brief Shuts down the application and releases all resources. */
    ~Application();

    /**
     * @brief Initializes the application with an offscreen viewport.
     *
     * Mainly used for attaching the engine to an editor.
     */
    static b8 Initialize(uvec2 extent, u32 imageCount, b8 enableValidation);
    /**
     * @brief Shut down the application and clean up resources.
     *
     * This method performs a graceful shutdown of the application, releasing
     * all allocated resources, stopping any running systems, and ensuring that
     * all subsystems are properly terminated. It also calls any registered
     * shutdown hooks to allow for custom cleanup operations. After calling this
     * method, the application instance should not be used again, and any
     * further calls to its methods may result in undefined behavior.
     */
    static void Shutdown();

    /**
     * @brief Gets the event emitted when the active scene changes.
     *
     * @return SceneChangedEvent& The scene-changed event.
     */
    [[nodiscard]] SceneChangedEvent &GetSceneChangedEvent() {
        return mSceneChangedEvent;
    }
    /**
     * @brief Gets the command buffer used for the current frame.
     *
     * @return const std::shared_ptr<CommandBuffer>& The active command buffer.
     */
    [[nodiscard]] const std::shared_ptr<CommandBuffer> &
    GetCommandBuffer() const {
        return mCommandBuffer;
    }
    /**
     * @brief Gets the number of frames in flight.
     *
     * @return u32 The frame (image) count.
     */
    [[nodiscard]] u32 GetFrameCount() const { return mImageCount; }
    /**
     * @brief Gets the current viewport extent.
     *
     * @return uvec2 The viewport width and height in pixels.
     */
    [[nodiscard]] uvec2 GetViewportExtent() const { return mExtent; }
    /**
     * @brief Gets the currently active scene.
     *
     * @return const std::shared_ptr<Scene>& The active scene.
     */
    [[nodiscard]] const std::shared_ptr<Scene> &GetActiveScene() const {
        return mScene;
    }
    /**
     * @brief Gets the render device used by the application.
     *
     * @return const std::shared_ptr<IRenderDevice>& The render device.
     */
    [[nodiscard]] const std::shared_ptr<IRenderDevice> &
    GetRenderDevice() const {
        return mRenderDevice;
    }
    /**
     * @brief Gets the job system used for parallel work.
     *
     * @return JobSystem* The job system instance.
     */
    [[nodiscard]] JobSystem *GetJobSystem() const { return mJobSystem.get(); }
    /**
     * @brief Gets the current engine mode (Edit, Play, or Paused).
     *
     * @return EngineMode The current mode.
     */
    [[nodiscard]] EngineMode GetMode() const { return mMode; }
    /**
     * @brief Gets the fixed simulation time step.
     *
     * @return f32 The fixed delta time in seconds.
     */
    [[nodiscard]] f32 GetFixedDeltaTime() const { return mFixedDeltaTime; }
    /**
     * @brief Checks whether the application is currently in Play Mode.
     *
     * @return b8 True if the engine mode is EngineMode::Play.
     */
    [[nodiscard]] b8 IsInPlayMode() const { return mMode == EngineMode::Play; }

    /**
     * @brief Set the Fixed Delta Time object
     *
     * The fixed delta time is the time step used for fixed update loops, such
     * as physics simulations. It determines how often the fixed update logic is
     * executed, regardless of the frame rate.
     */
    void SetFixedDeltaTime(f32 fixedDt);
    /**
     * @brief Set the current active scene for the application.
     *
     * This method sets the active scene that the application will use for
     * rendering and updating. It also triggers the SceneChangedEvent to notify
     * any listeners about the scene change.
     */
    void SetActiveScene(const std::shared_ptr<Scene> &scene);
    /**
     * @brief Set the viewport extent for rendering.
     *
     * This method sets the dimensions of the viewport used for rendering. It
     * affects how the scene is projected onto the screen and can be used to
     * adjust the rendering resolution.
     */
    void SetViewportExtent(uvec2 extent) { mExtent = extent; }

    /**
     * @brief Enter Play Mode object
     *
     * This method transitions the application into Play Mode, where the scene
     * is actively simulated and rendered. It saves the current state of the
     * scene so that it can be restored when exiting Play Mode.
     *
     * @return b8 True if the transition to Play Mode was successful, false
     * otherwise.
     */
    b8 EnterPlayMode();
    /**
     * @brief Pause Play Mode object
     *
     * This method pauses the simulation and rendering of the scene while in
     * Play Mode. It allows for temporary halting of the application's active
     * state without exiting Play Mode.
     */
    void PausePlayMode();
    /**
     * @brief Resume Play Mode object
     *
     * This method resumes the simulation and rendering of the scene after it
     * has been paused in Play Mode. It allows for continuing the application's
     * active state from where it was paused.
     */
    void ResumePlayMode();
    /**
     * @brief Exit Play Mode object
     *
     * This method exits Play Mode and returns the application to Edit Mode.
     * It restores the scene to its state before entering Play Mode.
     */
    void ExitPlayMode();

    /**
     * @brief Add a system to the application
     *
     * This method adds a system to the application, allowing it to participate
     * in the update and render cycles. Systems can be used to implement various
     * functionalities, such as physics, AI, or rendering.
     * The application takes ownership of the system and will manage its
     * lifecycle. On shutdown, the application will automatically delete the
     * systems in reverse registration order.
     */
    void AddSystem(ISystem *system);
    /**
     * @brief Remove a system from the application
     *
     * This method removes a system from the application. The application will
     * no longer manage the system's lifecycle, and it will not participate in
     * the update and render cycles.
     */
    void RemoveSystem(ISystem *system);

    /**
     * @brief Add a shutdown hook to the application
     *
     * This method allows you to register a function that will be called when
     * the application is shutting down. Shutdown hooks can be used to perform
     * cleanup tasks, save state, or release resources before the application
     */
    void AddShutdownHook(std::function<void()> hook);

    /**
     * @brief Wait for a specific frame to complete execution
     *
     * This method blocks the CPU until the GPU has finished executing all
     * commands for the specified frame index.
     *
     * @note This function is expensive and should be used sparingly, as it
     * can stall the CPU and GPU synchronization. Use it only when necessary,
     * such as for debugging or ensuring that resources are not modified while
     * still in use by the GPU.
     */
    void WaitForFrame(u32 frameIndex);

    /**
     * @brief Step the application through a single frame
     *
     * This method advances the application by one frame, performing updates,
     * rendering, and any necessary synchronization. It handles fixed and
     * variable time steps, ensuring that the application runs smoothly
     * regardless of the frame rate.
     *
     * @param frameIndex The index of the frame to step through. This is used
     * for synchronization and resource management.
     * @param dt The delta time (in seconds) since the last frame. This value is
     * used for updating the application state and can be used for time-based
     * calculations.
     * @param postRenderRecord An optional callback function that will be called
     * after the rendering commands have been recorded for the current frame.
     * This can be used to perform additional operations or cleanup after
     * @param waitBeforeBegin A boolean flag indicating whether to wait for the
     * GPU to finish executing the previous frame before beginning the current
     * frame. If true, the CPU will block until the GPU is idle, ensuring that
     * resources are not modified while still in use by the GPU. If false, the
     * CPU will proceed without waiting, which may lead to resource contention
     * if not managed carefully.
     */
    void Step(u32 frameIndex, f32 dt,
              std::function<void(const std::shared_ptr<CommandBuffer> &)>
                  postRenderRecord = nullptr,
              b8 waitBeforeBegin = true);

    /**
     * @brief Wait for the GPU to finish executing all commands and become idle.
     *
     * This method blocks the CPU until the GPU has completed all submitted
     * commands and is in an idle state. It is useful for ensuring that all
     * rendering and compute operations have finished before proceeding with
     * resource cleanup or other operations that depend on GPU completion.
     *
     * @note This function is expensive and should be used sparingly, as it
     * can stall the CPU and GPU synchronization. Use it only when necessary,
     * such as for debugging or ensuring that resources are not modified while
     * still in use by the GPU.
     */
    void WaitGpuIdle();

    /**
     * @brief Get the singleton instance of the Application class
     */
    static std::unique_ptr<Application> &Get() { return sInstance; }

private:
    Application() = default;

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

    static std::unique_ptr<Application> sInstance;
};
} // namespace SnowEngine
