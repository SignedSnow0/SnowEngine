#pragma once

#include <memory>
#include <vector>

#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Texture.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkImage : public Image {
public:
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, b8 separateViews);
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageLayout layout, const void *data,
            u32 arrayLayers, u32 mipLevels, b8 separateViews);
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format);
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

    inline void ResetLayouts() override {
        mImageLayouts.assign(mMipLevels, VK_IMAGE_LAYOUT_UNDEFINED);
    }

    inline ::VkImage GetImage() const { return mImage; }
    inline VkImageView GetImageView() const { return mGlobalImageView; }
    inline VkImageView GetMipImageView(u32 mipLevel) const {
        return mMipImageViews[mipLevel];
    }
    inline VkImageView GetArrayImageView(u32 arrayLayer) const {
        return mLayerImageViews[arrayLayer];
    }
    inline VkImageLayout GetLayout(u32 mipLevel = 0) const {
        return mImageLayouts[mipLevel];
    }
    inline VkFormat GetFormat() const { return mFormat; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageUsageFlags usage, b8 separateViews);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;

    u32 mMipLevels{1};
    std::vector<VkImageLayout> mImageLayouts;

    u32 mArrayLayers{1};

    VkImageView mGlobalImageView{VK_NULL_HANDLE};
    std::vector<VkImageView> mLayerImageViews;
    std::vector<VkImageView> mMipImageViews;

    VkDeviceMemory mImageMemory{VK_NULL_HANDLE};
};
} // namespace SnowEngine::Vulkan