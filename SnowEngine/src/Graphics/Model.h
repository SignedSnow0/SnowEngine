#pragma once

#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {
class Model {
public:
    void Draw(VkCommandBuffer *commandBuffer) const;

private:
    Model() = default;

    std::vector<std::shared_ptr<Mesh>> mMeshes;
    std::vector<std::shared_ptr<Material>> mMaterials;

    std::vector<std::unique_ptr<Model>> mChildren;

    friend class AssetLoader;
};
} // namespace SnowEngine