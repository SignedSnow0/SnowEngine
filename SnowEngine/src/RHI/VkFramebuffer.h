#pragma once

#include <memory>

#include <vulkan/vulkan.h>

#include "Core/Types.h"
#include "Graphics/Framebuffer.h"
#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkSurface;
class VkImage;
class VkRenderPass;

class VkFramebuffer : public Framebuffer {
public:
    VkFramebuffer(std::shared_ptr<VkCore> core,
                  std::shared_ptr<VkRenderPass> renderPass,
                  std::unique_ptr<VkImage> image,
                  std::unique_ptr<VkImage> depthImage = nullptr);
    ~VkFramebuffer();

    Image *GetColorImage() override {
        return reinterpret_cast<Image *>(mImage.get());
    }
    Image *GetDepthImage() override {
        return reinterpret_cast<Image *>(mDepthImage.get());
    }

    inline ::VkFramebuffer GetFramebuffer() const { return mFramebuffer; }
    inline uvec2 GetExtent() const {
        return uvec2(mExtent.width, mExtent.height);
    }

private:
    void CreateFramebuffer();

    void Resize(std::unique_ptr<VkImage> image,
                std::unique_ptr<VkImage> depthImage);

    std::shared_ptr<VkCore> mCore;

    std::unique_ptr<VkImage> mImage;
    std::unique_ptr<VkImage> mDepthImage;
    std::shared_ptr<VkRenderPass> mRenderPass;

    ::VkFramebuffer mFramebuffer;
    VkExtent2D mExtent;

    friend class VkSurface;
};
} // namespace SnowEngine::Vulkan