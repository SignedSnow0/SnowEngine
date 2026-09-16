#pragma once

#include <memory>

#include <imgui.h>
#include <volk.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Gui.h"

namespace SnowEngine::Vulkan {
class VkCore;
class VkSurface;
class VkImage;
class VkImageSampler;

class VkGui : public Gui {
public:
    VkGui(std::shared_ptr<VkCore> core, std::shared_ptr<Window> window,
          std::shared_ptr<VkSurface> surface, VkFormat colorFormat);
    ~VkGui();

    void
    Begin(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;
    void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const override;

    ImTextureID SetSceneImage(const std::shared_ptr<Image> &image) override;

    void DeregisterSceneImage(ImTextureID textureId) override;

    ImFont *LoadFont(const std::string &fontPath, b8 isDefault = false,
                     f32 size = 16.0f) override;
    void LoadIconFont(const std::string &fontPath, const ImWchar *glyphRanges,
                      f32 size = 16.0f) override;

    static ImTextureID GetImGuiTexture(VkImage *image, VkImageSampler *sampler);
    static void DeleteImGuiTexture(ImTextureID textureId);

private:
    void CreateDescriptorPool();
    void CreateSceneSampler();
    void InitImGui(VkFormat colorFormat);

    std::shared_ptr<Window> mWindow;
    std::shared_ptr<VkCore> mCore;
    std::shared_ptr<VkSurface> mSurface;

    VkDescriptorPool mDescriptorPool;

    // TODO: Uses custom sampler class and add texture by static method
    VkSampler mSceneSampler;
};
} // namespace SnowEngine::Vulkan