#pragma once

#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Mesh;
class Material;
class CommandBuffer;
class Pipeline;
class ICamera;

class Model {
public:
    void Draw(std::shared_ptr<CommandBuffer> commandBuffer,
              const Pipeline *pipeline, const std::shared_ptr<ICamera> &camera,
              b8 bindMeshes = true, b8 bindMaterials = true) const;

    std::vector<Asset<Mesh>> &Meshes() { return mMeshes; }
    const std::vector<Asset<Mesh>> &Meshes() const { return mMeshes; }
    std::vector<Asset<Material>> &Materials() { return mMaterials; }
    const std::vector<Asset<Material>> &Materials() const { return mMaterials; }
    std::vector<Asset<Model>> &Children() { return mChildren; }
    const std::vector<Asset<Model>> &Children() const { return mChildren; }

private:
    Model() = default;

    std::vector<Asset<Mesh>> mMeshes;
    std::vector<Asset<Material>> mMaterials;

    std::vector<Asset<Model>> mChildren;

    friend class AssetLoader;
};
} // namespace SnowEngine