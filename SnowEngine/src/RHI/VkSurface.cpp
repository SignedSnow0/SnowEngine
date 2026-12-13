#include "VkSurface.h"

#include <algorithm>
#include <limits>

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "Core/Window.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
std::pair<VkSurface *, std::shared_ptr<VkRenderPass>>
VkSurface::CreateSurface(std::shared_ptr<VkCore> core,
                         std::shared_ptr<Window> window, b8 useDepth,
                         VkFormat colorFormat) {
    auto surface = new VkSurface(core, window, useDepth, colorFormat);
    surface->mIsDynamic = false;

    std::shared_ptr<VkRenderPass> renderPass = std::make_shared<VkRenderPass>(
        core, surface->mColorFormat,
        useDepth ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_UNDEFINED);
    surface->CreateFramebuffers(renderPass);

    return {surface, renderPass};
}

VkSurface::VkSurface(std::shared_ptr<VkCore> core,
                     std::shared_ptr<Window> window, b8 useDepth,
                     VkFormat colorFormat)
    : mCore(core), mWindow(window), mUseDepth(useDepth) {
    CreateSurface();
    CreateSwapchain(colorFormat);

    std::vector<VkImage *> colorImages{};
    std::vector<VkImage *> depthImages{};
    CreateImages(colorImages, depthImages);
    mColorImages.reserve(colorImages.size());
    for (auto image : colorImages) {
        mColorImages.push_back(std::shared_ptr<VkImage>(image));
    }
    mDepthImages.reserve(depthImages.size());
    for (auto image : depthImages) {
        mDepthImages.push_back(std::shared_ptr<VkImage>(image));
    }

    CreateSyncObjects();
}

VkSurface::~VkSurface() {
    DestroySyncObjects();

    vkDestroySwapchainKHR(mCore->GetDevice(), mSwapchain, nullptr);
    vkDestroySurfaceKHR(mCore->GetInstance(), mSurface, nullptr);
}

u32 VkSurface::AcquireNextImage() {
    VK_CHECK(vkWaitForFences(mCore->GetDevice(), 1,
                             &mInFlightFences[mCurrentFrame], VK_TRUE,
                             std::numeric_limits<u64>::max()));

    u32 imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        mCore->GetDevice(), mSwapchain, std::numeric_limits<u64>::max(),
        mImageAvailableSemaphores[mCurrentFrame], VK_NULL_HANDLE, &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        RecreateSwapchain();

        VK_CHECK(vkAcquireNextImageKHR(mCore->GetDevice(), mSwapchain,
                                       std::numeric_limits<u64>::max(),
                                       mImageAvailableSemaphores[mCurrentFrame],
                                       VK_NULL_HANDLE, &imageIndex));
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        VK_CHECK(result);
    }

    VK_CHECK(
        vkResetFences(mCore->GetDevice(), 1, &mInFlightFences[mCurrentFrame]));

    return imageIndex;
}

void VkSurface::WaitForFrame(u32 frameIndex) {
    if (frameIndex >= mInFlightFences.size()) {
        return;
    }
    vkWaitForFences(mCore->GetDevice(), 1, &mInFlightFences[frameIndex],
                    VK_TRUE, UINT64_MAX);
    vkResetFences(mCore->GetDevice(), 1, &mInFlightFences[frameIndex]);
}

void VkSurface::SubmitCommandBuffer(
    const std::shared_ptr<CommandBuffer> &commandBuffer) {
    ::VkCommandBuffer commandBuffers[] = {
        std::dynamic_pointer_cast<VkCommandBuffer>(commandBuffer)
            ->GetCommandBuffer()};
    u32 imageIndex = commandBuffer->GetCurrentFrameIndex();
    VkSemaphore waitSemaphores[] = {mImageAvailableSemaphores[mCurrentFrame]};
    VkSemaphore signalSemaphores[] = {mRenderFinishedSemaphores[imageIndex]};
    VkPipelineStageFlags waitStages[] = {
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};

    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = waitSemaphores,
        .pWaitDstStageMask = waitStages,
        .commandBufferCount = 1,
        .pCommandBuffers = commandBuffers,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = signalSemaphores,
    };

    VK_CHECK(vkQueueSubmit(mCore->GetGraphicsQueue().Handle, 1, &submitInfo,
                           mInFlightFences[mCurrentFrame]));

    VkSwapchainKHR swapchains[] = {mSwapchain};

    VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = signalSemaphores,
        .swapchainCount = 1,
        .pSwapchains = swapchains,
        .pImageIndices = &imageIndex,
    };

    VkResult result =
        vkQueuePresentKHR(mCore->GetPresentQueue().Handle, &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        RecreateSwapchain();
    } else if (result != VK_SUCCESS) {
        VK_CHECK(result);
    }

    mCurrentFrame = (mCurrentFrame + 1) % mMaxFramesInFlight;
}

void VkSurface::CreateSurface() {
    VK_CHECK(glfwCreateWindowSurface(
        mCore->GetInstance(), mWindow->NativeWindow(), nullptr, &mSurface));
}

void VkSurface::CreateSwapchain(VkFormat preferredFormat) {
    VkSurfaceCapabilitiesKHR capabilities;
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        mCore->GetPhysicalDevice(), mSurface, &capabilities));

    std::vector<VkSurfaceFormatKHR> formats;
    u32 formatCount;
    VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(
        mCore->GetPhysicalDevice(), mSurface, &formatCount, nullptr));
    if (formatCount != 0) {
        formats.resize(formatCount);
        VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(
            mCore->GetPhysicalDevice(), mSurface, &formatCount,
            formats.data()));
    }

    std::vector<VkPresentModeKHR> presentModes;
    u32 presentModeCount;
    VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
        mCore->GetPhysicalDevice(), mSurface, &presentModeCount, nullptr));
    if (presentModeCount != 0) {
        presentModes.resize(presentModeCount);
        VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
            mCore->GetPhysicalDevice(), mSurface, &presentModeCount,
            presentModes.data()));
    }

    VkSurfaceFormatKHR format = formats[0];
    for (const auto &availableFormat : formats) {
        if (availableFormat.format == preferredFormat) {
            format = availableFormat;
        }
    }

    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    for (const auto &availablePresentMode : presentModes) {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
            presentMode = availablePresentMode;
            break;
        }
    }

    VkExtent2D extent = capabilities.currentExtent;
    extent.width =
        std::clamp(mWindow->GetSize().x, capabilities.minImageExtent.width,
                   capabilities.maxImageExtent.width);
    extent.height =
        std::clamp(mWindow->GetSize().y, capabilities.minImageExtent.height,
                   capabilities.maxImageExtent.height);

    mImageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 &&
        mImageCount > capabilities.maxImageCount) {
        mImageCount = capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = mSurface,
        .minImageCount = mImageCount,
        .imageFormat = format.format,
        .imageColorSpace = format.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .preTransform = capabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = presentMode,
        .clipped = VK_TRUE,
    };

    if (mCore->GetGraphicsQueue().Index != mCore->GetPresentQueue().Index) {
        u32 queueFamilyIndices[] = {mCore->GetGraphicsQueue().Index,
                                    mCore->GetPresentQueue().Index};
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    VK_CHECK(vkCreateSwapchainKHR(mCore->GetDevice(), &createInfo, nullptr,
                                  &mSwapchain));

    mColorFormat = format.format;
    mExtent = extent;
    mMaxFramesInFlight = std::max(1u, mImageCount - 1);
}

void VkSurface::CreateImages(std::vector<VkImage *> &colorImages,
                             std::vector<VkImage *> &depthImages) {
    u32 swapchainImageCount;
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->GetDevice(), mSwapchain,
                                     &swapchainImageCount, nullptr));
    std::vector<::VkImage> swapchainImages(swapchainImageCount);
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->GetDevice(), mSwapchain,
                                     &swapchainImageCount,
                                     swapchainImages.data()));

    colorImages.reserve(swapchainImageCount);
    if (mUseDepth) {
        depthImages.reserve(swapchainImageCount);
    }

    for (u32 i = 0; i < swapchainImageCount; i++) {
        colorImages.push_back(new VkImage(mCore, swapchainImages[i],
                                          mExtent.width, mExtent.height,
                                          mColorFormat));

        if (mUseDepth) {
            depthImages.push_back(new VkImage(
                mCore, mExtent.width, mExtent.height, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, 1, 1, false));
        }
    }
}

void VkSurface::CreateFramebuffers(std::shared_ptr<VkRenderPass> renderPass) {
    std::vector<VkImage *> colorImages;
    std::vector<VkImage *> depthImages;
    CreateImages(colorImages, depthImages);

    if (mIsDynamic) {
        mColorImages.reserve(colorImages.size());
        mDepthImages.reserve(depthImages.size());

        for (u32 i = 0; i < colorImages.size(); i++) {
            mColorImages.push_back(std::shared_ptr<VkImage>(colorImages[i]));
        }
        for (u32 i = 0; i < depthImages.size(); i++) {
            depthImages[i]->ChangeLayout(ImageLayout::DepthStencilAttachment, 0,
                                         1);
            mDepthImages.push_back(std::shared_ptr<VkImage>(depthImages[i]));
        }
    } else {
        for (u32 i = 0; i < colorImages.size(); i++) {
            mFramebuffers.push_back(std::make_shared<VkFramebuffer>(
                mCore, renderPass, std::unique_ptr<VkImage>(colorImages[i]),
                std::unique_ptr<VkImage>(depthImages[i]), std::nullopt));
        }
    }
}

void VkSurface::DestroySyncObjects() {
    for (VkFence fence : mInFlightFences) {
        vkDestroyFence(mCore->GetDevice(), fence, nullptr);
    }
    for (VkSemaphore semaphore : mImageAvailableSemaphores) {
        vkDestroySemaphore(mCore->GetDevice(), semaphore, nullptr);
    }
    for (VkSemaphore semaphore : mRenderFinishedSemaphores) {
        vkDestroySemaphore(mCore->GetDevice(), semaphore, nullptr);
    }

    mInFlightFences.clear();
    mImageAvailableSemaphores.clear();
    mRenderFinishedSemaphores.clear();
}

void VkSurface::CreateSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for (u32 i = 0; i < mImageCount; i++) {
        VkSemaphore imageAvailableSemaphore;
        VkSemaphore renderFinishedSemaphore;
        VkFence inFlightFence;

        VK_CHECK(vkCreateSemaphore(mCore->GetDevice(), &semaphoreInfo, nullptr,
                                   &imageAvailableSemaphore));
        VK_CHECK(vkCreateSemaphore(mCore->GetDevice(), &semaphoreInfo, nullptr,
                                   &renderFinishedSemaphore));

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        VK_CHECK(vkCreateFence(mCore->GetDevice(), &fenceInfo, nullptr,
                               &inFlightFence));

        mImageAvailableSemaphores.push_back(imageAvailableSemaphore);
        mRenderFinishedSemaphores.push_back(renderFinishedSemaphore);
        mInFlightFences.push_back(inFlightFence);
    }
}

void VkSurface::RecreateSwapchain() {
    mCore->WaitIdle();

    DestroySyncObjects();

    vkDestroySwapchainKHR(mCore->GetDevice(), mSwapchain, nullptr);

    CreateSwapchain(mColorFormat);

    std::vector<VkImage *> colorImages;
    std::vector<VkImage *> depthImages;
    CreateImages(colorImages, depthImages);

    if (mIsDynamic) {
        mColorImages.clear();
        mDepthImages.clear();

        for (u32 i = 0; i < colorImages.size(); i++) {
            mColorImages.push_back(std::shared_ptr<VkImage>(colorImages[i]));
        }
        for (u32 i = 0; i < depthImages.size(); i++) {
            depthImages[i]->ChangeLayout(ImageLayout::DepthStencilAttachment, 0,
                                         1);
            mDepthImages.push_back(std::shared_ptr<VkImage>(depthImages[i]));
        }
    } else {
        for (u32 i = 0; i < mFramebuffers.size(); i++) {
            std::dynamic_pointer_cast<VkFramebuffer>(mFramebuffers[i])
                ->Resize(std::unique_ptr<VkImage>(colorImages[i]),
                         std::unique_ptr<VkImage>(depthImages[i]));
        }
    }

    CreateSyncObjects();
    mCurrentFrame = 0;

    std::vector<std::shared_ptr<Framebuffer>> framebufferPtrs;
    for (const auto &framebuffer : mFramebuffers) {
        framebufferPtrs.push_back(framebuffer);
    }

    mFramebufferResizedEvent.Invoke(this);
}
} // namespace SnowEngine::Vulkan