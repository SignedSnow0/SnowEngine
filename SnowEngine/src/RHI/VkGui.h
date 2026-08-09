#pragma once

#include <vector>

#include <imgui.h>

#include "VkCommandBuffer.h"
#include "VkCore.h"
#include "VkRenderPass.h"

namespace SnowEngine {
class VkGui {
public:
    VkGui(VkCore *core, Window *window, VkRenderPass *renderPass);
    ~VkGui();

    void Begin(VkCommandBuffer *commandBuffer);
    void End(VkCommandBuffer *commandBuffer);
    ImTextureID SetSceneFramebuffer(VkFramebuffer *sceneFramebuffers);
    void DeregisterSceneFramebuffer(ImTextureID textureId);

    ImFont *LoadFont(const std::string &fontPath, bool isDefault = false,
                     float size = 16.0f);

    void LoadIconFont(const std::string &fontPath, const ImWchar *glyphRanges,
                      float size = 16.0f);

private:
    void CreateDescriptorPool();
    void CreateSceneSampler();
    void InitImGui();

    Window *mWindow;
    VkCore *mCore;
    VkRenderPass *mRenderPass;

    VkDescriptorPool mDescriptorPool;
    VkSampler mSceneSampler;
};
} // namespace SnowEngine