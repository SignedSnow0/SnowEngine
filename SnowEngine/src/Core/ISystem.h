#pragma once

#include <memory>

#include "Core/Types.h"

namespace SnowEngine {
class Scene;

/**
 * @brief Runtime simulation mode governing which systems tick.
 *
 * - Edit:   Editor camera & scene inspection; FixedUpdate does not run and
 *           gameplay/physics state is not mutated.
 * - Play:   Full simulation loop with deterministic FixedUpdate accumulator on
 *           a cloned runtime scene that restores cleanly on ExitPlayMode().
 * - Paused: Simulation frozen mid-Play; rendering continues so the user can
 *           inspect the paused frame.
 */
enum class EngineMode : u8 {
    Edit = 0,   ///< Editor inspection mode; no fixed simulation updates.
    Play = 1,   ///< Full deterministic simulation loop.
    Paused = 2, ///< Simulation frozen mid-Play; rendering continues.
};

/**
 * @brief Ordered execution phases within each Application::Step().
 *
 * Physics plugs into OnFixedUpdate, Animation/Audio/Scripts into OnUpdate,
 * TransformPropagation into OnPostUpdate, and Rendering into OnExtract +
 * OnRender.
 */
enum class UpdatePhase : u8 {
    PreUpdate = 0, ///< Early frame setup before simulation.
    FixedUpdate,   ///< Fixed-timestep physics and simulation.
    Update,        ///< Variable-timestep animation, audio, and scripts.
    PostUpdate,    ///< Transform propagation after updates.
    Extract,       ///< Extracts scene data for rendering.
    Render,        ///< Records and submits GPU work.
};

/**
 * @brief Per-frame / per-fixed-tick context delivered to every ISystem phase.
 */
struct StepContext {
    /**
     * Frame dt for variable-step phases, or FixedDeltaTime inside FixedUpdate.
     */
    f32 DeltaTime{0.0f};
    /** Configured fixed simulation step (default 1/60 s). */
    f32 FixedDeltaTime{1.0f / 60.0f};
    /** Remainder fraction [0, 1) of the fixed-step accumulator for smooth
     *  render interpolation between physics ticks. */
    f32 InterpolationAlpha{1.0f};
    /** Active frame-in-flight index for GPU-buffered systems. */
    u32 FrameIndex{0};
    /** Current runtime mode (Edit / Play / Paused). */
    EngineMode Mode{EngineMode::Edit};
    /** Active scene for this frame (may be nullptr). */
    Scene *ActiveScene{nullptr};
};

/**
 * @brief Modular subsystem interface for Rendering, Transform Propagation,
 * Physics, Audio, Animation, Scripting, etc.
 *
 * Systems are attached to Application in deterministic phase order.
 */
class ISystem {
public:
    /** @brief Destroys the system interface. */
    virtual ~ISystem() = default;

    /**
     * @brief Gets the system name used for diagnostics.
     *
     * @return const char* The system name.
     */
    virtual const char *GetName() const { return "System"; }

    /**
     * @brief Called when the system is attached to the application.
     */
    virtual void OnAttach() {}
    /**
     * @brief Called when the system is detached from the application.
     */
    virtual void OnDetach() {}
    /**
     * @brief Called when the active scene changes.
     *
     * @param scene The new active scene.
     */
    virtual void OnSceneChanged(const std::shared_ptr<Scene> &scene) {
        (void)scene;
    }
    /**
     * @brief Called when the runtime engine mode changes.
     *
     * @param previousMode The mode before the change.
     * @param newMode The mode after the change.
     */
    virtual void OnModeChanged(EngineMode previousMode, EngineMode newMode) {
        (void)previousMode;
        (void)newMode;
    }

    /** Input polling, frame counters, pre-simulation setup. */
    virtual void OnPreUpdate(const StepContext &ctx) { (void)ctx; }
    /** Deterministic fixed-dt simulation (Physics, gameplay). Runs only in
     *  EngineMode::Play. */
    virtual void OnFixedUpdate(const StepContext &ctx) { (void)ctx; }
    /** Variable-dt update (Animation, Audio, Cameras, Scripts). */
    virtual void OnUpdate(const StepContext &ctx) { (void)ctx; }
    /** Late update (TransformPropagation, constraints, bounds). */
    virtual void OnPostUpdate(const StepContext &ctx) { (void)ctx; }
    /** Snapshot ECS world state into renderer-facing structures. */
    virtual void OnExtract(const StepContext &ctx) { (void)ctx; }
    /** Record GPU commands for the current frame. */
    virtual void OnRender(const StepContext &ctx) { (void)ctx; }
};
} // namespace SnowEngine
