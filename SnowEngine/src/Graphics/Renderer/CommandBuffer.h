#pragma once

#include <cstdint>
#include <memory>

#include "Core/Types.h"

namespace SnowEngine {
struct RenderingTargets;
class Image;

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

    // Clears a storage image to a solid color. The image must be in
    // General or TransferDst layout (e.g. a compute-write rendergraph
    // resource at execute time). Used to guarantee defined contents for
    // downstream passes when a compute pass has nothing to write.
    virtual void ClearColorImage(Image *image, vec4 color) = 0;

protected:
    CommandBuffer() = default;
};
} // namespace SnowEngine