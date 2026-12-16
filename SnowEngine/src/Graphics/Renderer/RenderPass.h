#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class Pipeline;
class Framebuffer;
class CommandBuffer;

static_assert(std::is_standard_layout_v<ClearValue>,
              "Must maintain C-style layout");
static_assert(sizeof(ClearValue) == 16,
              "ClearValue size should match 16 bytes");

enum class AttachmentUsage {
    Color,
    Depth,
    Stencil,
    DepthStencil,
};

struct RenderPassAttachment {
    ImageFormat Format;
    ImageLayout Layout;
    AttachmentUsage Usage;
    b8 Sampled;
};

class RenderPass {
public:
    virtual ~RenderPass() = default;

    virtual void Begin(const std::shared_ptr<CommandBuffer> &commandBuffer,
                       const std::shared_ptr<Framebuffer> &framebuffer,
                       const std::vector<ClearValue> &clearValues) const = 0;
    virtual void
    End(const std::shared_ptr<CommandBuffer> &commandBuffer) const = 0;

protected:
    RenderPass() = default;
};
} // namespace SnowEngine