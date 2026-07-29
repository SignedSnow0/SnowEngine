#pragma once

#include "VkCore.h"
#include "VkRenderPass.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
typedef class VkCommandBuffer VkCommandBuffer;

class VkSurface {
public:
    VkSurface(Window *window, VkCore *core, VkRenderPass *renderPass);
    ~VkSurface();

    VkExtent2D Extent() const { return mSwapchainExtent; }
    uint32_t ImageCount() const {
        return static_cast<uint32_t>(mSwapchainImages.size());
    }
    VkFramebuffer Framebuffer(uint32_t index) const {
        return mSwapchainFramebuffers[index];
    }

    uint32_t AcquireNextImage();
    void SubmitCommandBuffer(VkCommandBuffer *commandBuffer);

private:
    void CreateSurface(VkInstance instance, GLFWwindow *window);
    void CreateSwapchain(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface);
    void CreateImageViews(VkDevice device, VkFormat format);
    void CreateFramebuffers(VkDevice device);
    void CreateSyncObjects(VkDevice device);

    Window *mWindow;
    VkCore *mCore;
    VkRenderPass *mRenderPass;

    VkSurfaceKHR mSurface;
    VkSwapchainKHR mSwapchain;

    std::vector<VkImage> mSwapchainImages;
    std::vector<VkImageView> mSwapchainImageViews;
    std::vector<VkFramebuffer> mSwapchainFramebuffers;
    std::vector<VkSemaphore> mImageAvailableSemaphores;
    std::vector<VkSemaphore> mRenderFinishedSemaphores;
    std::vector<VkFence> mInFlightFences;

    VkFormat mSwapchainImageFormat;

    VkExtent2D mSwapchainExtent;
    uint32_t mMaxFramesInFlight;
    uint32_t mImageCount;
    uint32_t mCurrentFrame{0};
};
} // namespace SnowEngine