#pragma once

#include "Core/AssetPool.hpp"
#include "Material.h"
#include "Mesh.h"
#include "RHI/VkGraphicsPipeline.h"

namespace SnowEngine {
class Model {
public:
    void Draw(VkCommandBuffer *commandBuffer) const;

    Asset<VkGraphicsPipeline> Pipeline() const {
        if (mMaterials.empty()) {
            LOG_ERROR("Model has no materials");
            return Asset<VkGraphicsPipeline>();
        }
        return mMaterials[0]->Pipeline();
    }

    const std::vector<Asset<Mesh>> &Meshes() const { return mMeshes; }
    const std::vector<Asset<Material>> &Materials() const { return mMaterials; }
    const std::vector<Asset<Model>> &Children() const { return mChildren; }

private:
    Model() = default;

    std::vector<Asset<Mesh>> mMeshes;
    std::vector<Asset<Material>> mMaterials;

    std::vector<Asset<Model>> mChildren;

    friend class AssetLoader;
};
} // namespace SnowEngine