#pragma once

#include <memory>

#include <vulkan/vulkan.h>

#include "RHI/VkCore.h"

namespace SnowEngine::Vulkan {
class VkSurface;
class VkImage;
class VkRenderPass;

class VkFramebuffer {
public:
    VkFramebuffer(std::shared_ptr<VkCore> core,
                  std::shared_ptr<VkRenderPass> renderPass,
                  std::unique_ptr<VkImage> image,
                  std::unique_ptr<VkImage> depthImage = nullptr);
    ~VkFramebuffer();

    inline ::VkFramebuffer GetFramebuffer() const { return mFramebuffer; }
    inline VkExtent2D GetExtent() const { return mExtent; }
    inline const std::unique_ptr<VkImage> &Image() const { return mImage; }
    inline const std::unique_ptr<VkImage> &DepthImage() const {
        return mDepthImage;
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