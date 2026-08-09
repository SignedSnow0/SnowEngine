#include "Controls.h"

#include "Colors.h"

namespace SnowEditor::Controls {
bool Vec3(const char *label, glm::vec3 &values, const glm::vec3 defaultValue,
          float speed, const float min, const float max,
          ImGuiSliderFlags flags) {
    bool changed = false;
    bool shiftHeld = ImGui::GetIO().KeyShift;
    float actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
    const char *format = "%.2f";
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();

    ImVec2 availableSize = ImGui::GetContentRegionAvail();
    ImVec2 buttonSize =
        ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    ImVec2 dragSize =
        ImVec2((availableSize.x - (buttonSize.x * 3.0f)) / 3.0f, buttonSize.y);

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Red);
    if (ImGui::Button("X", buttonSize)) {
        values.x = defaultValue.x;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##X", &values.x, actualSpeed, min, max, format,
                                flags);

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Green);
    if (ImGui::Button("Y", buttonSize)) {
        values.y = defaultValue.y;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##Y", &values.y, actualSpeed, min, max, format,
                                flags);

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Blue);
    if (ImGui::Button("Z", buttonSize)) {
        values.z = defaultValue.z;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##Z", &values.z, actualSpeed, min, max, format,
                                flags);

    ImGui::PopStyleVar(2);

    ImGui::PopID();

    return changed;
}
} // namespace SnowEditor::Controls