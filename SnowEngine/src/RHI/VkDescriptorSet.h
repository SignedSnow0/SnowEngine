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

/**
 * @brief Vulkan implementation of DescriptorSet backed by a VkDescriptorPool.
 */
class VkDescriptorSet : public DescriptorSet {
public:
    /**
     * @brief Creates the descriptor pool and per-frame descriptor sets.
     *
     * @param vkCore The Vulkan core.
     * @param pipeline The pipeline that declares the set layout.
     * @param setIndex The descriptor set index.
     * @param count The number of frames in flight.
     * @param maxVariableDescriptorCount The maximum variable descriptor count.
     */
    VkDescriptorSet(std::shared_ptr<VkCore> vkCore,
                    const Vulkan::VkPipeline *pipeline, u32 setIndex, u32 count,
                    u32 maxVariableDescriptorCount);
    /** @brief Releases the descriptor pool and sets. */
    ~VkDescriptorSet();

    /**
     * @brief Gets the Vulkan descriptor set for a frame index.
     *
     * @param index The frame-in-flight index.
     * @return ::VkDescriptorSet The descriptor set, or VK_NULL_HANDLE if empty.
     */
    inline ::VkDescriptorSet GetDescriptorSet(u32 index) const {
        if (mDescriptorSets.empty()) {
            return VK_NULL_HANDLE;
        }
        return mDescriptorSets.size() == 1 ? mDescriptorSets[0]
                                           : mDescriptorSets[index];
    }
    /**
     * @brief Gets the descriptor set index within the pipeline layout.
     *
     * @return u32 The set index.
     */
    inline u32 SetIndex() const { return mSetIndex; }
    /**
     * @brief Gets the pipeline that owns this descriptor set layout.
     *
     * @return const VkPipeline* The owning pipeline.
     */
    inline const VkPipeline *Pipeline() const { return mPipeline; }

    /**
     * @brief Binds a texture at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindTexture(u32 binding, Texture *texture, u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;
    /**
     * @brief Binds a texture at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindTexture(const std::string &binding, Texture *texture,
                     u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;

    /**
     * @brief Binds a texture into a descriptor array at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param arrayElement The descriptor array element index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindTexture(u32 binding, u32 arrayElement, Texture *texture,
                     u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;
    /**
     * @brief Binds a texture into a descriptor array at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param arrayElement The descriptor array element index.
     * @param texture The texture to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the texture is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindTexture(const std::string &binding, u32 arrayElement,
                     Texture *texture, u32 frameIndex,
                     ImageLayout layout = ImageLayout::Undefined,
                     std::optional<u32> mipLevel = std::nullopt) const override;

    /**
     * @brief Checks whether the descriptor set declares a named binding.
     *
     * @param binding The binding name to look up.
     * @return b8 True if the binding exists.
     */
    b8 HasBinding(const std::string &binding) const override;

    /**
     * @brief Binds an image at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindImage(u32 binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;
    /**
     * @brief Binds an image at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindImage(const std::string &binding, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;

    /**
     * @brief Binds an image into a descriptor array at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param arrayElement The descriptor array element index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindImage(u32 binding, u32 arrayElement, Image *image, u32 frameIndex,
                   ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;
    /**
     * @brief Binds an image into a descriptor array at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param arrayElement The descriptor array element index.
     * @param image The image to bind.
     * @param frameIndex The frame-in-flight index.
     * @param layout The layout the image is expected in.
     * @param mipLevel Optional mip level to bind.
     */
    void BindImage(const std::string &binding, u32 arrayElement, Image *image,
                   u32 frameIndex, ImageLayout layout = ImageLayout::Undefined,
                   std::optional<u32> mipLevel = std::nullopt) const override;

    /**
     * @brief Binds a top-level acceleration structure at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    void BindAccelerationStructure(
        u32 binding, const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    /**
     * @brief Binds a top-level acceleration structure at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    void BindAccelerationStructure(
        const std::string &binding,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    /**
     * @brief Binds a top-level acceleration structure into a descriptor array.
     *
     * @param binding The descriptor binding index.
     * @param arrayElement The descriptor array element index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    void BindAccelerationStructure(
        u32 binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;
    /**
     * @brief Binds a top-level acceleration structure into a named descriptor
     * array.
     *
     * @param binding The descriptor binding name.
     * @param arrayElement The descriptor array element index.
     * @param accelerationStructure The TLAS to bind.
     * @param frameIndex The frame-in-flight index.
     */
    void BindAccelerationStructure(
        const std::string &binding, u32 arrayElement,
        const TopLevelAccelerationStructure *accelerationStructure,
        u32 frameIndex) const override;

protected:
    /**
     * @brief Binds a uniform buffer at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param buffer The uniform buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindUniformBuffer(const std::string &binding,
                           const UniformBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    /**
     * @brief Binds a uniform buffer at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param buffer The uniform buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindUniformBuffer(u32 binding, const UniformBufferImpl *buffer,
                           u32 frameIndex, VkDeviceSize offset,
                           VkDeviceSize range) const override;

    /**
     * @brief Binds a storage buffer at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindStorageBuffer(const std::string &binding,
                           const StorageBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    /**
     * @brief Binds a storage buffer at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindStorageBuffer(u32 binding, const StorageBufferImpl *buffer,
                           u32 frameIndex, VkDeviceSize offset,
                           VkDeviceSize range) const override;
    /**
     * @brief Binds a storage buffer into a descriptor array at a named
     * binding.
     *
     * @param binding The descriptor binding name.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindStorageBuffer(const std::string &binding, u32 descriptorIndex,
                           const StorageBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    /**
     * @brief Binds a storage buffer into a descriptor array at a numeric
     * binding.
     *
     * @param binding The descriptor binding index.
     * @param descriptorIndex The descriptor array element index.
     * @param buffer The storage buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindStorageBuffer(u32 binding, u32 descriptorIndex,
                           const StorageBufferImpl *buffer, u32 frameIndex,
                           VkDeviceSize offset,
                           VkDeviceSize range) const override;
    /**
     * @brief Binds an indirect buffer at a named binding.
     *
     * @param binding The descriptor binding name.
     * @param buffer The indirect buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
    void BindIndirectBuffer(const std::string &binding,
                            const IndirectBufferImpl *buffer, u32 frameIndex,
                            VkDeviceSize offset,
                            VkDeviceSize range) const override;
    /**
     * @brief Binds an indirect buffer at a numeric binding.
     *
     * @param binding The descriptor binding index.
     * @param buffer The indirect buffer implementation.
     * @param frameIndex The frame-in-flight index.
     * @param offset The byte offset into the buffer.
     * @param range The number of bytes to expose.
     */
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
