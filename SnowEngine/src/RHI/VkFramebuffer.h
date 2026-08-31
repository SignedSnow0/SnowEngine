#pragma once

#include <memory>
#include <optional>

#include <vulkan/vulkan.h>

#include "Core/Types.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/Texture.h"
#include "RHI/VkCore.h"
#include "RHI/VkImage.h"

namespace SnowEngine::Vulkan {
class VkSurface;
class VkImage;
class VkRenderPass;

class VkFramebuffer : public Framebuffer {
public:
    VkFramebuffer(std::shared_ptr<VkCore> core,
                  std::shared_ptr<VkRenderPass> renderPass,
                  std::shared_ptr<VkImage> image,
                  std::shared_ptr<VkImage> depthImage,
                  std::optional<u32> layerIndex);
    ~VkFramebuffer();

    std::shared_ptr<Image> GetColorImage() override {
        return std::static_pointer_cast<Image>(mImage);
    }
    std::shared_ptr<Image> GetDepthImage() override {
        return std::static_pointer_cast<Image>(mDepthImage);
    }

    inline ::VkFramebuffer GetFramebuffer() const { return mFramebuffer; }
    inline uvec2 GetExtent() const {
        return uvec2(mExtent.width, mExtent.height);
    }

private:
    void CreateFramebuffer();

    void Resize(std::shared_ptr<VkImage> image,
                std::shared_ptr<VkImage> depthImage);

    std::shared_ptr<VkCore> mCore;

    std::shared_ptr<VkImage> mImage;
    std::shared_ptr<VkImage> mDepthImage;
    std::shared_ptr<VkRenderPass> mRenderPass;

    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;
    std::optional<u32> mLayerIndex;

    friend class VkSurface;
};
} // namespace SnowEngine::Vulkan