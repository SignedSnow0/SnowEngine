#pragma once

#include "Core/Types.h"

namespace SnowEngine {
struct AmbientLight {
    vec3 Color{1.0f, 1.0f, 1.0f};
    f32 Intensity{1.0f};
};

struct DirectionalLight {
    alignas(16) vec3 direction{0.0f, -1.0f, 0.0f};
    alignas(16) vec3 color{1.0f, 1.0f, 1.0f};
    f32 intensity{1.0f};
};

struct PointLight {
    alignas(16) vec3 position{0.0f, 0.0f, 0.0f};
    f32 radius{1.0f};
    alignas(16) vec3 color{1.0f, 1.0f, 1.0f};
    f32 intensity{1.0f};
    f32 falloff{1.0f};
};

struct SpotLight {
    alignas(16) vec3 position{0.0f, 0.0f, 0.0f};
    f32 innerCutoff{40.0f}; // cos(angle)
    alignas(16) vec3 direction{0.0f, 0.0f, -1.0f};
    f32 outerCutoff{45.0f}; // cos(angle)
    alignas(16) vec3 color{1.0f, 1.0f, 1.0f};
    f32 intensity{1.0f};
    f32 radius{10.0f};
    f32 falloff{1.0f};
};
} // namespace SnowEngine