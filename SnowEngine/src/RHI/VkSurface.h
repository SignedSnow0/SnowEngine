#pragma once

#include "Core/IEvent.hpp"
#include "VkBuffers.h"
#include "VkCore.h"
#include "VkRenderPass.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
class VkCommandBuffer;
class VkSurface;

class VkFramebuffer {
public:
    VkFramebuffer(std::shared_ptr<VkCore> core,
                  std::shared_ptr<VkRenderPass> renderPass,
                  std::unique_ptr<VkImage> image,
                  std::unique_ptr<VkImage> depthImage = nullptr);
    ~VkFramebuffer();

    ::VkFramebuffer Framebuffer() const { return mFramebuffer; }
    VkExtent2D Extent() const { return mExtent; }
    const std::unique_ptr<VkImage> &Image() const { return mImage; }
    const std::unique_ptr<VkImage> &DepthImage() const { return mDepthImage; }

private:
    void CreateFramebuffer();

    void Resize(std::unique_ptr<VkImage> image,
                std::unique_ptr<VkImage> depthImage);

    std::shared_ptr<VkCore> mCore;

    std::unique_ptr<VkImage> mImage;
    std::unique_ptr<VkImage> mDepthImage;
    std::shared_ptr<VkRenderPass> mRenderPass;

    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;

    friend class VkSurface;
};

class FramebufferResizedEvent
    : public IAnonymousEvent<std::vector<std::shared_ptr<VkFramebuffer>>> {};

class VkSurface {
public:
    ~VkSurface();

    static std::pair<std::shared_ptr<VkSurface>, std::shared_ptr<VkRenderPass>>
    CreateSurface(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
                  bool useDepth = false,
                  VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB);

    VkExtent2D Extent() const { return mExtent; }
    uint32_t ImageCount() const { return mImageCount; }
    std::vector<std::shared_ptr<VkFramebuffer>> Framebuffers() const {
        return mFramebuffers;
    }
    std::shared_ptr<VkFramebuffer> Framebuffer(uint32_t index) const {
        return mFramebuffers[index];
    }
    VkFormat Format() const { return mColorFormat; }
    FramebufferResizedEvent &FramebufferResized() {
        return mFramebufferResizedEvent;
    }

    uint32_t AcquireNextImage();
    void SubmitCommandBuffer(VkCommandBuffer *commandBuffer);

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

    std::vector<std::shared_ptr<VkFramebuffer>> mFramebuffers;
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
} // namespace SnowEngine