#include "Core/JobSystem.h"

#include <algorithm>
#include <chrono>
#include <random>

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <immintrin.h>
#define SNOW_CPU_PAUSE() _mm_pause()
#elif defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define SNOW_CPU_PAUSE() _mm_pause()
#elif defined(__aarch64__) || defined(_M_ARM64)
#define SNOW_CPU_PAUSE() __yield()
#else
#define SNOW_CPU_PAUSE() std::this_thread::yield()
#endif

namespace SnowEngine {
thread_local const JobSystem *JobSystem::sWorkerOwner{nullptr};
thread_local i32 JobSystem::sWorkerIndex{-1};

/* ── JobHandle ──────────────────────────────────────────────────────────── */

JobHandle::JobHandle(JobTask *task) : mTask(task) {
    if (mTask && mTask->Owner) {
        mTask->Owner->AddTaskRef(mTask);
    }
}

JobHandle::~JobHandle() { Reset(); }

JobHandle::JobHandle(const JobHandle &other) : mTask(other.mTask) {
    if (mTask && mTask->Owner) {
        mTask->Owner->AddTaskRef(mTask);
    }
}

JobHandle &JobHandle::operator=(const JobHandle &other) {
    if (this != &other) {
        Reset();
        mTask = other.mTask;
        if (mTask && mTask->Owner) {
            mTask->Owner->AddTaskRef(mTask);
        }
    }
    return *this;
}

JobHandle::JobHandle(JobHandle &&other) noexcept : mTask(other.mTask) {
    other.mTask = nullptr;
}

JobHandle &JobHandle::operator=(JobHandle &&other) noexcept {
    if (this != &other) {
        Reset();
        mTask = other.mTask;
        other.mTask = nullptr;
    }
    return *this;
}

b8 JobHandle::IsComplete() const {
    return !mTask || mTask->DoneFlag.load(std::memory_order_acquire);
}

void JobHandle::Wait() const {
    if (mTask && mTask->Owner) {
        mTask->Owner->Wait(*this);
    }
}

void JobHandle::Reset() {
    if (mTask) {
        JobTask *task = mTask;
        mTask = nullptr;
        if (task->Owner) {
            task->Owner->ReleaseTaskRef(task);
        }
    }
}

/* ── WorkStealingDeque (Chase-Lev) ──────────────────────────────────────── */

b8 WorkStealingDeque::Push(JobTask *task) {
    const i64 bottomIndex = mBottom.load(std::memory_order_relaxed);
    const i64 topIndex = mTop.load(std::memory_order_acquire);
    if (bottomIndex - topIndex >= kCapacity) {
        return false;
    }

    mBuffer[bottomIndex & kMask].store(task, std::memory_order_relaxed);
    // Release: a thief whose acquire load observes the new bottom also sees
    // the slot and all writes published to *task before Push().
    mBottom.store(bottomIndex + 1, std::memory_order_release);
    return true;
}

JobTask *WorkStealingDeque::PopOwner() {
    const i64 bottomIndex = mBottom.load(std::memory_order_relaxed) - 1;
    mBottom.store(bottomIndex, std::memory_order_relaxed);

    // Full fence prevents store-load reordering so thieves observe the
    // decremented bottom before we read top (even on x86-64).
    std::atomic_thread_fence(std::memory_order_seq_cst);

    i64 topIndex = mTop.load(std::memory_order_relaxed);
    if (topIndex > bottomIndex) {
        mBottom.store(bottomIndex + 1, std::memory_order_relaxed);
        return nullptr;
    }

    JobTask *task = mBuffer[bottomIndex & kMask].load(std::memory_order_relaxed);
    if (topIndex != bottomIndex) {
        return task;
    }

    // Last item: race any concurrent thief using the same CAS on top.
    const b8 won = mTop.compare_exchange_strong(
        topIndex, topIndex + 1, std::memory_order_seq_cst,
        std::memory_order_relaxed);
    mBottom.store(bottomIndex + 1, std::memory_order_relaxed);
    return won ? task : nullptr;
}

JobTask *WorkStealingDeque::Steal() {
    i64 topIndex = mTop.load(std::memory_order_acquire);
    // Pairs with the full fence in PopOwner(): read top before bottom.
    std::atomic_thread_fence(std::memory_order_seq_cst);
    const i64 bottomIndex = mBottom.load(std::memory_order_acquire);
    if (topIndex >= bottomIndex) {
        return nullptr;
    }

    JobTask *task = mBuffer[topIndex & kMask].load(std::memory_order_relaxed);
    if (!mTop.compare_exchange_strong(topIndex, topIndex + 1,
                                      std::memory_order_seq_cst,
                                      std::memory_order_relaxed)) {
        return nullptr;
    }
    return task;
}

/* ── JobSystem ──────────────────────────────────────────────────────────── */

JobSystem::JobSystem(i32 workerCount) {
    if (workerCount < 0) {
        const u32 hw = std::thread::hardware_concurrency();
        workerCount = std::max<i32>(1, static_cast<i32>(hw) - 1);
    }
    workerCount = std::max<i32>(1, workerCount);

    mDeques.reserve(static_cast<size_t>(workerCount));
    mWorkerStats.reserve(static_cast<size_t>(workerCount));
    mWorkers.reserve(static_cast<size_t>(workerCount));

    for (i32 i = 0; i < workerCount; ++i) {
        mDeques.push_back(std::make_unique<WorkStealingDeque>());
        mWorkerStats.push_back(std::make_unique<JobWorkerStats>());
    }

    for (i32 i = 0; i < workerCount; ++i) {
        mWorkers.emplace_back([this, i]() { WorkerLoop(i); });
    }
}

JobSystem::~JobSystem() {
    WaitAll();

    mRunning.store(false, std::memory_order_release);
    mWakeEpoch.fetch_add(1, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(mSleepLock);
        mWakeSignal.notify_all();
    }
    for (std::thread &worker : mWorkers) {
        if (worker.joinable()) {
            worker.join();
        }
    }

    std::lock_guard<std::mutex> poolLock(mPoolLock);
    for (JobTask *task : mTaskPool) {
        delete task;
    }
    mTaskPool.clear();
}

i32 JobSystem::GetCurrentWorkerIndex() const {
    return (sWorkerOwner == this) ? sWorkerIndex : -1;
}

JobTask *JobSystem::AcquireTask() {
    JobTask *task = nullptr;
    {
        std::lock_guard<std::mutex> lock(mPoolLock);
        if (!mTaskPool.empty()) {
            task = mTaskPool.back();
            mTaskPool.pop_back();
        }
    }

    if (!task) {
        task = new JobTask();
    }

    task->Body = nullptr;
    task->OpenPrereqs.store(1, std::memory_order_relaxed);
    task->Dependents.clear();
    task->Done = false;
    task->DoneFlag.store(false, std::memory_order_relaxed);
    task->RefCount.store(1, std::memory_order_relaxed); // Scheduler's ref
    task->Owner = this;
    return task;
}

void JobSystem::AddTaskRef(JobTask *task) {
    if (task) {
        task->RefCount.fetch_add(1, std::memory_order_relaxed);
    }
}

void JobSystem::ReleaseTaskRef(JobTask *task) {
    if (!task) {
        return;
    }
    if (task->RefCount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        task->Body = nullptr;
        task->Dependents.clear();
        std::lock_guard<std::mutex> lock(mPoolLock);
        static constexpr size_t kMaxPooledTasks = 4096;
        if (mTaskPool.size() < kMaxPooledTasks) {
            mTaskPool.push_back(task);
        } else {
            delete task;
        }
    }
}

JobHandle JobSystem::Submit(std::function<void()> body,
                            std::initializer_list<JobHandle> prereqs) {
    return Submit(std::move(body),
                  std::span<const JobHandle>(prereqs.begin(), prereqs.size()));
}

JobHandle JobSystem::Submit(std::function<void()> body,
                            std::span<const JobHandle> prereqs) {
    JobTask *task = AcquireTask();
    task->Body = std::move(body);
    JobHandle handle(task); // Adds caller's ref before task can execute.

    mInFlight.fetch_add(1, std::memory_order_relaxed);

    for (const JobHandle &prereqHandle : prereqs) {
        JobTask *prereq = prereqHandle.mTask;
        if (!prereq || prereq == task) {
            continue;
        }
        // Checking Done and linking Dependents under one lock prevents a race
        // where prereq finishes between the check and push_back.
        std::lock_guard<std::mutex> lock(prereq->DependentsLock);
        if (!prereq->Done) {
            task->OpenPrereqs.fetch_add(1, std::memory_order_relaxed);
            AddTaskRef(task); // Keep dependent alive until prereq releases it.
            prereq->Dependents.push_back(task);
        }
    }

    ReleaseHold(task); // Drop submitter's initial hold.
    return handle;
}

JobHandle JobSystem::ParallelFor(u32 count, u32 batchSize,
                                 std::function<void(u32, u32)> fn,
                                 std::initializer_list<JobHandle> prereqs) {
    return ParallelFor(
        count, batchSize, std::move(fn),
        std::span<const JobHandle>(prereqs.begin(), prereqs.size()));
}

JobHandle JobSystem::ParallelFor(u32 count, u32 batchSize,
                                 std::function<void(u32, u32)> fn,
                                 std::span<const JobHandle> prereqs) {
    if (count == 0 || !fn) {
        return Submit([]() {}, prereqs);
    }

    const u32 effectiveBatch = std::max(1u, batchSize);
    const u32 batchCount = (count + effectiveBatch - 1u) / effectiveBatch;
    if (batchCount == 1u) {
        return Submit([fn = std::move(fn), count]() { fn(0u, count); },
                      prereqs);
    }

    auto sharedFn =
        std::make_shared<std::function<void(u32, u32)>>(std::move(fn));
    std::vector<JobHandle> batchHandles;
    batchHandles.reserve(batchCount);

    for (u32 b = 0; b < batchCount; ++b) {
        const u32 begin = b * effectiveBatch;
        const u32 end = std::min(begin + effectiveBatch, count);
        batchHandles.push_back(Submit(
            [sharedFn, begin, end]() { (*sharedFn)(begin, end); }, prereqs));
    }

    return Submit([]() {},
                  std::span<const JobHandle>(batchHandles.data(),
                                             batchHandles.size()));
}

void JobSystem::Wait(const JobHandle &handle) {
    if (!handle.IsValid()) {
        return;
    }

    const i32 myIndex = GetCurrentWorkerIndex();
    while (!handle.IsComplete()) {
        if (JobTask *task = FindWork(myIndex)) {
            RunTask(task, myIndex);
        } else {
            for (u32 spin = 0; spin < 32 && !handle.IsComplete(); ++spin) {
                SNOW_CPU_PAUSE();
            }
            if (!handle.IsComplete()) {
                std::this_thread::yield();
            }
        }
    }
}

void JobSystem::WaitAll() {
    const i32 myIndex = GetCurrentWorkerIndex();
    while (mInFlight.load(std::memory_order_acquire) > 0) {
        if (JobTask *task = FindWork(myIndex)) {
            RunTask(task, myIndex);
        } else {
            for (u32 spin = 0;
                 spin < 32 && mInFlight.load(std::memory_order_acquire) > 0;
                 ++spin) {
                SNOW_CPU_PAUSE();
            }
            if (mInFlight.load(std::memory_order_acquire) > 0) {
                std::this_thread::yield();
            }
        }
    }
}

JobSystemStatsSnapshot JobSystem::GetStats() const {
    JobSystemStatsSnapshot snap{};
    snap.WorkerCount = static_cast<u32>(mWorkers.size());
    snap.InFlightJobs = mInFlight.load(std::memory_order_relaxed);
    for (const auto &ws : mWorkerStats) {
        snap.TotalJobsCompleted +=
            ws->JobsCompleted.load(std::memory_order_relaxed);
        snap.TotalJobsStolen += ws->JobsStolen.load(std::memory_order_relaxed);
    }
    return snap;
}

void JobSystem::ReleaseHold(JobTask *task) {
    if (task->OpenPrereqs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        Enqueue(task);
    }
}

void JobSystem::Enqueue(JobTask *task) {
    const b8 pushedToOwnDeque =
        (sWorkerOwner == this && sWorkerIndex >= 0 &&
         mDeques[static_cast<size_t>(sWorkerIndex)]->Push(task));
    if (!pushedToOwnDeque) {
        std::lock_guard<std::mutex> lock(mInjectLock);
        mInjectQueue.push_back(task);
    }
    mWakeEpoch.fetch_add(1, std::memory_order_release);
    mWakeSignal.notify_one();
}

JobTask *JobSystem::FindWork(i32 myIndex) {
    // 1. Work-first: pop from our own deque (LIFO, cache-hot).
    if (myIndex >= 0) {
        if (JobTask *task = mDeques[static_cast<size_t>(myIndex)]->PopOwner()) {
            return task;
        }
    }

    // 2. Drain external submissions / overflow from the injection queue.
    {
        std::lock_guard<std::mutex> lock(mInjectLock);
        if (!mInjectQueue.empty()) {
            JobTask *task = mInjectQueue.front();
            mInjectQueue.pop_front();
            return task;
        }
    }

    // 3. Random-victim work stealing (FIFO from victim's top).
    const size_t workerCount = mDeques.size();
    if (workerCount == 0 || (workerCount == 1 && myIndex == 0)) {
        return nullptr;
    }

    thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<size_t> pickVictim(0, workerCount - 1);
    const size_t maxAttempts = workerCount * 2;
    for (size_t attempt = 0; attempt < maxAttempts; ++attempt) {
        const size_t victim = pickVictim(rng);
        if (static_cast<i32>(victim) == myIndex) {
            continue;
        }
        if (JobTask *task = mDeques[victim]->Steal()) {
            if (myIndex >= 0) {
                mWorkerStats[static_cast<size_t>(myIndex)]
                    ->JobsStolen.fetch_add(1, std::memory_order_relaxed);
            }
            return task;
        }
    }

    return nullptr;
}

void JobSystem::RunTask(JobTask *task, i32 myIndex) {
    if (task->Body) {
        task->Body();
    }

    {
        std::lock_guard<std::mutex> lock(task->DependentsLock);
        task->Done = true;
    }

    // Done is now true, so Submit() will no longer append to Dependents.
    for (JobTask *dependent : task->Dependents) {
        ReleaseHold(dependent);
        ReleaseTaskRef(dependent); // Release the link ref added in Submit().
    }
    task->Dependents.clear();

    task->DoneFlag.store(true, std::memory_order_release);

    if (myIndex >= 0) {
        mWorkerStats[static_cast<size_t>(myIndex)]->JobsCompleted.fetch_add(
            1, std::memory_order_relaxed);
    }

    ReleaseTaskRef(task); // Release scheduler's ref before dropping mInFlight.
    mInFlight.fetch_sub(1, std::memory_order_acq_rel);
}

void JobSystem::WorkerLoop(i32 myIndex) {
    sWorkerOwner = this;
    sWorkerIndex = myIndex;

    while (mRunning.load(std::memory_order_acquire)) {
        // Sample wake epoch BEFORE probing queues so work enqueued concurrently
        // with an empty FindWork() still trips the epoch check immediately.
        const u64 observedEpoch = mWakeEpoch.load(std::memory_order_acquire);
        if (JobTask *task = FindWork(myIndex)) {
            RunTask(task, myIndex);
            continue;
        }

        // Pattern from §15: spin briefly with PAUSE (~10 us) to catch tight
        // DAG handoffs without kernel sleep overhead, then park on CV.
        const auto spinStart = std::chrono::steady_clock::now();
        b8 wokeEarly = false;
        while (mRunning.load(std::memory_order_acquire)) {
            for (u32 i = 0; i < 64; ++i) {
                SNOW_CPU_PAUSE();
            }
            if (mWakeEpoch.load(std::memory_order_acquire) != observedEpoch) {
                wokeEarly = true;
                break;
            }
            const auto elapsedUs =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - spinStart)
                    .count();
            if (elapsedUs > 10) {
                break;
            }
        }
        if (wokeEarly || !mRunning.load(std::memory_order_acquire)) {
            continue;
        }

        std::unique_lock<std::mutex> lock(mSleepLock);
        mWakeSignal.wait_for(
            lock, std::chrono::microseconds(100), [this, observedEpoch]() {
                return !mRunning.load(std::memory_order_acquire) ||
                       mWakeEpoch.load(std::memory_order_acquire) !=
                           observedEpoch;
            });
    }

    sWorkerOwner = nullptr;
    sWorkerIndex = -1;
}
} // namespace SnowEngine
