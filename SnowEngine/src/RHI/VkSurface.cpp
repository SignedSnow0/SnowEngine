#include "VkSurface.h"

#include "VkCommandBuffer.h"

#include <algorithm>
#include <limits>

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

namespace SnowEngine {
VkFramebuffer::VkFramebuffer(std::shared_ptr<VkCore> core,
                             std::shared_ptr<VkRenderPass> renderPass,
                             std::unique_ptr<VkImage> image,
                             std::unique_ptr<VkImage> depthImage)
    : mCore(core), mImage(std::move(image)), mRenderPass(renderPass),
      mExtent(mImage->Extent()), mDepthImage(std::move(depthImage)) {
    CreateFramebuffer();
}

VkFramebuffer::~VkFramebuffer() {
    vkDestroyFramebuffer(mCore->Device(), mFramebuffer, nullptr);
}

void VkFramebuffer::CreateFramebuffer() {
    std::vector<::VkImageView> attachments = {mImage->ImageView()};
    if (mDepthImage) {
        attachments.push_back(mDepthImage->ImageView());
    }

    VkFramebufferCreateInfo framebufferInfo{};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = mRenderPass->RenderPass();
    framebufferInfo.attachmentCount = attachments.size();
    framebufferInfo.pAttachments = attachments.data();
    framebufferInfo.width = mExtent.width;
    framebufferInfo.height = mExtent.height;
    framebufferInfo.layers = 1;

    VK_CHECK(vkCreateFramebuffer(mCore->Device(), &framebufferInfo, nullptr,
                                 &mFramebuffer));
}

void VkFramebuffer::Resize(std::unique_ptr<VkImage> image,
                           std::unique_ptr<VkImage> depthImage) {
    mImage = std::move(image);
    mDepthImage = std::move(depthImage);
    mExtent = mImage->Extent();

    vkDestroyFramebuffer(mCore->Device(), mFramebuffer, nullptr);
    CreateFramebuffer();
}

VkSurface::~VkSurface() {
    for (uint32_t i = 0; i < mImageCount; i++) {
        vkDestroyFence(mCore->Device(), mInFlightFences[i], nullptr);
        vkDestroySemaphore(mCore->Device(), mImageAvailableSemaphores[i],
                           nullptr);
        vkDestroySemaphore(mCore->Device(), mRenderFinishedSemaphores[i],
                           nullptr);
    }

    vkDestroySwapchainKHR(mCore->Device(), mSwapchain, nullptr);
    vkDestroySurfaceKHR(mCore->Instance(), mSurface, nullptr);
}

std::pair<std::shared_ptr<VkSurface>, std::shared_ptr<VkRenderPass>>
VkSurface::CreateSurface(std::shared_ptr<VkCore> core,
                         std::shared_ptr<Window> window, bool useDepth,
                         VkFormat colorFormat) {
    auto surface = std::make_shared<VkSurface>();
    surface->mWindow = window;
    surface->mCore = core;
    surface->mUseDepth = useDepth;

    surface->CreateSurface();
    surface->CreateSwapchain(colorFormat);

    std::shared_ptr<VkRenderPass> renderPass = std::make_shared<VkRenderPass>(
        core, surface->mColorFormat,
        useDepth ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_UNDEFINED);
    surface->CreateFramebuffers(renderPass);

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

void VkSurface::CreateSwapchain(VkFormat preferredFormat) {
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

    mColorFormat = format.format;
    mExtent = extent;
    mMaxFramesInFlight = std::max(1u, mImageCount - 1);
}

void VkSurface::CreateImages(
    std::vector<std::unique_ptr<VkImage>> &colorImages,
    std::vector<std::unique_ptr<VkImage>> &depthImages) {
    uint32_t swapchainImageCount;
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->Device(), mSwapchain,
                                     &swapchainImageCount, nullptr));
    std::vector<::VkImage> swapchainImages(swapchainImageCount);
    VK_CHECK(vkGetSwapchainImagesKHR(mCore->Device(), mSwapchain,
                                     &swapchainImageCount,
                                     swapchainImages.data()));

    colorImages.reserve(swapchainImageCount);
    depthImages.reserve(swapchainImageCount);

    for (uint32_t i = 0; i < swapchainImageCount; i++) {
        colorImages.push_back(
            std::make_unique<VkImage>(mCore, swapchainImages[i], mExtent.width,
                                      mExtent.height, mColorFormat));

        if (mUseDepth) {
            depthImages.push_back(std::make_unique<VkImage>(
                mCore, mExtent.width, mExtent.height, VK_FORMAT_D32_SFLOAT,
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL));

        } else {
            depthImages.push_back(nullptr);
        }
    }
}

void VkSurface::CreateFramebuffers(std::shared_ptr<VkRenderPass> renderPass) {
    std::vector<std::unique_ptr<VkImage>> colorImages;
    std::vector<std::unique_ptr<VkImage>> depthImages;
    CreateImages(colorImages, depthImages);

    for (size_t i = 0; i < colorImages.size(); i++) {
        mFramebuffers.push_back(std::make_shared<VkFramebuffer>(
            mCore, renderPass, std::move(colorImages[i]),
            std::move(depthImages[i])));
    }
}

void VkSurface::CreateSyncObjects() {
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for (size_t i = 0; i < mImageCount; i++) {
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

    vkDestroySwapchainKHR(mCore->Device(), mSwapchain, nullptr);

    CreateSwapchain(mColorFormat);

    std::vector<std::unique_ptr<VkImage>> colorImages;
    std::vector<std::unique_ptr<VkImage>> depthImages;
    CreateImages(colorImages, depthImages);

    for (size_t i = 0; i < mFramebuffers.size(); i++) {
        mFramebuffers[i]->Resize(std::move(colorImages[i]),
                                 std::move(depthImages[i]));
    }

    mFramebufferResizedEvent(mFramebuffers);
}
} // namespace SnowEngine