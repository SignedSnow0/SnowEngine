#pragma once

#include <memory>
#include <vector>

#include <vulkan/vulkan.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Texture.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkImage : public Image {
public:
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageUsageFlags usage, VkImageLayout layout,
            u32 arrayLayers, u32 mipLevels, bool separateViews);
    VkImage(std::shared_ptr<VkCore> core, u32 width, u32 height,
            VkFormat format, VkImageLayout layout, const void *data,
            u32 arrayLayers, u32 mipLevels, bool separateViews);
    VkImage(std::shared_ptr<VkCore> core, ::VkImage image, u32 width,
            u32 height, VkFormat format);
    ~VkImage();

    void ChangeLayout(const std::shared_ptr<CommandBuffer> &commandBuffer,
                      ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void ChangeLayout(ImageLayout newLayout, u32 baseMipLevel,
                      u32 mipLevels) override;
    void CopyTo(const std::shared_ptr<CommandBuffer> &commandBuffer,
                Image *dstImage) override;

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
    inline VkExtent2D GetExtent() const { return mExtent; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageAspectFlags aspectFlags, bool separateViews);

    std::shared_ptr<VkCore> mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    VkDeviceMemory mImageMemory{VK_NULL_HANDLE};
    VkImageView mGlobalImageView{VK_NULL_HANDLE};
    std::vector<VkImageView> mLayerImageViews;
    std::vector<VkImageView> mMipImageViews;
    std::vector<VkImageLayout> mImageLayouts;
    u32 mMipLevels{1};
    u32 mArrayLayers{1};
};
} // namespace SnowEngine::Vulkan