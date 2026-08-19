#pragma once

#include <cstdint>
#include <memory>

#include "Core/Types.h"

namespace SnowEngine {
class CommandBuffer {
public:
    static CommandBuffer *Create(uint32_t count = 1);
    virtual ~CommandBuffer() = default;

    virtual u32 GetCurrentFrameIndex() const = 0;

    virtual void Begin(uint32_t index = 0) = 0;
    virtual void End() = 0;

    virtual void Draw(uint32_t vertexCount, uint32_t instanceCount = 1,
                      uint32_t firstVertex = 0,
                      uint32_t firstInstance = 0) const = 0;

protected:
    CommandBuffer() = default;
};
} // namespace SnowEngine