#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "Core/Application.h"
#include "Core/AssetPool.hpp"
#include "Graphics/Texture.h"
#include "RHI/VkDescriptorSet.hpp"
#include "RHI/VkSurface.h"

namespace SnowEngine {
namespace Vulkan {
class VkGraphicsPipeline;
class VkCommandBuffer;
template <typename T> class VkUniformBuffer;
} // namespace Vulkan

class Material {

public:
    Material(const Asset<Vulkan::VkGraphicsPipeline> &pipeline,
             uint32_t setIndex);

    const Asset<Vulkan::VkGraphicsPipeline> &Pipeline() const {
        return mPipeline;
    }

    void Bind(std::shared_ptr<Vulkan::VkCommandBuffer> commandBuffer) const;

    void SetTexture(const std::string &binding, Asset<Texture> texture);

    template <typename T>
    void SetUniformBuffer(const std::string &binding,
                          Vulkan::VkUniformBuffer<T> *buffer) {
        for (uint32_t i = 0;
             i < Application::Get()->GetSurface()->GetImageCount(); i++) {
            mDescriptorSet->BindUniformBuffer(binding, buffer, i);
        }
    }

private:
    Asset<Vulkan::VkGraphicsPipeline> mPipeline;
    std::shared_ptr<Vulkan::VkDescriptorSet> mDescriptorSet;

    std::unordered_map<std::string, Asset<Texture>> mBoundTextures;
};
} // namespace SnowEngine