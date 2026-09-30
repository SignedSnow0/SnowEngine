#pragma once

#include <map>
#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Mesh.h"
#include "Graphics/Renderer/AccelerationStructure.h"
#include "Graphics/Renderer/Vertex.h"

namespace SnowEngine {
class CommandBuffer;
class DescriptorSet;
class ICamera;
class Image;
class Material;
class RayTracingPipeline;
class Scene;
class Texture;

class RayTracing {
public:
    RayTracing() = default;
    ~RayTracing() = default;

    void OnSceneChanged(const std::shared_ptr<Scene> &scene);

    void Update();

    const TopLevelAccelerationStructure *
    GetTopLevelAccelerationStructure() const {
        return mTopLevelAccelerationStructure.get();
    }

private:
    std::shared_ptr<Scene> mScene;

    std::unordered_map<Asset<Mesh>,
                       std::unique_ptr<BottomLevelAccelerationStructure>>
        mBottomLevelAccelerationStructures;
    std::unique_ptr<TopLevelAccelerationStructure>
        mTopLevelAccelerationStructure;
    std::vector<AccelerationStructureInstance> mInstances;
};
} // namespace SnowEngine