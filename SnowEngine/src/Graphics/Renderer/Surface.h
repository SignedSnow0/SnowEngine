#pragma once

#include <memory>

#include "Core/IEvent.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/Framebuffer.h"
#include "Graphics/Renderer/RenderPass.h"

namespace SnowEngine {
class Window;

enum class ColorSpace { Linear, sRGB };

ImageFormat ColorSpaceToImageFormat(ColorSpace colorSpace);

class FramebufferResizedEvent : public IEvent<Surface> {};

class Surface {
public:
    static std::pair<Surface *, std::shared_ptr<RenderPass>>
    CreateFromWindow(std::shared_ptr<Window> window, b8 useDepth = false,
                     ImageFormat colorFormat = ImageFormat::B8G8R8A8_SRGB);
    static Surface *
    CreateDynamic(std::shared_ptr<Window> window, b8 useDepth = false,
                  ImageFormat colorFormat = ImageFormat::B8G8R8A8_SRGB);
    virtual ~Surface() = default;

    virtual u32 GetImageCount() const = 0;
    virtual uvec2 GetExtent() const = 0;
    virtual u32 AcquireNextImage() = 0;
    virtual void SubmitCommandBuffer(
        const std::shared_ptr<CommandBuffer> &commandBuffer) = 0;
    virtual FramebufferResizedEvent &GetFramebufferResizedEvent() = 0;
    virtual const std::vector<std::shared_ptr<Framebuffer>> &
    GetFramebuffers() const = 0;
    virtual const std::vector<std::shared_ptr<Image>> &
    GetColorImages() const = 0;
    virtual const std::vector<std::shared_ptr<Image>> &
    GetDepthImages() const = 0;

protected:
    Surface() = default;
};
} // namespace SnowEngine