#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
class JobSystem;

// Hardcoded 64-byte x86-64 cache line size to avoid ABI warnings from
// std::hardware_destructive_interference_size in headers.
constexpr size_t kJobCacheLineBytes = 64;

/**
 * @brief Node in the job dependency DAG (pooled internally by JobSystem).
 *
 * Mirrors the dependency-DAG design from "Job Systems from Scratch":
 * `OpenPrereqs` starts at 1 (the submitter's hold) and increments for each
 * unfinished prerequisite under `DependentsLock`. Exactly one caller sees
 * `OpenPrereqs` transition 1 -> 0 and enqueues the task.
 */
struct JobTask {
    std::function<void()> Body;
    std::atomic<i32> OpenPrereqs{1};
    std::mutex DependentsLock;
    std::vector<JobTask *> Dependents;
    b8 Done{false};
    std::atomic<b8> DoneFlag{false};
    std::atomic<u32> RefCount{0};
    JobSystem *Owner{nullptr};
};

/**
 * @brief Lightweight, copyable handle to a submitted DAG job.
 *
 * Intrusively reference-counts the underlying pooled JobTask so tasks are
 * recycled automatically once both the scheduler and all handles release them.
 */
class JobHandle {
public:
    JobHandle() = default;
    ~JobHandle();

    JobHandle(const JobHandle &other);
    JobHandle &operator=(const JobHandle &other);
    JobHandle(JobHandle &&other) noexcept;
    JobHandle &operator=(JobHandle &&other) noexcept;

    b8 IsValid() const { return mTask != nullptr; }
    b8 IsComplete() const;

    /** Helps execute ready jobs on the calling thread until this task
     *  completes (work-first waiting, never deadlocks when called from a
     *  worker thread). */
    void Wait() const;

    void Reset();

private:
    explicit JobHandle(JobTask *task);

    JobTask *mTask{nullptr};

    friend class JobSystem;
};

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324) // Intentional cache-line padding via alignas(64)
#endif

/**
 * @brief Per-worker performance counters separated onto distinct cache lines
 * to prevent false sharing between an owner thread and stealing thieves.
 */
struct JobWorkerStats {
    alignas(kJobCacheLineBytes) std::atomic<u64> JobsCompleted{0};
    alignas(kJobCacheLineBytes) std::atomic<u64> JobsStolen{0};
};

struct JobSystemStatsSnapshot {
    u32 WorkerCount{0};
    u64 TotalJobsCompleted{0};
    u64 TotalJobsStolen{0};
    i32 InFlightJobs{0};
};

/**
 * @brief Bounded lock-free Chase-Lev work-stealing deque (Lê et al. C11/C++11
 * memory orderings).
 *
 * - Owner thread pushes and pops from the bottom (LIFO, cache-hot).
 * - Thief threads CAS-steal from the top (FIFO, coarse subtrees).
 */
class WorkStealingDeque {
public:
    static constexpr i64 kCapacity = 1024;
    static_assert((kCapacity & (kCapacity - 1)) == 0,
                  "WorkStealingDeque::kCapacity must be a power of two");
    static constexpr i64 kMask = kCapacity - 1;

    WorkStealingDeque() = default;
    WorkStealingDeque(const WorkStealingDeque &) = delete;
    WorkStealingDeque &operator=(const WorkStealingDeque &) = delete;

    b8 Push(JobTask *task);
    JobTask *PopOwner();
    JobTask *Steal();

private:
    alignas(kJobCacheLineBytes) std::atomic<i64> mTop{0};
    alignas(kJobCacheLineBytes) std::atomic<i64> mBottom{0};
    // Atomic slots prevent data races when a slow thief reads a slot that is
    // being overwritten after wraparound (the thief's CAS subsequently fails).
    alignas(kJobCacheLineBytes) std::atomic<JobTask *> mBuffer[kCapacity]{};
};

/**
 * @brief Work-stealing DAG job scheduler for SnowEngine.
 *
 * Implements the architecture from "Job Systems from Scratch":
 * - Per-worker cache-line-aligned Chase-Lev deques (`WorkStealingDeque`)
 * - Thread-safe injection queue for external submitters & overflow
 * - Lock-free DAG hold-counting (`OpenPrereqs`) with mutex-guarded late
 *   prerequisite linking (`DependentsLock` + `Done`)
 * - Work-helping `Wait(handle)` and `WaitAll()`
 * - Spin-with-PAUSE (`_mm_pause`) then condition-variable park in workers
 * - Pooled `JobTask` recycling (zero per-job heap churn after warmup)
 */
class JobSystem {
public:
    /** Spawns `workerCount` worker threads. When `workerCount < 0`, leaves one
     *  hardware thread for the main/render thread and the OS. */
    explicit JobSystem(i32 workerCount = -1);
    ~JobSystem();

    JobSystem(const JobSystem &) = delete;
    JobSystem &operator=(const JobSystem &) = delete;

    u32 GetWorkerCount() const {
        return static_cast<u32>(mWorkers.size());
    }

    /** Returns the calling thread's worker index, or -1 for non-worker
     *  threads (such as the main thread). */
    i32 GetCurrentWorkerIndex() const;

    /** Submits a task that runs once every prerequisite in @p prereqs finishes. */
    JobHandle Submit(std::function<void()> body,
                     std::initializer_list<JobHandle> prereqs = {});
    JobHandle Submit(std::function<void()> body,
                     std::span<const JobHandle> prereqs);

    /** Splits `[0, count)` into batches of at most `batchSize` elements and
     *  runs `fn(u32 begin, u32 end)` across worker threads. Returns a handle
     *  that completes once every batch has finished. */
    JobHandle ParallelFor(u32 count, u32 batchSize,
                          std::function<void(u32, u32)> fn,
                          std::initializer_list<JobHandle> prereqs = {});
    JobHandle ParallelFor(u32 count, u32 batchSize,
                          std::function<void(u32, u32)> fn,
                          std::span<const JobHandle> prereqs);

    /** Helps run ready work until @p handle completes. */
    void Wait(const JobHandle &handle);

    /** Helps run ready work until every submitted task has finished. */
    void WaitAll();

    JobSystemStatsSnapshot GetStats() const;

private:
    JobTask *AcquireTask();
    void AddTaskRef(JobTask *task);
    void ReleaseTaskRef(JobTask *task);

    void ReleaseHold(JobTask *task);
    void Enqueue(JobTask *task);
    JobTask *FindWork(i32 myIndex);
    void RunTask(JobTask *task, i32 myIndex);
    void WorkerLoop(i32 myIndex);

    std::vector<std::unique_ptr<WorkStealingDeque>> mDeques;
    std::vector<std::unique_ptr<JobWorkerStats>> mWorkerStats;
    std::vector<std::thread> mWorkers;

    std::mutex mInjectLock;
    std::deque<JobTask *> mInjectQueue;

    std::mutex mPoolLock;
    std::vector<JobTask *> mTaskPool;

    std::atomic<b8> mRunning{true};
    alignas(kJobCacheLineBytes) std::atomic<i32> mInFlight{0};
    alignas(kJobCacheLineBytes) std::atomic<u64> mWakeEpoch{0};

    std::mutex mSleepLock;
    std::condition_variable mWakeSignal;

    static thread_local const JobSystem *sWorkerOwner;
    static thread_local i32 sWorkerIndex;

    friend class JobHandle;
};

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
} // namespace SnowEngine
