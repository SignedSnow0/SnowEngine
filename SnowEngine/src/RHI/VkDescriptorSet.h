#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/DescriptorSet.h"

namespace SnowEngine::Vulkan {
class VkCore;
class VkPipeline;

class VkDescriptorSet : public DescriptorSet {
public:
    VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                    const Vulkan::VkPipeline *pipeline, u32 setIndex, u32 count,
                    u32 maxVariableDescriptorCount);
    ~VkDescriptorSet();

    inline ::VkDescriptorSet GetDescriptorSet(u32 index) const {
        if (mDescriptorSets.empty()) {
            return VK_NULL_HANDLE;
        }
        return mDescriptorSets.size() == 1 ? mDescriptorSets[0]
                                           : mDescriptorSets[index];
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

    void BindTexture(u32 binding, u32 arrayElement, Texture *texture,
                     u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;
    void BindTexture(const std::string &binding, u32 arrayElement,
                     Texture *texture, u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;

    b8 HasBinding(const std::string &binding) const override;

    void BindImage(u32 binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;
    void BindImage(const std::string &binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;

    void BindImage(u32 binding, u32 arrayElement, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;
    void BindImage(const std::string &binding, u32 arrayElement, Image *image,
                   u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;

    void BindAccelerationStructure(
        u32 binding, const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    void BindAccelerationStructure(
        const std::string &binding,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    void BindAccelerationStructure(
        u32 binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    void BindAccelerationStructure(
        const std::string &binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;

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
    void BindStorageBuffer(const std::string &binding, u32 descriptorIndex,
                           const StorageBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                            const StorageBufferImpl *buffer, u32 frameIndex,
                            VkDeviceSize offset,
                            VkDeviceSize range) const override;
    void BindIndirectBuffer(const std::string &binding,
                            const IndirectBufferImpl *buffer, u32 frameIndex,
                            VkDeviceSize offset,
                            VkDeviceSize range) const override;
    void BindIndirectBuffer(u32 binding, const IndirectBufferImpl *buffer,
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

    b8 mIsVariableDescriptorCount;
    u32 mMaxVariableDescriptorCount;
};
} // namespace SnowEngine::Vulkan