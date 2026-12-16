#pragma once

#include <memory>
#include <vector>

#include "Core/IEvent.hpp"
#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class Window;
class Surface;
class RenderPass;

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

    /**
     * @brief Waits for a specific frame's fence to be signaled.
     *
     * This is useful for reading back GPU-generated data before proceeding.
     * Default implementation does nothing (for platforms without fence support).
     */
    virtual void WaitForFrame(u32 frameIndex) {}

    /** @brief Returns the current frame-in-flight index (0 to maxFramesInFlight-1). */
    virtual u32 GetCurrentFrameIndex() const = 0;

protected:
    Surface() = default;
};
} // namespace SnowEngine