#include "Colors.h"

namespace SnowEditor::Colors {
void SetDarkColorTheme() {
    ImGuiStyle &style = ImGui::GetStyle();
    ImVec4 *colors = style.Colors;

    style.FrameRounding = 4.0f;
    style.GrabRounding = 2.0f;

    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 4.0f;

    style.TabRounding = 0.0f;

    style.ColorButtonPosition = ImGuiDir_Left;

    style.DockingSeparatorSize = 1.0f;

    colors[ImGuiCol_Text] = Colors::Text;
    colors[ImGuiCol_TextDisabled] = Colors::TextDisabled;
    colors[ImGuiCol_PopupBg] = Colors::Background1; // TODO: 240 alpha
    colors[ImGuiCol_Border] = Colors::Foreground4;
    colors[ImGuiCol_FrameBg] = Colors::Background3;
    colors[ImGuiCol_FrameBgHovered] = Colors::Background4;
    colors[ImGuiCol_FrameBgActive] = Colors::Background5;
    colors[ImGuiCol_TitleBg] = Colors::Background1;
    colors[ImGuiCol_TitleBgActive] = Colors::Background3;
    colors[ImGuiCol_TitleBgCollapsed] = Colors::Background1;
    colors[ImGuiCol_ScrollbarBg] = Colors::Transparent;
    colors[ImGuiCol_ScrollbarGrab] = Colors::Background3;
    colors[ImGuiCol_ScrollbarGrabHovered] = Colors::Background4;
    colors[ImGuiCol_ScrollbarGrabActive] = Colors::Background5;
    colors[ImGuiCol_CheckMark] = Colors::Foreground4;
    colors[ImGuiCol_CheckboxSelectedBg] = Colors::Background3;
    colors[ImGuiCol_SliderGrab] = Colors::Background5;
    colors[ImGuiCol_SliderGrabActive] = Colors::Background4;
    colors[ImGuiCol_Button] = Colors::Background3;
    colors[ImGuiCol_ButtonHovered] = Colors::Background4;
    colors[ImGuiCol_ButtonActive] = Colors::Background5;
    colors[ImGuiCol_Header] = Colors::Background2;
    colors[ImGuiCol_HeaderHovered] = Colors::Background3;
    colors[ImGuiCol_HeaderActive] = Colors::Background4;
    colors[ImGuiCol_ResizeGrip] = Colors::Transparent;
    colors[ImGuiCol_ResizeGripHovered] = Colors::Transparent;
    colors[ImGuiCol_ResizeGripActive] = Colors::Transparent;
    colors[ImGuiCol_InputTextCursor] = Colors::Text;
    colors[ImGuiCol_TabHovered] = Colors::Background4;
    colors[ImGuiCol_Tab] = Colors::Background2;
    colors[ImGuiCol_TabSelected] = Colors::Background3;
    colors[ImGuiCol_TabSelectedOverline] = Colors::Background4;
}
} // namespace SnowEditor::Colors