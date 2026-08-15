#pragma once

#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Graphics/Material.h"
#include "Graphics/Mesh.h"

namespace SnowEngine {
namespace Vulkan {
class VkCommandBuffer;
class VkGraphicsPipeline;
} // namespace Vulkan

class Model {
public:
    void Draw(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const;

    Asset<Vulkan::VkGraphicsPipeline> Pipeline() const {
        if (mMaterials.empty()) {
            LOG_ERROR("Model has no materials");
            return Asset<Vulkan::VkGraphicsPipeline>();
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