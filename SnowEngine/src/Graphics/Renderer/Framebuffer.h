#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/RenderPass.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
class Surface;

class Framebuffer {
public:
    static std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
    Create(const std::vector<RenderPassAttachment> &attachments, u32 width,
           u32 height, u32 count = 1, u32 layerCount = 1);
    static std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
    Create(u32 width, u32 height, ImageFormat colorFormat, u32 count = 1);
    static std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
    Create(u32 width, u32 height, ImageFormat colorFormat,
           ImageFormat depthFormat, u32 count = 1);
    static std::vector<std::shared_ptr<Framebuffer>>
    FromSurface(std::shared_ptr<RenderPass> renderPass,
                std::shared_ptr<Surface> surface);
    virtual ~Framebuffer() = default;

    virtual uvec2 GetExtent() const = 0;
    virtual std::shared_ptr<Image> GetColorImage() = 0;
    virtual std::shared_ptr<Image> GetDepthImage() = 0;

protected:
    Framebuffer() = default;
};
} // namespace SnowEngine