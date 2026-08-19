#pragma once

#include <vector>

#include <imgui.h>

#include "Graphics/CommandBuffer.h"
#include "Graphics/Framebuffer.h"
#include "Graphics/Gui.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkDescriptorSet.hpp"
#include "RHI/VkRenderPass.h"

namespace SnowEngine::Vulkan {
class VkGui : public Gui {
public:
    VkGui(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
          std::shared_ptr<VkRenderPass> renderPass);
    ~VkGui();

    void
    Begin(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;

    ImTextureID SetSceneFramebuffer(
        const std::shared_ptr<Framebuffer> &sceneFramebuffers) override;

    void DeregisterSceneFramebuffer(ImTextureID textureId) override;

    ImFont *LoadFont(const std::string &fontPath, bool isDefault = false,
                     float size = 16.0f) override;
    void LoadIconFont(const std::string &fontPath, const ImWchar *glyphRanges,
                      float size = 16.0f) override;

    static ImTextureID GetImGuiTexture(VkImage *image, VkImageSampler *sampler);
    static void DeleteImGuiTexture(ImTextureID textureId);

private:
    void CreateDescriptorPool();
    void CreateSceneSampler();
    void InitImGui();

    std::shared_ptr<Window> mWindow;
    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkRenderPass> mRenderPass;

    VkDescriptorPool mDescriptorPool;

    // TODO: Uses custom sampler class and add texture by static method
    VkSampler mSceneSampler;
};
} // namespace SnowEngine::Vulkan