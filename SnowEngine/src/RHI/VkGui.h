#pragma once

#include <vector>

#include <imgui.h>

#include "VkBuffers.h"
#include "VkCommandBuffer.h"
#include "VkCore.h"
#include "VkRenderPass.h"

namespace SnowEngine {
class VkGui {
public:
    VkGui(VkCore *core, VkRenderPass *renderPass, Window *window,
          std::vector<VkFramebuffer *> sceneFramebuffers);
    ~VkGui();

    void Begin(VkCommandBuffer *commandBuffer);
    void End(VkCommandBuffer *commandBuffer);
    VkExtent2D ViewportExtent() const { return mViewportExtent; }
    void SetSceneFramebuffers(std::vector<VkFramebuffer *> sceneFramebuffers);

private:
    void CreateDescriptorPool();
    void CreateSceneSampler();
    void InitImGui();
    void RegisterSceneImages();

    Window *mWindow;
    VkCore *mCore;
    VkRenderPass *mRenderPass;

    VkDescriptorPool mDescriptorPool;
    VkSampler mSceneSampler;
    std::vector<ImTextureID> mSceneTextureIds;
    std::vector<VkFramebuffer *> mSceneFramebuffers;
    VkExtent2D mViewportExtent;
};
} // namespace SnowEngine