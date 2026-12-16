#include "Timer.h"

namespace SnowEngine {
Timer::Timer() : mStartTime(std::chrono::high_resolution_clock::now()) {}

void Timer::Reset() { mStartTime = std::chrono::high_resolution_clock::now(); }

f32 Timer::GetElapsedTime() const {
    auto currentTime = std::chrono::high_resolution_clock::now();
    std::chrono::duration<f32> elapsedTime = currentTime - mStartTime;
    return elapsedTime.count();
}

f32 Timer::GetElapsedTimeMillis() const {
    auto currentTime = std::chrono::high_resolution_clock::now();
    std::chrono::duration<f32, std::milli> elapsedTime =
        currentTime - mStartTime;
    return elapsedTime.count();
}
} // namespace SnowEngine