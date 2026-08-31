#pragma once

#include <map>
#include <memory>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/DescriptorSet.h"
#include "Graphics/Renderer/Texture.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkCore.h"
#include "RHI/VkPipeline.h"

namespace SnowEngine::Vulkan {

class VkImageSampler : public ImageSampler {
public:
    VkImageSampler(std::shared_ptr<VkCore> vkCore, AddressMode addressMode,
                   FilterMode filterMode, BorderColor borderColor,
                   CompareOp compareOp);
    ~VkImageSampler();

    inline VkSampler GetSampler() const { return mSampler; }

private:
    void CreateSampler(VkSamplerAddressMode addressMode, VkFilter filterMode,
                       VkBorderColor borderColor, VkCompareOp compareOp);

    std::shared_ptr<VkCore> mVkCore;
    VkSampler mSampler;
};

class VkDescriptorSet : public DescriptorSet {
public:
    VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                    const Vulkan::VkPipeline *pipeline, u32 setIndex,
                    u32 count);
    ~VkDescriptorSet();

    inline ::VkDescriptorSet GetDescriptorSet(u32 index) const {
        return mDescriptorSets[index];
    }
    inline u32 SetIndex() const { return mSetIndex; }
    inline const VkPipeline *Pipeline() const { return mPipeline; }

    void BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;
    void BindTexture(const std::string &binding, Texture *texture,
                     u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;

    void BindImage(u32 binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;
    void BindImage(const std::string &binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;

protected:
    void BindUniformBuffer(const std::string &binding,
                           const UniformBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    void BindUniformBuffer(u32 binding, const UniformBufferImpl *buffer,
                           u32 frameIndex, VkDeviceSize offset,
                           VkDeviceSize range) const override;

    void BindStorageBuffer(const std::string &binding,
                           const StorageBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    void BindStorageBuffer(u32 binding, const StorageBufferImpl *buffer,
                           u32 frameIndex, VkDeviceSize offset,
                           VkDeviceSize range) const override;

private:
    void CreateDescriptorPool(u32 count);
    void CreateDescriptorSets(u32 count);
    void CreateBindingMap();

    std::shared_ptr<VkCore> mVkCore;
    const VkPipeline *mPipeline;

    u32 mSetIndex;
    std::map<std::string, u32> mBindingMap;
    std::vector<::VkDescriptorSet> mDescriptorSets;
    VkDescriptorPool mDescriptorPool;
};
} // namespace SnowEngine::Vulkan