#pragma once

#include "Material.h"
#include "Mesh.h"

#include "Core/AssetPool.hpp"

namespace SnowEngine {
class Model {
public:
    void Draw(VkCommandBuffer *commandBuffer) const;

private:
    Model() = default;

    std::vector<Asset<Mesh>> mMeshes;
    std::vector<Asset<Material>> mMaterials;

    std::vector<Asset<Model>> mChildren;

    friend class AssetLoader;
};
} // namespace SnowEngine