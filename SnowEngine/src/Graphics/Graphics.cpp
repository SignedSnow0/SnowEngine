#include "Graphics.h"

namespace SnowEngine {
Graphics *Graphics::sInstance{nullptr};

Graphics::~Graphics() {
    delete mCommandBuffer;

    if (mGui) {
        for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
            delete mSceneFramebuffers[i];
            delete mSceneImages[i];
            delete mDepthImages[i];
        }

        delete mGuiRenderPass;
        delete mGui;
    }

    delete mSceneRenderPass;
    delete mSurface;

    delete mVulkan;
}

void Graphics::Init(Window *window, bool enableGui) {
    if (sInstance) {
        return;
    }

    sInstance = new Graphics(window, enableGui);
}

void Graphics::Shutdown() {
    sInstance->mVulkan->WaitIdle();

    delete sInstance;
    sInstance = nullptr;
}

Graphics::Graphics(Window *window, bool enableGui) : mWindow(window) {
    mVulkan = new VkCore(*mWindow);

    auto [surface, mainRenderPass] =
        VkSurface::CreateSurface(mVulkan, window, !enableGui);
    mSurface = surface;
    mGuiRenderPass = mainRenderPass;

    mCommandBuffer = new VkCommandBuffer(
        mVulkan, mVulkan->GraphicsQueue().Index, mSurface->ImageCount());

    if (enableGui) {
        mSceneImages.reserve(mSurface->ImageCount());
        mDepthImages.reserve(mSurface->ImageCount());
        mSceneFramebuffers.reserve(mSurface->ImageCount());

        for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
            mSceneImages.push_back(
                new VkImage(mVulkan, window->Width(), window->Height(),
                            VK_FORMAT_R8G8B8A8_SRGB,
                            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                VK_IMAGE_USAGE_SAMPLED_BIT |
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));

            mDepthImages.push_back(
                new VkImage(mVulkan, window->Width(), window->Height(),
                            VK_FORMAT_D32_SFLOAT,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL));
        }

        mSceneRenderPass = new VkRenderPass(mVulkan, mSceneImages.front(),
                                            mDepthImages.front());

        for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
            mSceneFramebuffers.push_back(new VkFramebuffer(
                mVulkan, mSceneRenderPass, mSceneImages[i], mDepthImages[i]));
        }

        mGui = new VkGui(mVulkan, mGuiRenderPass, window, mSceneFramebuffers);
    } else {
        mSceneRenderPass = mainRenderPass;
    }
}

void Graphics::Begin() {
    uint32_t imageIndex = mSurface->AcquireNextImage();
    mCommandBuffer->BeginCommandBuffer(imageIndex);
}

void Graphics::End() {
    mCommandBuffer->EndCommandBuffer();
    mSurface->SubmitCommandBuffer(mCommandBuffer);
}

void Graphics::BeginScene() {
    if (mGui) {
        VkExtent2D viewportExtent = mGui->ViewportExtent();
        VkExtent2D sceneExtent = mSceneFramebuffers.front()->Extent();
        if (viewportExtent.width != sceneExtent.width ||
            viewportExtent.height != sceneExtent.height) {
            ResizeSceneTargets(viewportExtent);
        }

        mCommandBuffer->BeginRenderPass(
            mSceneRenderPass,
            mSceneFramebuffers[mCommandBuffer->CurrentCommandBufferIndex()],
            {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}});

        return;
    }

    mCommandBuffer->BeginRenderPass(mSceneRenderPass, mSurface,
                                    {{0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}});
}

void Graphics::EndScene() { mCommandBuffer->EndRenderPass(); }

void Graphics::BeginGui() {
    mCommandBuffer->BeginRenderPass(mGuiRenderPass, mSurface,
                                    {{0.0f, 0.0f, 0.0f, 1.0f}});
    mGui->Begin(mCommandBuffer);
}

void Graphics::EndGui() {
    mGui->End(mCommandBuffer);
    mCommandBuffer->EndRenderPass();
}

void Graphics::ResizeSceneTargets(VkExtent2D extent) {
    mVulkan->WaitIdle();

    delete mSceneRenderPass;

    for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
        delete mSceneFramebuffers[i];
        delete mSceneImages[i];
        delete mDepthImages[i];
    }

    for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
        mSceneImages[i] = new VkImage(
            mVulkan, extent.width, extent.height, VK_FORMAT_R8G8B8A8_SRGB,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        mDepthImages[i] = new VkImage(
            mVulkan, extent.width, extent.height, VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    mSceneRenderPass =
        new VkRenderPass(mVulkan, mSceneImages.front(), mDepthImages.front());

    for (uint32_t i = 0; i < mSurface->ImageCount(); i++) {
        mSceneFramebuffers[i] = new VkFramebuffer(
            mVulkan, mSceneRenderPass, mSceneImages[i], mDepthImages[i]);
    }

    mGui->SetSceneFramebuffers(mSceneFramebuffers);
}
} // namespace SnowEngine