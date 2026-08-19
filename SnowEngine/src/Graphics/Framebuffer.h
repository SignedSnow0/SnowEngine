#pragma once

#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Texture.h"

namespace SnowEngine {
class Surface;
class RenderPass;

class Framebuffer {
public:
    static std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
    Create(u32 width, u32 height, ImageFormat colorFormat, uint32_t count = 1);
    static std::pair<std::vector<Framebuffer *>, std::shared_ptr<RenderPass>>
    Create(u32 width, u32 height, ImageFormat colorFormat,
           ImageFormat depthFormat, uint32_t count = 1);
    static std::vector<std::shared_ptr<Framebuffer>>
    FromSurface(std::shared_ptr<RenderPass> renderPass,
                std::shared_ptr<Surface> surface);
    virtual ~Framebuffer() = default;

    virtual uvec2 GetExtent() const = 0;

protected:
    Framebuffer() = default;
};
} // namespace SnowEngine