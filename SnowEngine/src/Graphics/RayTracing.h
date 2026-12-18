#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/AccelerationStructure.h"

namespace SnowEngine {
class CommandBuffer;
class Scene;

class RayTracing {
public:
    RayTracing() = default;
    ~RayTracing() = default;

    void OnSceneChanged(const std::shared_ptr<Scene> &scene);

    void Update(const std::shared_ptr<CommandBuffer> &commandBuffer = nullptr,
                u32 frameIndex = 0);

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