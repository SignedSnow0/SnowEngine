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
    void CreateImageView(VkImageUsageFlags usage, b8 separateViews);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;

    u32 mMipLevels{1};
    u32 mSampleCount{1};
    std::vector<VkImageLayout> mImageLayouts;

    u32 mArrayLayers{1};

    VkImageView mGlobalImageView{VK_NULL_HANDLE};
    std::vector<VkImageView> mLayerImageViews;
    std::vector<VkImageView> mMipImageViews;

    VmaAllocation mAllocation{VK_NULL_HANDLE};
};
} // namespace SnowEngine::Vulkan