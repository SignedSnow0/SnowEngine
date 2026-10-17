#pragma once

#include "Core/Types.h"

#include <cstddef>

namespace SnowEngine {

struct AmbientLight {
    vec3 Color{1.0f, 1.0f, 1.0f};
    f32 Intensity{0.4f};
};

struct DirectionalLight {
    alignas(16) vec3 Direction{0.0f, -1.0f, 0.0f};
    alignas(16) vec3 Color{1.0f, 0.98f, 0.95f};
    f32 Intensity{1.0f};
    i32 ShadowMapIndex{-1};
};

struct PointLight {
    alignas(16) vec3 Position{0.0f, 0.0f, 0.0f};
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 Radius{10.0f};
    f32 Intensity{1.0f};
    f32 Falloff{1.0f};
};

struct SpotLight {
    alignas(16) vec3 Position{0.0f, 0.0f, 0.0f};
    alignas(16) vec3 Direction{0.0f, 0.0f, -1.0f};
    alignas(16) vec3 Color{1.0f, 1.0f, 1.0f};
    f32 InnerCutoff{glm::cos(glm::radians(30.0f))};
    f32 OuterCutoff{glm::cos(glm::radians(45.0f))};
    f32 Intensity{2.0f};
    f32 Radius{15.0f};
    f32 Falloff{1.0f};
};

struct LightCounts {
    u32 NumDirectionalLights{0};
    u32 NumPointLights{0};
    u32 NumSpotLights{0};
};
} // namespace SnowEngine