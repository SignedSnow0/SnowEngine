#include "VkSurface.h"

#include "VkCommandBuffer.h"

#include <algorithm>
#include <limits>

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

namespace SnowEngine {
VkSurface::~VkSurface() {
    for (const auto &fence : mInFlightFences) {
        vkDestroyFence(mCore->Device(), fence, nullptr);
    }

    for (const auto &semaphore : mRenderFinishedSemaphores) {
        vkDestroySemaphore(mCore->Device(), semaphore, nullptr);
    }

    for (const auto &semaphore : mImageAvailableSemaphores) {
        vkDestroySemaphore(mCore->Device(), semaphore, nullptr);
    }

    for (const auto &framebuffer : mSwapchainFramebuffers) {
        vkDestroyFramebuffer(mCore->Device(), framebuffer, nullptr);
    }

    for (const auto &imageView : mSwapchainImageViews) {
        vkDestroyImageView(mCore->Device(), imageView, nullptr);
    }

    vkDestroySwapchainKHR(mCore->Device(), mSwapchain, nullptr);

    vkDestroySurfaceKHR(mCore->Instance(), mSurface, nullptr);
}

std::pair<VkSurface *, VkRenderPass *>
VkSurface::CreateSurface(VkCore *core, Window *window) {
    VkSurface *surface = new VkSurface();
    surface->mWindow = window;
    surface->mCore = core;

    surface->CreateSurface();
    surface->CreateSwapchain();
    surface->CreateImageViews();

    VkRenderPass *renderPass = new VkRenderPass(core, surface);
    surface->mRenderPass = renderPass;

    surface->CreateFramebuffers();
    surface->CreateSyncObjects();

    return {surface, renderPass};
}

uint32_t VkSurface::AcquireNextImage() {
    VK_CHECK(vkWaitForFences(mCore->Device(), 1,
                             &mInFlightFences[mCurrentFrame], VK_TRUE,
                             std::numeric_limits<uint64_t>::max()));

    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        mCore->Device(), mSwapchain, std::numeric_limits<uint64_t>::max(),
        mImageAvailableSemaphores[mCurrentFrame], VK_NULL_HANDLE, &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        RecreateSwapchain();

        VK_CHECK(vkAcquireNextImageKHR(mCore->Device(), mSwapchain,
                                       std::numeric_limits<uint64_t>::max(),
                                       mImageAvailableSemaphores[mCurrentFrame],
                                       VK_NULL_HANDLE, &imageIndex));
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        VK_CHECK(result);
    }

    VK_CHECK(
        vkResetFences(mCore->Device(), 1, &mInFlightFences[mCurrentFrame]));

    return imageIndex;
}

void VkSurface::SubmitCommandBuffer(VkCommandBuffer *commandBuffer) {
    ::VkCommandBuffer commandBuffers[] = {commandBuffer->CommandBuffer()};
    VkSemaphore waitSemaphores[] = {mImageAvailableSemaphores[mCurrentFrame]};
    uint32_t imageIndex = commandBuffer->CurrentCommandBufferIndex();
    VkSemaphore signalSemaphores[] = {mRenderFinishedSemaphores[imageIndex]};
    VkPipelineStageFlags waitStages[] = {
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = commandBuffers;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    VK_CHECK(vkQueueSubmit(mCore->GraphicsQueue().Queue, 1, &submitInfo,
                           mInFlightFences[mCurrentFrame]));

    VkSwapchainKHR swapchains[] = {mSwapchain};

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    VkResult result =
        vkQueuePresentKHR(mCore->PresentQueue().Queue, &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        RecreateSwapchain();
    } else if (result != VK_SUCCESS) {
        VK_CHECK(result);
    }

    mCurrentFrame = (mCurrentFrame + 1) % mMaxFramesInFlight;
}

void VkSurface::CreateSurface() {
    VK_CHECK(glfwCreateWindowSurface(mCore->Instance(), mWindow->NativeWindow(),
                                     nullptr, &mSurface));
}

void VkSurface::CreateSwapchain() {
    VkSurfaceCapabilitiesKHR capabilities;
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        mCore->PhysicalDevice(), mSurface, &capabilities));

    std::vector<VkSurfaceFormatKHR> formats;
    uint32_t formatCount;
    VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(
        mCore->PhysicalDevice(), mSurface, &formatCount, nullptr));
    if (formatCount != 0) {
        formats.resize(formatCount);
        VK_CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(
            mCore->PhysicalDevice(), mSurface, &formatCount, formats.data()));
    }

    std::vector<VkPresentModeKHR> presentModes;
    uint32_t presentModeCount;
    VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
        mCore->PhysicalDevice(), mSurface, &presentModeCount, nullptr));
    if (presentModeCount != 0) {
        presentModes.resize(presentModeCount);
        VK_CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
            mCore->PhysicalDevice(), mSurface, &presentModeCount,
            presentModes.data()));
    }

    VkSurfaceFormatKHR format = formats[0];
    for (const auto &availableFormat : formats) {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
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
        std::clamp(mWindow->Width(), capabilities.minImageExtent.width,
                   capabilities.maxImageExtent.width);
    extent.height =
        std::clamp(mWindow->Height(), capabilities.minImageExtent.height,
                   capabilities.maxImageExtent.height);

    mImageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 &&
        mImageCount > capabilities.maxImageCount) {
        mImageCount = capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = mSurface;
    createInfo.minImageCount = mImageCount;
    createInfo.imageFormat = format.format;
    createInfo.imageColorSpace = format.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    createInfo.preTransform = capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;

    if (mCore->GraphicsQueue().Index != mCore->PresentQueue().Index) {
        uint32_t queueFamilyIndices[] = {mCore->GraphicsQueue().Index,
                                         mCore->PresentQueue().Index};
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    VK_CHECK(vkCreateSwapchainKHR(mCore->Device(), &createInfo, nullptr,
                                  &mSwapchain));

    mSwapchainImageFormat = format.format;
    mSwapchainExtent = extent;
    mMaxFramesInFlight = std::max(1u, mImageCount - 1);
}

void VkSurface::CreateImageViews() {
    uint32_t swapchainImageCount;
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->Device(), mSwapchain,
                                     &swapchainImageCount, nullptr));
    mSwapchainImages.resize(swapchainImageCount);
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->Device(), mSwapchain,
                                     &swapchainImageCount,
                                     mSwapchainImages.data()));

    mSwapchainImageViews.resize(mSwapchainImages.size());

    for (size_t i = 0; i < mSwapchainImages.size(); i++) {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = mSwapchainImages[i];
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = mSwapchainImageFormat;
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        VK_CHECK(vkCreateImageView(mCore->Device(), &createInfo, nullptr,
                                   &mSwapchainImageViews[i]));
    }
}

void VkSurface::CreateFramebuffers() {
    mSwapchainFramebuffers.resize(mSwapchainImageViews.size());

    for (size_t i = 0; i < mSwapchainImageViews.size(); i++) {
        VkImageView attachments[] = {mSwapchainImageViews[i]};
        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = mRenderPass->RenderPass();
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = mSwapchainExtent.width;
        framebufferInfo.height = mSwapchainExtent.height;
        framebufferInfo.layers = 1;

        VK_CHECK(vkCreateFramebuffer(mCore->Device(), &framebufferInfo, nullptr,
                                     &mSwapchainFramebuffers[i]));
    }
}

void VkSurface::CreateSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for (size_t i = 0; i < mSwapchainImages.size(); i++) {
        VkSemaphore imageAvailableSemaphore;
        VkSemaphore renderFinishedSemaphore;
        VkFence inFlightFence;

        VK_CHECK(vkCreateSemaphore(mCore->Device(), &semaphoreInfo, nullptr,
                                   &imageAvailableSemaphore));
        VK_CHECK(vkCreateSemaphore(mCore->Device(), &semaphoreInfo, nullptr,
                                   &renderFinishedSemaphore));

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        VK_CHECK(vkCreateFence(mCore->Device(), &fenceInfo, nullptr,
                               &inFlightFence));

        mImageAvailableSemaphores.push_back(imageAvailableSemaphore);
        mRenderFinishedSemaphores.push_back(renderFinishedSemaphore);
        mInFlightFences.push_back(inFlightFence);
    }
}

void VkSurface::RecreateSwapchain() {
    mCore->WaitIdle();

    for (const auto &framebuffer : mSwapchainFramebuffers) {
        vkDestroyFramebuffer(mCore->Device(), framebuffer, nullptr);
    }

    for (const auto &imageView : mSwapchainImageViews) {
        vkDestroyImageView(mCore->Device(), imageView, nullptr);
    }

    vkDestroySwapchainKHR(mCore->Device(), mSwapchain, nullptr);

    CreateSwapchain();
    CreateImageViews();
    CreateFramebuffers();
}
} // namespace SnowEngine