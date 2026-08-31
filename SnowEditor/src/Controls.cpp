#include "Controls.h"

#include "Colors.h"

#include <imgui_internal.h>

namespace SnowEditor::Controls {
b8 Scalar(const char *label, f32 &value, const f32 defaultValue, f32 speed,
          const f32 min, const f32 max, ImGuiSliderFlags flags,
          const char *format) {
    b8 changed = false;
    b8 shiftHeld = ImGui::GetIO().KeyShift;
    f32 actualSpeed = speed;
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

b8 Vec2(const char *label, vec2 &values, const vec2 defaultValue, f32 speed,
        const f32 min, const f32 max, ImGuiSliderFlags flags,
        const char *format) {
    b8 changed = false;
    b8 shiftHeld = ImGui::GetIO().KeyShift;
    f32 actualSpeed = speed;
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

b8 Vec3(const char *label, vec3 &values, const vec3 defaultValue, f32 speed,
        const f32 min, const f32 max, ImGuiSliderFlags flags,
        const char *format) {
    b8 changed = false;
    b8 shiftHeld = ImGui::GetIO().KeyShift;
    f32 actualSpeed = speed;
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

b8 Vec4(const char *label, vec4 &values, const vec4 defaultValue, f32 speed,
        const f32 min, const f32 max, ImGuiSliderFlags flags,
        const char *format) {
    b8 changed = false;
    b8 shiftHeld = ImGui::GetIO().KeyShift;
    f32 actualSpeed = speed;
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

b8 Color(const char *label, vec3 &values, const vec3 defaultValue,
         ImGuiColorEditFlags flags) {
    b8 changed = false;
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();
    changed |= ImGui::ColorEdit3("", &values.r,
                                 flags | ImGuiColorEditFlags_NoInputs |
                                     ImGuiColorEditFlags_NoLabel);
    ImGui::SameLine();
    changed |= Vec3("", values, defaultValue, 0.01f, 0.0f, 1.0f,
                    ImGuiSliderFlags_None, "%.3f");

    ImGui::PopID();

    return changed;
}

b8 Color(const char *label, vec4 &values, const vec4 defaultValue,
         ImGuiColorEditFlags flags) {
    b8 changed = false;
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();
    changed |= ImGui::ColorEdit4("", &values.r,
                                 flags | ImGuiColorEditFlags_NoInputs |
                                     ImGuiColorEditFlags_NoLabel);
    ImGui::SameLine();
    changed |= Vec4("", values, defaultValue, 0.01f, 0.0f, 1.0f,
                    ImGuiSliderFlags_None, "%.3f");

    ImGui::PopID();

    return changed;
}

b8 PointOnSphere(const char *label, vec3 &values, f32 defaultAzimuth,
                 f32 defaultPolar, f32 speed, f32 minAzimuth, f32 maxAzimuth,
                 f32 minPolar, f32 maxPolar, ImGuiSliderFlags flags,
                 const char *format) {
    b8 changed = false;
    b8 shiftHeld = ImGui::GetIO().KeyShift;
    f32 actualSpeed = speed;
    if (shiftHeld) {
        actualSpeed *= 0.1f;
    }
    ImGui::PushID(label);

    ImGui::Text("%s", label);
    ImGui::SameLine();
    f32 azimuth = glm::degrees(glm::atan(values.z, values.x));
    f32 polar = glm::degrees(glm::acos(values.y));

    ImVec2 availableSize = ImGui::GetContentRegionAvail();
    ImVec2 buttonSize =
        ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    ImVec2 dragSize =
        ImVec2((availableSize.x - (buttonSize.x * 2.0f)) / 2.0f, buttonSize.y);

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);

    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Red);
    if (ImGui::Button("X", buttonSize)) {
        azimuth = defaultAzimuth;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##X", &azimuth, actualSpeed, minAzimuth,
                                maxAzimuth, format, flags);

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Green);
    if (ImGui::Button("Y", buttonSize)) {
        polar = defaultPolar;
        changed = true;
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(dragSize.x);
    changed |= ImGui::DragFloat("##Y", &polar, actualSpeed, minPolar, maxPolar,
                                format, flags);

    ImGui::PopStyleVar(2);

    if (changed) {
        f32 azimuthRad = glm::radians(azimuth);
        f32 polarRad = glm::radians(polar);

        values.x = glm::sin(polarRad) * glm::cos(azimuthRad);
        values.y = glm::cos(polarRad);
        values.z = glm::sin(polarRad) * glm::sin(azimuthRad);

        values = glm::normalize(values);
    }

    ImGui::PopID();

    return changed;
}

b8 VerticalIconButton(const char *label, const char *iconText, ImVec2 size,
                      ImVec2 iconSize, ImFont *iconFont) {
    ImGui::PushID(label);

    ImGui::BeginGroup();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    b8 pressed = ImGui::InvisibleButton("##btn", size);

    b8 isHovered = ImGui::IsItemHovered();
    b8 isActive = ImGui::IsItemActive();

    ImU32 bgColor = ImGui::GetColorU32(isActive    ? ImGuiCol_ButtonActive
                                       : isHovered ? ImGuiCol_ButtonHovered
                                                   : ImGuiCol_Button);

    ImDrawList *drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                            bgColor, ImGui::GetStyle().FrameRounding);

    ImFont *font = iconFont ? iconFont : ImGui::GetFont();
    f32 baseFontSize = ImGui::GetFontSize();
    f32 fontScale = (baseFontSize > 0.0f) ? (iconSize.y / baseFontSize) : 1.0f;

    ImVec2 labelSize = ImGui::CalcTextSize(label);

    const f32 spacing = 4.0f;
    f32 totalContentHeight = iconSize.y + spacing + labelSize.y;
    f32 startY = pos.y + (size.y - totalContentHeight) * 0.5f;

    ImVec2 iconPos = ImVec2(pos.x + (size.x - iconSize.x) * 0.5f, startY);
    ImGui::SetCursorScreenPos(iconPos);

    if (iconFont)
        ImGui::PushFont(iconFont);
    ImGui::SetWindowFontScale(fontScale);

    ImGui::TextUnformatted(iconText);

    ImGui::SetWindowFontScale(1.0f);
    if (iconFont)
        ImGui::PopFont();

    ImVec2 labelPos = ImVec2(pos.x + (size.x - labelSize.x) * 0.5f,
                             startY + iconSize.y + spacing);
    ImGui::SetCursorScreenPos(labelPos);
    ImGui::TextUnformatted(label);

    ImGui::EndGroup();
    ImGui::PopID();

    return pressed;
}

b8 VerticalIconButton(const char *label, ImTextureID iconTextId, ImVec2 size,
                      ImVec2 iconSize) {
    ImGui::PushID(label);

    ImGui::BeginGroup();

    ImVec2 pos = ImGui::GetCursorScreenPos();
    b8 pressed = ImGui::InvisibleButton("##btn", size);

    b8 isHovered = ImGui::IsItemHovered();
    b8 isActive = ImGui::IsItemActive();

    ImU32 col = ImGui::GetColorU32(isActive    ? ImGuiCol_ButtonActive
                                   : isHovered ? ImGuiCol_ButtonHovered
                                               : ImGuiCol_Button);

    ImDrawList *drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), col,
                            ImGui::GetStyle().FrameRounding);

    f32 paddingX = (size.x - iconSize.x) * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(pos.x + paddingX, pos.y + 8.0f));
    ImGui::Image(iconTextId, iconSize);

    ImVec2 textSize = ImGui::CalcTextSize(label);
    ImGui::SetCursorScreenPos(ImVec2(pos.x + (size.x - textSize.x) * 0.5f,
                                     pos.y + iconSize.y + 12.0f));
    ImGui::TextUnformatted(label);

    ImGui::EndGroup();
    ImGui::PopID();

    return pressed;
}
} // namespace SnowEditor::Controls