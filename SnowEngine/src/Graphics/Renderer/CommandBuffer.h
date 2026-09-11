#pragma once

#include <cstdint>
#include <memory>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
class CommandBuffer {
public:
    static CommandBuffer *Create(u32 count = 1);
    virtual ~CommandBuffer() = default;

    virtual u32 GetCurrentFrameIndex() const = 0;

    virtual void Begin(u32 index = 0) = 0;
    virtual void End() = 0;

    virtual void BeginRendering(const RenderingTargets &targets, uvec2 extent,
                                ivec2 offset = {0, 0}) = 0;
    virtual void EndRendering() = 0;

    virtual void Draw(u32 vertexCount, u32 instanceCount = 1,
                      u32 firstVertex = 0, u32 firstInstance = 0) const = 0;

protected:
    CommandBuffer() = default;
};
} // namespace SnowEngine