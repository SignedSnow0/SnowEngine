#pragma once

#include <SnowEngine.h>

namespace SnowEditor::Controls {
bool Vec3(const char *label, glm::vec3 &values,
          const glm::vec3 defaultValue = glm::vec3(0.0f), float speed = 1.0f,
          const float min = -FLT_MAX, const float max = FLT_MAX,
          ImGuiSliderFlags flags = ImGuiSliderFlags_None);
}