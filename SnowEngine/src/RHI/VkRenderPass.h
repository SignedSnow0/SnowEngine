#pragma once

#include "VkCore.h"

namespace SnowEngine {
class VkSurface;
class VkImage;

class VkRenderPass {
public:
    VkRenderPass(VkCore *vkCore, VkSurface *surface,
                 VkImage *depthImage = nullptr);
    VkRenderPass(VkCore *vkCore, VkImage *image, VkImage *depthImage = nullptr);
    ~VkRenderPass();

    ::VkRenderPass RenderPass() const { return mRenderPass; }

    bool HasDepthAttachment() const { return mHasDepthAttachment; }

private:
    void CreateRenderPass(VkFormat format, VkImageLayout initialLayout,
                          VkImageLayout finalLayout,
                          VkAccessFlags srcAccessMask,
                          VkAccessFlags dstAccessMask,
                          VkPipelineStageFlags srcStageMask,
                          VkPipelineStageFlags dstStageMas,
                          VkImage *depthImage);

    VkCore *mVkCore;
    ::VkRenderPass mRenderPass;
    bool mHasDepthAttachment;
};
} // namespace SnowEngine