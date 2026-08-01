#pragma once

#include "VkCore.h"

namespace SnowEngine {
class VkSurface;
class VkImage;

class VkRenderPass {
public:
    VkRenderPass(VkCore *vkCore, VkSurface *surface);
    VkRenderPass(VkCore *vkCore, VkImage *image);
    ~VkRenderPass();

    ::VkRenderPass RenderPass() const { return mRenderPass; }

private:
    void CreateRenderPass(VkFormat format, VkImageLayout initialLayout,
                          VkImageLayout finalLayout,
                          VkAccessFlags srcAccessMask,
                          VkAccessFlags dstAccessMask,
                          VkPipelineStageFlags srcStageMask,
                          VkPipelineStageFlags dstStageMask);

    VkCore *mVkCore;
    ::VkRenderPass mRenderPass;
};
} // namespace SnowEngine