#pragma once

#include <SnowEngine.h>

namespace SnowEditor::Controls {
bool Scalar(const char *label, float &value, const float defaultValue = 0.0f,
            float speed = 1.0f, const float min = -FLT_MAX,
            const float max = FLT_MAX,
            ImGuiSliderFlags flags = ImGuiSliderFlags_None,
            const char *format = "%.3f");
bool Vec2(const char *label, glm::vec2 &values,
          const glm::vec2 defaultValue = glm::vec2(0.0f), float speed = 1.0f,
          const float min = -FLT_MAX, const float max = FLT_MAX,
          ImGuiSliderFlags flags = ImGuiSliderFlags_None,
          const char *format = "%.3f");
bool Vec3(const char *label, glm::vec3 &values,
          const glm::vec3 defaultValue = glm::vec3(0.0f), float speed = 1.0f,
          const float min = -FLT_MAX, const float max = FLT_MAX,
          ImGuiSliderFlags flags = ImGuiSliderFlags_None,
          const char *format = "%.3f");
bool Vec4(const char *label, glm::vec4 &values,
          const glm::vec4 defaultValue = glm::vec4(0.0f), float speed = 1.0f,
          const float min = -FLT_MAX, const float max = FLT_MAX,
          ImGuiSliderFlags flags = ImGuiSliderFlags_None,
          const char *format = "%.3f");

bool VerticalIconButton(const char *label, const char *icon_text, ImVec2 size,
                        ImVec2 icon_size, ImFont *icon_font = nullptr);
bool VerticalIconButton(const char *label, ImTextureID icon_tex_id, ImVec2 size,
                        ImVec2 icon_size);
} // namespace SnowEditor::Controls