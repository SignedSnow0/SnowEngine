#pragma once

#include <cstdint>
#include <memory>

#include <vulkan/vulkan.h>

#include "Core/IEvent.hpp"
#include "Graphics/Framebuffer.h"
#include "Graphics/Surface.h"
#include "RHI/VkBuffers.hpp"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkFramebuffer.h"
#include "RHI/VkRenderPass.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine::Vulkan {
class VkSurface : public Surface {
public:
    static std::pair<VkSurface *, std::shared_ptr<VkRenderPass>>
    CreateSurface(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
                  bool useDepth = false,
                  VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB);
    ~VkSurface();

    uint32_t GetImageCount() const override { return mImageCount; }
    uvec2 GetExtent() const override {
        return uvec2(mExtent.width, mExtent.height);
    }
    uint32_t AcquireNextImage() override;
    void SubmitCommandBuffer(
        const std::shared_ptr<CommandBuffer> &commandBuffer) override;
    const std::vector<std::shared_ptr<Framebuffer>> &
    GetFramebuffers() const override {
        return mFramebuffers;
    }
    FramebufferResizedEvent &GetFramebufferResizedEvent() override {
        return mFramebufferResizedEvent;
    }

    inline const std::shared_ptr<VkFramebuffer> &
    GetFramebuffer(uint32_t index) const {
        return std::dynamic_pointer_cast<VkFramebuffer>(mFramebuffers[index]);
    }
    inline VkFormat GetColorFormat() const { return mColorFormat; }

private:
    void CreateSurface();
    void CreateSwapchain(VkFormat preferredFormat);
    void CreateImages(std::vector<std::unique_ptr<VkImage>> &colorImages,
                      std::vector<std::unique_ptr<VkImage>> &depthImages);
    void CreateFramebuffers(std::shared_ptr<VkRenderPass> renderPass);
    void CreateSyncObjects();

    void RecreateSwapchain();

    std::shared_ptr<Window> mWindow;
    std::shared_ptr<VkCore> mCore;

    VkSurfaceKHR mSurface;
    VkSwapchainKHR mSwapchain;

    std::vector<std::shared_ptr<Framebuffer>> mFramebuffers;
    std::vector<VkSemaphore> mImageAvailableSemaphores;
    std::vector<VkSemaphore> mRenderFinishedSemaphores;
    std::vector<VkFence> mInFlightFences;

    VkFormat mColorFormat;
    VkImageLayout mColorLayout;

    VkExtent2D mExtent;
    uint32_t mMaxFramesInFlight;
    uint32_t mImageCount;
    uint32_t mCurrentFrame{0};
    bool mUseDepth{false};

    FramebufferResizedEvent mFramebufferResizedEvent;
};
} // namespace SnowEngine::Vulkan