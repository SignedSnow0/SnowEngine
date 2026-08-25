#pragma once

#include "Graphics/Renderer/RenderPass.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkFramebuffer.h"

namespace SnowEngine::Vulkan {
class VkSurface;
class VkImage;

class VkRenderPass : public RenderPass {
public:
    VkRenderPass(std::shared_ptr<VkCore> vkCore, VkFormat colorFormat,
                 VkFormat depthFormat = VK_FORMAT_UNDEFINED);
    VkRenderPass(std::shared_ptr<VkCore> vkCore, VkImage *image,
                 VkImage *depthImage = nullptr);
    ~VkRenderPass();

    inline ::VkRenderPass GetRenderPass() const { return mRenderPass; }
    inline bool HasDepthAttachment() const { return mHasDepthAttachment; }

    void Begin(const std::shared_ptr<CommandBuffer> &commandBuffer,
               const std::shared_ptr<Framebuffer> &framebuffer,
               const std::vector<ClearValue> &clearValues) const override;
    void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;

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
} // namespace SnowEngine::Vulkan