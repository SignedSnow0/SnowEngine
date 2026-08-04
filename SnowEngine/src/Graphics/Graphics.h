#pragma once

#include <vector>

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkGui.h"
#include "RHI/VkRenderPass.h"
#include "RHI/VkSurface.h"

namespace SnowEngine {
class Graphics {
public:
    ~Graphics();

    static void Init(Window *window, bool enableGui = false);
    static void Shutdown();

    static Graphics *Get() { return sInstance; }

    VkCore *Vulkan() const { return mVulkan; }
    VkSurface *Surface() const { return mSurface; }
    VkRenderPass *SceneRenderPass() const { return mSceneRenderPass; }
    VkCommandBuffer *CommandBuffer() const { return mCommandBuffer; }
    VkGui *Gui() const { return mGui; }
    VkExtent2D SceneExtent() const {
        if (mGui) {
            return mSceneFramebuffers[mCommandBuffer
                                          ->CurrentCommandBufferIndex()]
                ->Extent();
        }
        return mSurface->Extent();
    }

    void Begin();
    void End();

    void BeginScene();
    void EndScene();

    void BeginGui();
    void EndGui();

private:
    Graphics(Window *window, bool enableGui);

    void ResizeSceneTargets(VkExtent2D extent);

    Window *mWindow;
    VkCore *mVulkan;
    VkSurface *mSurface;
    VkCommandBuffer *mCommandBuffer;
    VkGui *mGui{nullptr};
    VkRenderPass *mGuiRenderPass;

    std::vector<VkImage *> mSceneImages;
    std::vector<VkImage *> mDepthImages;
    std::vector<VkFramebuffer *> mSceneFramebuffers;
    VkRenderPass *mSceneRenderPass;

    static Graphics *sInstance;
};
} // namespace SnowEngine