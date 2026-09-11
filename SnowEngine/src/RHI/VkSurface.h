#pragma once

#include <cstdint>
#include <memory>

#include <volk.h>

#include "Core/IEvent.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/Surface.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkFramebuffer.h"
#include "RHI/VkImage.h"
#include "RHI/VkRenderPass.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine::Vulkan {
class VkSurface : public Surface {
public:
    static std::pair<VkSurface *, std::shared_ptr<VkRenderPass>>
    CreateSurface(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
                  b8 useDepth = false,
                  VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB);
    VkSurface(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
              b8 useDepth = false,
              VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB);
    ~VkSurface();

    u32 GetImageCount() const override { return mImageCount; }
    uvec2 GetExtent() const override {
        return uvec2(mExtent.width, mExtent.height);
    }
    u32 AcquireNextImage() override;
    void SubmitCommandBuffer(
        const std::shared_ptr<CommandBuffer> &commandBuffer) override;
    const std::vector<std::shared_ptr<Framebuffer>> &
    GetFramebuffers() const override {
        return mFramebuffers;
    }
    const std::vector<std::shared_ptr<Image>> &GetColorImages() const override {
        return mColorImages;
    }
    const std::vector<std::shared_ptr<Image>> &GetDepthImages() const override {
        return mDepthImages;
    }
    FramebufferResizedEvent &GetFramebufferResizedEvent() override {
        return mFramebufferResizedEvent;
    }

    inline const std::shared_ptr<VkFramebuffer> &
    GetFramebuffer(u32 index) const {
        return std::dynamic_pointer_cast<VkFramebuffer>(mFramebuffers[index]);
    }

    inline VkFormat GetColorFormat() const { return mColorFormat; }

private:
    void CreateSurface();
    void CreateSwapchain(VkFormat preferredFormat);
    void CreateImages(std::vector<VkImage *> &colorImages,
                      std::vector<VkImage *> &depthImages);
    void CreateFramebuffers(std::shared_ptr<VkRenderPass> renderPass);
    void CreateSyncObjects();

    void RecreateSwapchain();

    std::shared_ptr<Window> mWindow;
    std::shared_ptr<VkCore> mCore;

    VkSurfaceKHR mSurface;
    VkSwapchainKHR mSwapchain;

    std::vector<std::shared_ptr<Framebuffer>> mFramebuffers;
    std::vector<std::shared_ptr<Image>> mColorImages;
    std::vector<std::shared_ptr<Image>> mDepthImages;

    std::vector<VkSemaphore> mImageAvailableSemaphores;
    std::vector<VkSemaphore> mRenderFinishedSemaphores;
    std::vector<VkFence> mInFlightFences;

    VkFormat mColorFormat;
    VkImageLayout mColorLayout;

    VkExtent2D mExtent;
    u32 mMaxFramesInFlight;
    u32 mImageCount;
    u32 mCurrentFrame{0};
    b8 mUseDepth{false};
    b8 mIsDynamic{true};

    FramebufferResizedEvent mFramebufferResizedEvent;
};
} // namespace SnowEngine::Vulkan