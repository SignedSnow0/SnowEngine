#pragma once

#include <atomic>
#include <condition_variable>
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
    /// Constructs an invalid handle that refers to no task.
    JobHandle() = default;
    /** @brief Releases the job handle. */
    ~JobHandle();

    /**
     * @brief Copies a handle, incrementing the underlying task's reference
     * count.
     *
     * @param other The handle to copy from.
     */
    JobHandle(const JobHandle &other);
    /**
     * @brief Copy-assigns a handle, releasing the previously referenced task.
     *
     * @param other The handle to copy from.
     * @return JobHandle& A reference to this handle.
     */
    JobHandle &operator=(const JobHandle &other);
    /**
     * @brief Moves a handle, leaving @p other invalid.
     *
     * @param other The handle to move from.
     */
    JobHandle(JobHandle &&other) noexcept;
    /**
     * @brief Move-assigns a handle, releasing the previously referenced task.
     *
     * @param other The handle to move from.
     * @return JobHandle& A reference to this handle.
     */
    JobHandle &operator=(JobHandle &&other) noexcept;

    /**
     * @brief Checks whether the handle refers to a task.
     *
     * @return b8 True if the handle is valid.
     */
    b8 IsValid() const { return mTask != nullptr; }
    /**
     * @brief Checks whether the referenced task has finished executing.
     *
     * @return b8 True if the task is complete (or the handle is invalid).
     */
    b8 IsComplete() const;

    /** Helps execute ready jobs on the calling thread until this task
     *  completes (work-first waiting, never deadlocks when called from a
     *  worker thread). */
    void Wait() const;

    /**
     * @brief Releases the referenced task and makes the handle invalid.
     */
    void Reset();

private:
    explicit JobHandle(JobTask *task);

    JobTask *mTask{nullptr};

    friend class JobSystem;
};

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(                                                               \
    disable : 4324) // Intentional cache-line padding via alignas(64)
#endif

/**
 * @brief Per-worker performance counters separated onto distinct cache lines
 * to prevent false sharing between an owner thread and stealing thieves.
 */
struct JobWorkerStats {
    alignas(kJobCacheLineBytes) std::atomic<u64> JobsCompleted{0};
    alignas(kJobCacheLineBytes) std::atomic<u64> JobsStolen{0};
};

/**
 * @brief Aggregate snapshot of job system counters for diagnostics.
 */
struct JobSystemStatsSnapshot {
    u32 WorkerCount{0};        ///< Number of worker threads.
    u64 TotalJobsCompleted{0}; ///< Jobs completed by workers.
    u64 TotalJobsStolen{0};    ///< Jobs stolen by idle workers.
    i32 InFlightJobs{0};       ///< Jobs still pending or running.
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
    static constexpr i64 kCapacity =
        1024; ///< Number of slots in the ring buffer.
    static_assert((kCapacity & (kCapacity - 1)) == 0,
                  "WorkStealingDeque::kCapacity must be a power of two");
    static constexpr i64 kMask =
        kCapacity - 1; ///< Index mask for the ring buffer.

    /** @brief Creates an empty work-stealing deque. */
    WorkStealingDeque() = default;
    /** @brief Copying is disabled; the deque is move/cache-line sensitive. */
    WorkStealingDeque(const WorkStealingDeque &) = delete;
    /** @brief Copy assignment is disabled. */
    WorkStealingDeque &operator=(const WorkStealingDeque &) = delete;

    /**
     * @brief Pushes a task onto the bottom of the deque (owner thread only).
     *
     * @param task The task to push.
     * @return b8 True if the task was pushed, false if the deque is full.
     */
    b8 Push(JobTask *task);
    /**
     * @brief Pops a task from the bottom of the deque (owner thread only).
     *
     * @return JobTask* The popped task, or nullptr if the deque is empty.
     */
    JobTask *PopOwner();
    /**
     * @brief Steals a task from the top of the deque (thief threads).
     *
     * @return JobTask* The stolen task, or nullptr if the deque is empty or
     * the steal lost a race.
     */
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
    /** @brief Stops the worker threads and releases the scheduler. */
    ~JobSystem();

    /** @brief Copying is disabled; the scheduler owns worker threads. */
    JobSystem(const JobSystem &) = delete;
    /** @brief Copy assignment is disabled. */
    JobSystem &operator=(const JobSystem &) = delete;

    /**
     * @brief Gets the number of worker threads owned by the scheduler.
     *
     * @return u32 The worker thread count.
     */
    u32 GetWorkerCount() const { return static_cast<u32>(mWorkers.size()); }

    /** Returns the calling thread's worker index, or -1 for non-worker
     *  threads (such as the main thread). */
    i32 GetCurrentWorkerIndex() const;

    /**
     * Submits a task that runs once every prerequisite in @p prereqs finishes.
     */
    JobHandle Submit(std::function<void()> body,
                     std::initializer_list<JobHandle> prereqs = {});
    /**
     * @brief Submits a task that runs once every prerequisite finishes.
     *
     * @param body The function to execute on a worker thread.
     * @param prereqs The tasks that must complete before @p body runs.
     * @return JobHandle A handle to the submitted task.
     */
    JobHandle Submit(std::function<void()> body,
                     std::span<const JobHandle> prereqs);

    /** Splits `[0, count)` into batches of at most `batchSize` elements and
     *  runs `fn(u32 begin, u32 end)` across worker threads. Returns a handle
     *  that completes once every batch has finished. */
    JobHandle ParallelFor(u32 count, u32 batchSize,
                          std::function<void(u32, u32)> fn,
                          std::initializer_list<JobHandle> prereqs = {});
    /**
     * @brief Runs a batch-parallel loop with a span of prerequisites.
     *
     * @param count The number of elements to process.
     * @param batchSize The maximum number of elements per batch.
     * @param fn The function called with each batch's `[begin, end)` range.
     * @param prereqs The tasks that must complete before the loop starts.
     * @return JobHandle A handle that completes when all batches finish.
     */
    JobHandle ParallelFor(u32 count, u32 batchSize,
                          std::function<void(u32, u32)> fn,
                          std::span<const JobHandle> prereqs);

    /** Helps run ready work until @p handle completes. */
    void Wait(const JobHandle &handle);

    /** Helps run ready work until every submitted task has finished. */
    void WaitAll();

    /**
     * @brief Captures a point-in-time snapshot of scheduler statistics.
     *
     * @return JobSystemStatsSnapshot The current statistics.
     */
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
