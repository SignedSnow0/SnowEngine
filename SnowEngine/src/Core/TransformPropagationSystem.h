#pragma once

#include "Core/ISystem.h"

namespace SnowEngine {
class Scene;

/**
 * @brief Propagates local TransformComponent hierarchies into
 * WorldTransformComponent once per frame in UpdatePhase::PostUpdate.
 *
 * Computes world matrices, caches previous-frame world matrices for motion
 * vectors, computes InverseTranspose only when a matrix changes, and bumps
 * WorldTransformComponent::Version so downstream systems (GpuScene,
 * ShadowMapping, RayTracing, LightManager, Physics, Audio) read precomputed
 * world transforms with zero redundant traversals or EnTT update hooks.
 */
class TransformPropagationSystem final : public ISystem {
public:
    const char *GetName() const override { return "TransformPropagation"; }

    void OnPostUpdate(const StepContext &ctx) override;

    /** Immediately updates WorldTransformComponent for all entities in @p scene. */
    static void Propagate(Scene &scene);
};
} // namespace SnowEngine
