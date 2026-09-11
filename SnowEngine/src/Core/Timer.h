#pragma once

#include <chrono>

#include "Core/Types.h"

namespace SnowEngine {
class Timer {
public:
    Timer();

    f32 GetElapsedTime() const;
    f32 GetElapsedTimeMillis() const;

    void Reset();

private:
    std::chrono::high_resolution_clock::time_point mStartTime;
};
} // namespace SnowEngine