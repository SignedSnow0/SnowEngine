#pragma once

#include <memory>

#include "Core/Types.h"
#include "Graphics/Renderer/CommandBuffer.h"
#include "Graphics/Renderer/Texture.h"

namespace SnowEngine {
class Pipeline;
class Framebuffer;

union ClearColorValue {
    f32 float32[4];
    i32 int32[4];
    u32 uint32[4];

    constexpr ClearColorValue() : float32{0.0f, 0.0f, 0.0f, 0.0f} {}
    constexpr ClearColorValue(float r, float g, float b, float a)
        : float32{r, g, b, a} {}
    constexpr ClearColorValue(int32_t r, int32_t g, int32_t b, int32_t a)
        : int32{r, g, b, a} {}
    constexpr ClearColorValue(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
        : uint32{r, g, b, a} {}
};

struct ClearDepthStencilValue {
    f32 depth;
    u32 stencil;
};

union ClearValue {
    ClearColorValue color;
    ClearDepthStencilValue depthStencil;

    constexpr ClearValue() : color{} {}
    constexpr ClearValue(const ClearColorValue &col) : color(col) {}
    constexpr ClearValue(const ClearDepthStencilValue &ds) : depthStencil(ds) {}
    constexpr ClearValue(float depth, uint32_t stencil)
        : depthStencil{depth, stencil} {}
};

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