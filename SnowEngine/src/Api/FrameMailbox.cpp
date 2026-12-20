#include "Api/FrameMailbox.h"

#include <cstring>
#include <limits>

#include "Graphics/Renderer/Texture.h"

namespace SnowEngine::Api {
void FrameMailbox::HarvestCompleted(uint32_t frameIndex) {
    PendingReadback completed{};
    uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(mFrameMutex);
        if (frameIndex >= mPendingReadbacks.size()) {
            return;
        }
        auto &entry = mPendingReadbacks[frameIndex];
        if (!entry.pending) {
            return;
        }
        completed = std::move(entry);
        entry.pending = false;
        entry.image.reset();
        generation = mGeneration;
    }

    if (completed.image) {
        PublishFromImage(completed.image.get(), frameIndex, completed.width,
                         completed.height, completed.frameId, generation);
    }
}

void FrameMailbox::HarvestAnyReady(
    uint32_t excludeFrameIndex,
    const std::function<bool(uint32_t)> &isComplete) {
    if (!isComplete) {
        return;
    }

    uint32_t count = 0;
    {
        std::lock_guard<std::mutex> lock(mFrameMutex);
        count = static_cast<uint32_t>(mPendingReadbacks.size());
    }

    for (uint32_t i = 0; i < count; ++i) {
        if (i == excludeFrameIndex) {
            continue;
        }
        bool isPending = false;
        {
            std::lock_guard<std::mutex> lock(mFrameMutex);
            if (i < mPendingReadbacks.size()) {
                isPending = mPendingReadbacks[i].pending;
            }
        }
        if (isPending && isComplete(i)) {
            HarvestCompleted(i);
        }
    }
}

void FrameMailbox::TrackPending(uint32_t frameIndex, uint32_t frameCount,
                                std::shared_ptr<SnowEngine::Image> image,
                                uint32_t width, uint32_t height,
                                uint64_t frameId) {
    std::lock_guard<std::mutex> lock(mFrameMutex);
    if (mPendingReadbacks.size() < frameCount) {
        mPendingReadbacks.resize(frameCount);
    }
    if (frameIndex >= mPendingReadbacks.size()) {
        return;
    }

    auto &slot = mPendingReadbacks[frameIndex];
    slot.image = std::move(image);
    slot.width = width;
    slot.height = height;
    slot.frameId = frameId;
    slot.pending = true;
}

void FrameMailbox::Invalidate() {
    std::lock_guard<std::mutex> lock(mFrameMutex);
    ++mGeneration;
    for (auto &pending : mPendingReadbacks) {
        pending.pending = false;
        pending.image.reset();
    }

    for (FrameSlot &slot : mSlots) {
        if (slot.state == FrameSlot::State::Ready) {
            slot.state = FrameSlot::State::Free;
        }
    }
}

void FrameMailbox::ClearPending() {
    std::lock_guard<std::mutex> lock(mFrameMutex);
    mPendingReadbacks.clear();
}

void FrameMailbox::PublishFromImage(const SnowEngine::Image *image,
                                    uint32_t frameIndex, uint32_t width,
                                    uint32_t height, uint64_t frameId,
                                    uint64_t generation) {
    if (!image) {
        return;
    }

    size_t slotIndex = kMailboxSlots;
    {
        std::lock_guard<std::mutex> lock(mFrameMutex);
        if (generation != mGeneration) {
            return;
        }

        for (size_t i = 0; i < mSlots.size(); ++i) {
            if (mSlots[i].state == FrameSlot::State::Free) {
                slotIndex = i;
                break;
            }
        }
        if (slotIndex == kMailboxSlots) {
            uint64_t oldestFrameId = std::numeric_limits<uint64_t>::max();
            for (size_t i = 0; i < mSlots.size(); ++i) {
                if (mSlots[i].state == FrameSlot::State::Ready &&
                    mSlots[i].frame_id < oldestFrameId) {
                    oldestFrameId = mSlots[i].frame_id;
                    slotIndex = i;
                }
            }
        }
        if (slotIndex == kMailboxSlots) {
            return;
        }

        mSlots[slotIndex].state = FrameSlot::State::Writing;
    }

    FrameSlot &slot = mSlots[slotIndex];
    if (!image->FetchReadback(slot.pixels, frameIndex)) {
        std::lock_guard<std::mutex> lock(mFrameMutex);
        slot.state = FrameSlot::State::Free;
        return;
    }

    slot.width = width;
    slot.height = height;
    slot.stride = width * 4u;
    slot.frame_id = frameId;

    {
        std::lock_guard<std::mutex> lock(mFrameMutex);
        // If Invalidate() ran while we were reading back, discard this stale
        // pre-resize frame instead of publishing it.
        slot.state = (generation == mGeneration) ? FrameSlot::State::Ready
                                                 : FrameSlot::State::Free;
    }
}

SnowEngine_Result FrameMailbox::TryAcquire(SnowEngine_FrameView *outFrame) {
    if (!outFrame) {
        return SE_ERROR_INVALID_ARGUMENT;
    }
    std::memset(outFrame, 0, sizeof(*outFrame));

    std::lock_guard<std::mutex> lock(mFrameMutex);

    size_t bestIndex = mSlots.size();
    uint64_t bestFrameId = 0;
    for (size_t i = 0; i < mSlots.size(); ++i) {
        const FrameSlot &slot = mSlots[i];
        if (slot.state == FrameSlot::State::Ready &&
            (bestIndex == mSlots.size() || slot.frame_id > bestFrameId)) {
            bestIndex = i;
            bestFrameId = slot.frame_id;
        }
    }
    if (bestIndex == mSlots.size()) {
        return SE_NO_FRAME;
    }

    // Discard any older Ready slots so subsequent TryAcquire calls never jump
    // backward in time to a stale frame.
    for (size_t i = 0; i < mSlots.size(); ++i) {
        if (i != bestIndex && mSlots[i].state == FrameSlot::State::Ready) {
            mSlots[i].state = FrameSlot::State::Free;
        }
    }

    FrameSlot &slot = mSlots[bestIndex];
    slot.state = FrameSlot::State::Leased;

    outFrame->Width = slot.width;
    outFrame->Height = slot.height;
    outFrame->Stride = slot.stride;
    outFrame->Format = SE_PIXEL_FORMAT_RGBA8_UNORM;
    outFrame->FrameId = slot.frame_id;
    outFrame->LeaseId = slot.frame_id;
    outFrame->Data = slot.pixels.data();
    outFrame->DataSize = slot.pixels.size();
    return SE_OK;
}

SnowEngine_Result FrameMailbox::Release(uint64_t leaseId) {
    if (leaseId == 0) {
        return SE_ERROR_INVALID_ARGUMENT;
    }

    std::lock_guard<std::mutex> lock(mFrameMutex);
    for (FrameSlot &slot : mSlots) {
        if (slot.state == FrameSlot::State::Leased &&
            slot.frame_id == leaseId) {
            slot.state = FrameSlot::State::Free;
            return SE_OK;
        }
    }
    return SE_ERROR_INVALID_ARGUMENT;
}
} // namespace SnowEngine::Api
