#include "Profiler.h"

namespace SnowEngine {
Profiler *Profiler::sInstance{nullptr};

ScopedProfiler::~ScopedProfiler() { Profiler::Get().Stop(mName); }
ScopedProfiler::ScopedProfiler(const std::string &name) : mName(name) {
    Profiler::Get().Start(mName);
}

void Profiler::Init() { sInstance = new Profiler(); }
void Profiler::Shutdown() {
    delete sInstance;
    sInstance = nullptr;
}

Profiler &Profiler::Get() { return *sInstance; }

void Profiler::Start(const std::string &name) { mTimers[name].Reset(); }
ScopedProfiler Profiler::StartScoped(const std::string &name) {
    return ScopedProfiler(name);
}

void Profiler::Stop(const std::string &name) {
    mElapsedTimes[name] = mTimers[name].GetElapsedTime();
}

f32 Profiler::GetElapsed(const std::string &name) {
    auto it = mElapsedTimes.find(name);
    if (it != mElapsedTimes.end()) {
        return it->second;
    } else {
        return 0.0f;
    }
}
} // namespace SnowEngine