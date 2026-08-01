#pragma once

#include "VkCore.h"
#include "VkRenderPass.h"

namespace SnowEngine {
void CopyBuffer(VkCore *core, VkBuffer srcBuffer, VkBuffer dstBuffer,
                VkDeviceSize size, VkDeviceSize srcOffset = 0,
                VkDeviceSize dstOffset = 0);
uint32_t FindMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter,
                        VkMemoryPropertyFlags properties);
VkDeviceMemory AllocateMemory(VkPhysicalDevice physicalDevice, VkDevice device,
                              VkMemoryPropertyFlags properties,
                              VkMemoryRequirements memRequirements);
void TransitionImageLayout(VkCore *core, ::VkImage image, VkFormat format,
                           VkImageLayout oldLayout, VkImageLayout newLayout);

class VkImage {
public:
    VkImage(VkCore *core, uint32_t width, uint32_t height, VkFormat format,
            VkImageUsageFlags usage, VkImageLayout layout);
    ~VkImage();

    ::VkImage Image() const { return mImage; }
    VkImageView ImageView() const { return mImageView; }
    VkImageLayout Layout() const { return mImageLayout; }
    VkFormat Format() const { return mFormat; }
    VkExtent2D Extent() const { return mExtent; }

private:
    void CreateImage(VkImageUsageFlags usage);
    void CreateImageView(VkImageAspectFlags aspectFlags);

    VkCore *mCore;

    ::VkImage mImage;
    VkExtent2D mExtent;
    VkFormat mFormat;
    VkDeviceMemory mImageMemory;
    VkImageView mImageView;
    VkImageLayout mImageLayout;
};

class VkFramebuffer {
public:
    VkFramebuffer(VkCore *core, VkRenderPass *renderPass, VkImage *image);
    ~VkFramebuffer();

    ::VkFramebuffer Framebuffer() const { return mFramebuffer; }
    VkExtent2D Extent() const { return mExtent; }
    VkImage *Image() const { return mImage; }

private:
    void CreateFramebuffer();

    VkCore *mCore;
    VkImage *mImage;
    VkRenderPass *mRenderPass;
    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;
};
} // namespace SnowEngine