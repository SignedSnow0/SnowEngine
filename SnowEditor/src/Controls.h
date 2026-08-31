#pragma once

#include <SnowEngine.h>

namespace SnowEditor::Controls {
b8 Scalar(const char *label, f32 &value, const f32 defaultValue = 0.0f,
          f32 speed = 1.0f, const f32 min = -FLT_MAX, const f32 max = FLT_MAX,
          ImGuiSliderFlags flags = ImGuiSliderFlags_None,
          const char *format = "%.3f");
b8 Vec2(const char *label, vec2 &values, const vec2 defaultValue = vec2(0.0f),
        f32 speed = 1.0f, const f32 min = -FLT_MAX, const f32 max = FLT_MAX,
        ImGuiSliderFlags flags = ImGuiSliderFlags_None,
        const char *format = "%.3f");
b8 Vec3(const char *label, vec3 &values, const vec3 defaultValue = vec3(0.0f),
        f32 speed = 1.0f, const f32 min = -FLT_MAX, const f32 max = FLT_MAX,
        ImGuiSliderFlags flags = ImGuiSliderFlags_None,
        const char *format = "%.3f");
b8 Vec4(const char *label, vec4 &values, const vec4 defaultValue = vec4(0.0f),
        f32 speed = 1.0f, const f32 min = -FLT_MAX, const f32 max = FLT_MAX,
        ImGuiSliderFlags flags = ImGuiSliderFlags_None,
        const char *format = "%.3f");

b8 Color(const char *label, vec3 &values, const vec3 defaultValue = vec3(1.0f),
         ImGuiColorEditFlags flags = ImGuiColorEditFlags_None);
b8 Color(const char *label, vec4 &values, const vec4 defaultValue = vec4(1.0f),
         ImGuiColorEditFlags flags = ImGuiColorEditFlags_None);

b8 PointOnSphere(const char *label, vec3 &values, f32 defaultAzimuth = 0.0f,
                 f32 defaultPolar = 0.0f, f32 speed = 1.0f,
                 f32 minAzimuth = -180.0f, f32 maxAzimuth = 180.0f,
                 f32 minPolar = -90.0f, f32 maxPolar = 90.0f,
                 ImGuiSliderFlags flags = ImGuiSliderFlags_None,
                 const char *format = "%.3f");

b8 VerticalIconButton(const char *label, const char *iconText, ImVec2 size,
                      ImVec2 iconSize, ImFont *iconFont = nullptr);
b8 VerticalIconButton(const char *label, ImTextureID iconTexId, ImVec2 size,
                      ImVec2 iconSize);
} // namespace SnowEditor::Controls