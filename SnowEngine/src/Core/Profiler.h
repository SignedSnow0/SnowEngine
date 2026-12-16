#pragma once
#include <map>
#include <string>

#include "Core/Timer.h"
#include "Core/Types.h"

namespace SnowEngine {
class ScopedProfiler {
public:
    ~ScopedProfiler();

private:
    ScopedProfiler(const std::string &name);

    std::string mName;

    friend class Profiler;
};

class Profiler {
public:
    static void Init();
    static void Shutdown();

    static Profiler &Get();

    void Start(const std::string &name);
    ScopedProfiler StartScoped(const std::string &name);

    void Stop(const std::string &name);
    f32 GetElapsed(const std::string &name);

private:
    Profiler() = default;

    std::map<std::string, Timer> mTimers;
    std::map<std::string, f32> mElapsedTimes;

    static Profiler *sInstance;
};
} // namespace SnowEngine