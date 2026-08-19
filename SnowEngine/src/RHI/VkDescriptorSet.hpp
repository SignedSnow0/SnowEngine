#pragma once

#include <map>
#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Graphics/DescriptorSet.h"
#include "Graphics/Texture.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkCore.h"
#include "RHI/VkGraphicsPipeline.hpp"

namespace SnowEngine::Vulkan {
class VkGraphicsPipeline;

class VkImageSampler : public ImageSampler {
public:
    VkImageSampler(std::shared_ptr<VkCore> vkCore);
    ~VkImageSampler();

    inline VkSampler GetSampler() const { return mSampler; }

private:
    void CreateSampler();

    std::shared_ptr<VkCore> mVkCore;
    VkSampler mSampler;
};

class VkDescriptorSet : public DescriptorSet {
public:
    VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                    const Vulkan::VkGraphicsPipeline *pipeline,
                    uint32_t setIndex, uint32_t count);
    ~VkDescriptorSet();

    inline ::VkDescriptorSet GetDescriptorSet(uint32_t index) const {
        return mDescriptorSets[index];
    }
    inline uint32_t SetIndex() const { return mSetIndex; }
    inline const VkGraphicsPipeline *Pipeline() const { return mPipeline; }

    void BindTexture(uint32_t binding, Texture *texture,
                     uint32_t frameIndex) const override;
    void BindTexture(const std::string &binding, Texture *texture,
                     uint32_t frameIndex) const override;

protected:
    void BindUniformBuffer(const std::string &binding,
                           const UniformBufferImpl *buffer, uint32_t frameIndex,
                           VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) const override;
    void BindUniformBuffer(uint32_t binding, const UniformBufferImpl *buffer,
                           uint32_t frameIndex, VkDeviceSize offset = 0,
                           VkDeviceSize range = VK_WHOLE_SIZE) const override;

private:
    void CreateDescriptorPool(uint32_t count);
    void CreateDescriptorSets(uint32_t count);
    void CreateBindingMap();

    std::shared_ptr<VkCore> mVkCore;
    const VkGraphicsPipeline *mPipeline;

    uint32_t mSetIndex;
    std::map<std::string, uint32_t> mBindingMap;
    std::vector<::VkDescriptorSet> mDescriptorSets;
    VkDescriptorPool mDescriptorPool;
};
} // namespace SnowEngine::Vulkan