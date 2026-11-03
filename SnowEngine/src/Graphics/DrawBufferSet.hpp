#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Buffers.hpp"

namespace SnowEngine {
/**
 * @brief Per-frame instance and indirect buffers for a mesh draw pass.
 *
 * These buffers are host-visible and filled from the CPU while passes are
 * recorded, so every pass that writes them needs its own set. Sharing one
 * set means the last pass recorded overwrites the data every pass will use.
 */
template <typename TInstance, typename TIndirectCommand> class DrawBufferSet {
public:
    void EnsureCapacity(u32 frameIndex, u32 imageCount, u32 drawCount) {
        if (mInstances.size() < imageCount) {
            mInstances.resize(imageCount);
            mIndirect.resize(imageCount);
        }
        if (frameIndex >= imageCount) {
            return;
        }

        if (!mInstances[frameIndex]) {
            static constexpr u32 kInitialCapacity = 256;
            u32 capacity = std::max(drawCount, kInitialCapacity);
            mInstances[frameIndex] = std::shared_ptr<StorageBuffer<TInstance>>(
                StorageBuffer<TInstance>::Create(capacity));
            mIndirect[frameIndex] =
                std::unique_ptr<IndirectBuffer<TIndirectCommand>>(
                    IndirectBuffer<TIndirectCommand>::Create(capacity));
            return;
        }

        if (mInstances[frameIndex]->GetCapacity() < drawCount) {
            mInstances[frameIndex]->Resize(
                std::max(drawCount, mInstances[frameIndex]->GetCapacity() * 2));
        }
        if (mIndirect[frameIndex]->GetCapacity() < drawCount) {
            mIndirect[frameIndex]->Resize(
                std::max(drawCount, mIndirect[frameIndex]->GetCapacity() * 2));
        }
    }

    StorageBuffer<TInstance> *GetInstance(u32 frameIndex) const {
        if (frameIndex >= mInstances.size()) {
            return nullptr;
        }
        return mInstances[frameIndex].get();
    }

    IndirectBuffer<TIndirectCommand> *GetIndirect(u32 frameIndex) const {
        if (frameIndex >= mIndirect.size()) {
            return nullptr;
        }
        return mIndirect[frameIndex].get();
    }

private:
    std::vector<std::shared_ptr<StorageBuffer<TInstance>>> mInstances;
    std::vector<std::unique_ptr<IndirectBuffer<TIndirectCommand>>> mIndirect;
};
} // namespace SnowEngine
