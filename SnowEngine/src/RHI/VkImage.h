#pragma once

#include <memory>
#include <vector>

#include <vk_mem_alloc.h>
#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Texture.h"
namespace SnowEngine::Vulkan {
class VkCore;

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

class VkImage : public Image {
public:
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, b8 separateViews,
            u32 sampleCount = 1, const std::string &debugName = "");
    /**
     * @brief Creates an image that is bound into a shared (aliased) memory
     * heap, the Vulkan equivalent of a placed resource.
     *
     * @param aliasedHeap In/out owner of the heap the image is bound into.
     * When it holds no allocation, a fresh heap is allocated sized to this
     * image's real memory requirements and returned through it. When it
     * already holds a heap, the image is bound into it at offset zero; if the
     * image does not fit (size or memory type), the image silently falls back
     * to a dedicated allocation of its own. Ownership of the heap is shared:
     * it is freed when the last image bound to it is destroyed.
     */
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, b8 separateViews, u32 sampleCount,
            const std::string &debugName, std::shared_ptr<void> &aliasedHeap);
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageLayout layout, const void *data,
            u32 arrayLayers, u32 mipLevels, b8 separateViews,
            const std::string &debugName = "");
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format, const std::string &debugName = "");
    ~VkImage();

    inline uvec2 GetExtent() const override {
        return {mExtent.width, mExtent.height};
    }

    void ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                Image *dstImage) override;
    void Clear(const std::shared_ptr<CommandBuffer> &commandBuffer,
               const ClearColorValue &color, ImageLayout layout) override;

    void TrackLayout(VkImageLayout layout, u32 baseMipLevel = 0,
                     u32 mipLevelCount = 0, u32 baseArrayLayer = 0,
                     u32 arrayLayerCount = 0);

    inline ::VkImage GetImage() const { return mImage; }
    inline VkImageView GetImageView() const { return mGlobalImageView; }
    inline VkImageView GetMipImageView(u32 mipLevel) const {
        return mMipImageViews[mipLevel];
    }
    inline VkImageView GetArrayImageView(u32 arrayLayer) const {
        return mLayerImageViews[arrayLayer];
    }
    inline VkImageLayout GetLayout(u32 mipLevel = 0, u32 arrayLayer = 0) const {
        const u32 index = mipLevel * mArrayLayers + arrayLayer;
        return index < mImageLayouts.size() ? mImageLayouts[index]
                                            : VK_IMAGE_LAYOUT_UNDEFINED;
    }
    inline VkFormat GetFormat() const { return mFormat; }
    inline u32 GetMipLevels() const { return mMipLevels; }
    inline u32 GetArrayLayers() const { return mArrayLayers; }

private:
    void AllocateImage(VkImageUsageFlags usage);
    void AllocateImage(VkImageUsageFlags usage, std::shared_ptr<void> &aliasedHeap);
    void CreateImageView(VkImageUsageFlags usage, b8 separateViews);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    // True when this object created the VkImage and must destroy it. Images
    // wrapping externally created handles (for example swapchain images) are
    // not destroyed here.
    b8 mOwnsImage{false};

    u32 mMipLevels{1};
    u32 mSampleCount{1};
    std::vector<VkImageLayout> mImageLayouts;

    u32 mArrayLayers{1};

    VkImageView mGlobalImageView{VK_NULL_HANDLE};
    std::vector<VkImageView> mLayerImageViews;
    std::vector<VkImageView> mMipImageViews;

    VmaAllocation mAllocation{VK_NULL_HANDLE};
    // Shared ownership of the aliased heap this image is bound into, if any.
    // Keeps the heap alive until the last image bound to it is destroyed.
    std::shared_ptr<void> mAliasedHeap;
};
} // namespace SnowEngine::Vulkan