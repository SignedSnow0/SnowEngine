#pragma once

#include "Material.h"
#include "Mesh.h"

namespace SnowEngine {
class Model {
public:
    ~Model();

    void Draw(VkCommandBuffer *commandBuffer) const;

private:
    Model() = default;

    std::vector<Mesh *> mMeshes;
    std::vector<Material *> mMaterials;

    std::vector<Model *> mChildren;

    friend class AssetLoader;
};
} // namespace SnowEngine