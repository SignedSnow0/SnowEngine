#pragma once

#include "VkCore.h"

namespace SnowEngine {
class VkSurface;
class VkImage;

class VkRenderPass {
public:
    VkRenderPass(std::shared_ptr<VkCore> vkCore, VkFormat colorFormat,
                 VkFormat depthFormat = VK_FORMAT_UNDEFINED);
    VkRenderPass(std::shared_ptr<VkCore> vkCore, VkImage *image,
                 VkImage *depthImage = nullptr);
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
                          VkFormat depthFormat);

    std::shared_ptr<VkCore> mVkCore;
    ::VkRenderPass mRenderPass;
    bool mHasDepthAttachment;
};
} // namespace SnowEngine