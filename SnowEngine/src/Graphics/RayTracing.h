#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/AccelerationStructure.h"

namespace SnowEngine {
class CommandBuffer;
class Scene;

/**
 * @brief Builds and maintains the bottom- and top-level acceleration
 * structures used for ray-traced global illumination.
 */
class RayTracing {
public:
    RayTracing() = default;
    /** @brief Releases acceleration structure resources. */
    ~RayTracing() = default;

    /**
     * @brief Rebinds the ray tracing structures to a new scene.
     *
     * @param scene The new active scene.
     */
    void OnSceneChanged(const std::shared_ptr<Scene> &scene);

    /**
     * @brief Rebuilds dirty bottom-level acceleration structures and the
     * top-level acceleration structure.
     *
     * @param commandBuffer An optional command buffer used to record the
     * builds; when null, the builds are submitted immediately.
     * @param frameIndex The frame-in-flight index.
     */
    void Update(const std::shared_ptr<CommandBuffer> &commandBuffer = nullptr,
                u32 frameIndex = 0);

    /**
     * @brief Gets the top-level acceleration structure.
     *
     * @return const TopLevelAccelerationStructure* The TLAS, or nullptr if not
     * built yet.
     */
    const TopLevelAccelerationStructure *
    GetTopLevelAccelerationStructure() const {
        return mTopLevelAccelerationStructure.get();
    }

    /** Monotonic generation counter incremented whenever the TLAS object is
     *  created, recreated, or destroyed (prevents raw-pointer ABA hazards). */
    u64 GetTlasGeneration() const { return mTlasGeneration; }

private:
    std::shared_ptr<Scene> mScene;

    std::unordered_map<Asset<Mesh>,
                       std::unique_ptr<BottomLevelAccelerationStructure>>
        mBottomLevelAccelerationStructures;
    std::unique_ptr<TopLevelAccelerationStructure>
        mTopLevelAccelerationStructure;
    std::vector<AccelerationStructureInstance> mInstances;
    u64 mTlasGeneration{0};
};
} // namespace SnowEngine