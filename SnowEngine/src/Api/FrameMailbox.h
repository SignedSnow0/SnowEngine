#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

#include "SnowEngine/SnowEngine.h"

namespace SnowEngine {
class Image;
} // namespace SnowEngine

namespace SnowEngine::Api {
/**
 * @brief Thread-safe triple-buffered pixel mailbox paired with a per-frame
 * pipelined GPU readback ring for headless editor presentation.
 */
class FrameMailbox {
public:
    /// Number of pixel buffers in the triple-buffered mailbox.
    static constexpr uint32_t kMailboxSlots = 3u;

    /** Harvests any completed pipelined readback for @p frameIndex directly
     * into the mailbox. Caller must wait on @p frameIndex's GPU fence first. */
    void HarvestCompleted(uint32_t frameIndex);

    /** Non-blocking harvest of any other pending frame slot whose GPU fence
     * has already signaled (reduces display latency by up to 1 frame). */
    void HarvestAnyReady(uint32_t excludeFrameIndex,
                         const std::function<bool(uint32_t)> &isComplete);

    /** Records a newly submitted composite image for future harvesting when
     * @p frameIndex's fence next completes. */
    void TrackPending(uint32_t frameIndex, uint32_t frameCount,
                      std::shared_ptr<SnowEngine::Image> image, uint32_t width,
                      uint32_t height, uint64_t frameId);

    /** Drops pending readbacks and marks any unleased Ready frames Free (used
     * on viewport resize so pre-resize frames are never displayed). */
    void Invalidate();

    /** Releases all pending image references (call before GPU shutdown). */
    void ClearPending();

    /**
     * @brief Tries to lease a completed frame buffer for presentation.
     *
     * The caller must eventually return the lease with Release().
     *
     * @param outFrame Receives the acquired frame view on success.
     * @return SnowEngine_Result The result status.
     */
    SnowEngine_Result TryAcquire(SnowEngine_FrameView *outFrame);
    /**
     * @brief Releases a previously acquired frame lease.
     *
     * @param leaseId The lease identifier returned by TryAcquire().
     * @return SnowEngine_Result The result status.
     */
    SnowEngine_Result Release(uint64_t leaseId);

private:
    struct FrameSlot {
        enum class State { Free, Writing, Ready, Leased };

        State state{State::Free};
        std::vector<uint8_t> pixels;
        uint32_t width{0};
        uint32_t height{0};
        uint32_t stride{0};
        uint64_t frame_id{0};
    };

    struct PendingReadback {
        std::shared_ptr<SnowEngine::Image> image;
        uint32_t width{0};
        uint32_t height{0};
        uint64_t frameId{0};
        bool pending{false};
    };

    void PublishFromImage(const SnowEngine::Image *image, uint32_t frameIndex,
                          uint32_t width, uint32_t height, uint64_t frameId,
                          uint64_t generation);

    std::vector<PendingReadback> mPendingReadbacks;
    mutable std::mutex mFrameMutex;
    std::array<FrameSlot, kMailboxSlots> mSlots{};
    uint64_t mGeneration{0};
};
} // namespace SnowEngine::Api
