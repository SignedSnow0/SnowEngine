#pragma once

#include <vector>

#include <imgui.h>

#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
class VkGui {
public:
    VkGui(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
          std::shared_ptr<VkRenderPass> renderPass);
    ~VkGui();

    void Begin(std::shared_ptr<VkCommandBuffer> commandBuffer);
    void End(std::shared_ptr<VkCommandBuffer> commandBuffer);

    ImTextureID
    SetSceneFramebuffer(std::shared_ptr<VkFramebuffer> sceneFramebuffers);
    void DeregisterSceneFramebuffer(ImTextureID textureId);

    ImFont *LoadFont(const std::string &fontPath, bool isDefault = false,
                     float size = 16.0f);

    void LoadIconFont(const std::string &fontPath, const ImWchar *glyphRanges,
                      float size = 16.0f);

private:
    void CreateDescriptorPool();
    void CreateSceneSampler();
    void InitImGui();

    std::shared_ptr<Window> mWindow;
    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkRenderPass> mRenderPass;

    VkDescriptorPool mDescriptorPool;
    VkSampler mSceneSampler;
};
} // namespace SnowEngine::Vulkan