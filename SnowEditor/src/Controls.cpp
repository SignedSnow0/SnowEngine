#include "Controls.h"

#include "Colors.h"

#include <imgui_internal.h>

namespace SnowEditor::Controls {
bool Scalar(const char *label, float &value, const float defaultValue,
            float speed, const float min, const float max,
            ImGuiSliderFlags flags, const char *format) {
    bool changed = false;
    bool shiftHeld = ImGui::GetIO().KeyShift;
    float actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();

    ImVec2 availableSize = ImGui::GetContentRegionAvail();
    ImVec2 buttonSize =
        ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    ImVec2 dragSize =
        ImVec2((availableSize.x - (buttonSize.x * 1.0f)) / 1.0f, buttonSize.y);

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Red);
    if (ImGui::Button("X", buttonSize)) {
        value = defaultValue;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |=
        ImGui::DragFloat("##X", &value, actualSpeed, min, max, format, flags);

    ImGui::PopStyleVar(2);

    ImGui::PopID();

    return changed;
}

bool Vec2(const char *label, glm::vec2 &values, const glm::vec2 defaultValue,
          float speed, const float min, const float max, ImGuiSliderFlags flags,
          const char *format) {
    bool changed = false;
    bool shiftHeld = ImGui::GetIO().KeyShift;
    float actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();

    ImVec2 availableSize = ImGui::GetContentRegionAvail();
    ImVec2 buttonSize =
        ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    ImVec2 dragSize =
        ImVec2((availableSize.x - (buttonSize.x * 2.0f)) / 2.0f, buttonSize.y);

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

    ImGui::PopStyleVar(2);

    ImGui::PopID();

    return changed;
}

bool Vec3(const char *label, glm::vec3 &values, const glm::vec3 defaultValue,
          float speed, const float min, const float max, ImGuiSliderFlags flags,
          const char *format) {
    bool changed = false;
    bool shiftHeld = ImGui::GetIO().KeyShift;
    float actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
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

bool Vec4(const char *label, glm::vec4 &values, const glm::vec4 defaultValue,
          float speed, const float min, const float max, ImGuiSliderFlags flags,
          const char *format) {
    bool changed = false;
    bool shiftHeld = ImGui::GetIO().KeyShift;
    float actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();

    ImVec2 availableSize = ImGui::GetContentRegionAvail();
    ImVec2 buttonSize =
        ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    ImVec2 dragSize =
        ImVec2((availableSize.x - (buttonSize.x * 4.0f)) / 4.0f, buttonSize.y);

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

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Yellow);
    if (ImGui::Button("W", buttonSize)) {
        values.w = defaultValue.w;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##W", &values.w, actualSpeed, min, max, format,
                                flags);

    ImGui::PopStyleVar(2);

    ImGui::PopID();

    return changed;
}

bool VerticalIconButton(const char *label, const char *icon_text, ImVec2 size,
                        ImVec2 icon_size, ImFont *icon_font) {
    ImGui::PushID(label);

    ImGui::BeginGroup();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##btn", size);

    bool is_hovered = ImGui::IsItemHovered();
    bool is_active = ImGui::IsItemActive();

    ImU32 bg_col = ImGui::GetColorU32(is_active    ? ImGuiCol_ButtonActive
                                      : is_hovered ? ImGuiCol_ButtonHovered
                                                   : ImGuiCol_Button);

    ImDrawList *draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                             bg_col, ImGui::GetStyle().FrameRounding);

    ImFont *font = icon_font ? icon_font : ImGui::GetFont();
    float base_font_size = ImGui::GetFontSize();
    float font_scale =
        (base_font_size > 0.0f) ? (icon_size.y / base_font_size) : 1.0f;

    ImVec2 label_size = ImGui::CalcTextSize(label);

    const float spacing = 4.0f;
    float total_content_height = icon_size.y + spacing + label_size.y;
    float start_y = pos.y + (size.y - total_content_height) * 0.5f;

    ImVec2 icon_pos = ImVec2(pos.x + (size.x - icon_size.x) * 0.5f, start_y);
    ImGui::SetCursorScreenPos(icon_pos);

    if (icon_font)
        ImGui::PushFont(icon_font);
    ImGui::SetWindowFontScale(font_scale);

    ImGui::TextUnformatted(icon_text);

    ImGui::SetWindowFontScale(1.0f);
    if (icon_font)
        ImGui::PopFont();

    ImVec2 label_pos = ImVec2(pos.x + (size.x - label_size.x) * 0.5f,
                              start_y + icon_size.y + spacing);
    ImGui::SetCursorScreenPos(label_pos);
    ImGui::TextUnformatted(label);

    ImGui::EndGroup();
    ImGui::PopID();

    return pressed;
}

bool VerticalIconButton(const char *label, ImTextureID icon_tex_id, ImVec2 size,
                        ImVec2 icon_size) {
    ImGui::PushID(label);

    ImGui::BeginGroup();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##btn", size);

    bool is_hovered = ImGui::IsItemHovered();
    bool is_active = ImGui::IsItemActive();

    ImU32 col = ImGui::GetColorU32(is_active    ? ImGuiCol_ButtonActive
                                   : is_hovered ? ImGuiCol_ButtonHovered
                                                : ImGuiCol_Button);

    ImDrawList *draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), col,
                             ImGui::GetStyle().FrameRounding);

    float padding_x = (size.x - icon_size.x) * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(pos.x + padding_x, pos.y + 8.0f));
    ImGui::Image(icon_tex_id, icon_size);

    ImVec2 text_size = ImGui::CalcTextSize(label);
    ImGui::SetCursorScreenPos(ImVec2(pos.x + (size.x - text_size.x) * 0.5f,
                                     pos.y + icon_size.y + 12.0f));
    ImGui::TextUnformatted(label);

    ImGui::EndGroup();
    ImGui::PopID();

    return pressed;
}
} // namespace SnowEditor::Controls