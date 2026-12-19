#pragma once

#include "Core/Types.h"

namespace SnowEngine {
/**
 * @brief Directional light parameters used for rendering and shadow mapping.
 */
struct alignas(16) DirectionalLight {
    vec3 Direction{0.0f, -1.0f, 0.0f}; ///< Light direction.
    f32 _pad0{0.0f};
    vec3 Color{1.0f, 0.98f, 0.95f};    ///< Light color.
    f32 Intensity{1.0f};               ///< Light intensity.
    i32 ShadowMapIndex{-1};            ///< Shadow map slot, or -1 if none.
    u32 _pad1[3]{};
};
static_assert(sizeof(DirectionalLight) == 48);

/**
 * @brief Point light parameters (position, color, radius, intensity, and
 * falloff).
 */
struct alignas(16) PointLight {
    vec3 Position{0.0f, 0.0f, 0.0f}; ///< World-space position.
    f32 _pad0{0.0f};
    vec3 Color{1.0f, 1.0f, 1.0f};    ///< Light color.
    f32 Radius{10.0f};               ///< Influence radius.
    f32 Intensity{1.0f};             ///< Light intensity.
    f32 Falloff{1.0f};               ///< Falloff exponent.
    u32 _pad1[2]{};
};
static_assert(sizeof(PointLight) == 48);

/**
 * @brief Spot light parameters (position, direction, color, cone angles,
 * radius, intensity, and falloff).
 */
struct alignas(16) SpotLight {
    vec3 Position{0.0f, 0.0f, 0.0f};   ///< World-space position.
    f32 _pad0{0.0f};
    vec3 Direction{0.0f, 0.0f, -1.0f}; ///< Light direction.
    f32 _pad1{0.0f};
    vec3 Color{1.0f, 1.0f, 1.0f};      ///< Light color.
    f32 InnerCutoff{
        glm::cos(glm::radians(30.0f))}; ///< Cosine of the inner cone angle.
    f32 OuterCutoff{
        glm::cos(glm::radians(45.0f))}; ///< Cosine of the outer cone angle.
    f32 Intensity{2.0f};                ///< Light intensity.
    f32 Radius{15.0f};                  ///< Influence radius.
    f32 Falloff{1.0f};                  ///< Falloff exponent.
};
static_assert(sizeof(SpotLight) == 64);

/**
 * @brief Number of active lights of each type.
 */
struct LightCounts {
    u32 NumDirectionalLights{0}; ///< Active directional light count.
    u32 NumPointLights{0};       ///< Active point light count.
    u32 NumSpotLights{0};        ///< Active spot light count.
};

/**
 * @brief Parameters for sky rendering, including the sun position.
 */
struct SkySettings {
    mat4 InverseViewProjection;         ///< Inverse view-projection matrix.
    vec3 SunPosition{0.0f, 1.0f, 0.2f}; ///< Sun direction in the sky.
    f32 Time{0.0f};                     ///< Sky animation time.
    f32 SunIntensity{1.0f};             ///< Sun intensity multiplier.
};
} // namespace SnowEngine