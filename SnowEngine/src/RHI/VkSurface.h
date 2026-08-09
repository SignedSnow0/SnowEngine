#pragma once

#include "Core/IEvent.hpp"
#include "VkBuffers.h"
#include "VkCore.h"
#include "VkRenderPass.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
typedef class VkCommandBuffer VkCommandBuffer;

class VkFramebuffer {
public:
    VkFramebuffer(VkCore *core, VkRenderPass *renderPass, VkImage *image,
                  VkImage *depthImage = nullptr);
    ~VkFramebuffer();

    ::VkFramebuffer Framebuffer() const { return mFramebuffer; }
    VkExtent2D Extent() const { return mExtent; }
    VkImage *Image() const { return mImage; }

private:
    void CreateFramebuffer();

    VkCore *mCore;
    VkImage *mImage;
    VkImage *mDepthImage;
    VkRenderPass *mRenderPass;
    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;
};

class FramebufferResizedEvent
    : public IAnonymousEvent<std::vector<VkFramebuffer *>> {};

class VkSurface {
public:
    ~VkSurface();

    static std::pair<VkSurface *, VkRenderPass *>
    CreateSurface(VkCore *core, Window *window, bool useDepth = false,
                  VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB);

    VkExtent2D Extent() const { return mSwapchainExtent; }
    uint32_t ImageCount() const { return mImageCount; }
    std::vector<VkFramebuffer *> Framebuffers() const {
        return mSwapchainFramebuffers;
    }
    VkFramebuffer *Framebuffer(uint32_t index) const {
        return mSwapchainFramebuffers[index];
    }
    VkFormat Format() const { return mSwapchainImageFormat; }
    FramebufferResizedEvent &FramebufferResized() {
        return mFramebufferResizedEvent;
    }

    uint32_t AcquireNextImage();
    void SubmitCommandBuffer(VkCommandBuffer *commandBuffer);

private:
    void CreateSurface();
    void CreateSwapchain(VkFormat preferedFormat);
    void CreateImages();
    void CreateFramebuffers();
    void CreateSyncObjects();

    void RecreateSwapchain();

    Window *mWindow;
    VkCore *mCore;
    VkRenderPass *mRenderPass;

    VkSurfaceKHR mSurface;
    VkSwapchainKHR mSwapchain;

    std::vector<VkImage *> mSwapchainImages;
    std::vector<VkImage *> mDepthImages;
    std::vector<VkFramebuffer *> mSwapchainFramebuffers;
    std::vector<VkSemaphore> mImageAvailableSemaphores;
    std::vector<VkSemaphore> mRenderFinishedSemaphores;
    std::vector<VkFence> mInFlightFences;

    VkFormat mSwapchainImageFormat;

    VkExtent2D mSwapchainExtent;
    uint32_t mMaxFramesInFlight;
    uint32_t mImageCount;
    uint32_t mCurrentFrame{0};
    bool mUseDepth{false};

    FramebufferResizedEvent mFramebufferResizedEvent;
};
} // namespace SnowEngine