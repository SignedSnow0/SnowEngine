#pragma once

#include "Core/ISystem.h"
#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Legacy compatibility base class adapting old OnUpdate(dt)/OnRender(dt)
 * layers to the phase-driven ISystem pipeline. New subsystems should inherit
 * directly from ISystem.
 */
class ILayer : public ISystem {
public:
    /** @brief Destroys the layer. */
    ~ILayer() override = default;

    /**
     * @brief Called once per frame with the frame delta time.
     *
     * @param dt The delta time in seconds since the previous frame.
     */
    virtual void OnUpdate(f32 dt) { (void)dt; }
    /**
     * @brief Called once per frame to render the layer.
     *
     * @param dt The delta time in seconds since the previous frame.
     */
    virtual void OnRender(f32 dt) { (void)dt; }

    void OnUpdate(const StepContext &ctx) override { OnUpdate(ctx.DeltaTime); }
    void OnRender(const StepContext &ctx) override { OnRender(ctx.DeltaTime); }
};
} // namespace SnowEngine
