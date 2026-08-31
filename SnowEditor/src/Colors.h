#pragma once

#include <imgui.h>

namespace SnowEditor::Colors {
void SetDarkColorTheme();

constexpr ImVec4 Background1 =
    ImVec4(31.0f / 255.0f, 31.0f / 255.0f, 33.0f / 255.0f, 1.0f);
constexpr ImVec4 Background2 =
    ImVec4(36.0f / 255.0f, 37.0f / 255.0f, 40.0f / 255.0f, 1.0f);
constexpr ImVec4 Background3 =
    ImVec4(43.0f / 255.0f, 44.0f / 255.0f, 47.0f / 255.0f, 1.0f);
constexpr ImVec4 Background4 =
    ImVec4(48.0f / 255.0f, 49.0f / 255.0f, 52.0f / 255.0f, 1.0f);
constexpr ImVec4 Background5 =
    ImVec4(61.0f / 255.0f, 63.0f / 255.0f, 67.0f / 255.0f, 1.0f);

constexpr ImVec4 Foreground1 =
    ImVec4(248.0f / 255.0f, 248.0f / 255.0f, 248.0f / 255.0f, 1.0f);
constexpr ImVec4 Foreground2 =
    ImVec4(240.0f / 255.0f, 241.0f / 255.0f, 242.0f / 255.0f, 1.0f);
constexpr ImVec4 Foreground3 =
    ImVec4(221.0f / 255.0f, 222.0f / 255.0f, 225.0f / 255.0f, 1.0f);
constexpr ImVec4 Foreground4 =
    ImVec4(140.0f / 255.0f, 143.0f / 255.0f, 151.0f / 255.0f, 1.0f);

constexpr ImVec4 Transparent = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

constexpr ImVec4 Text = Foreground1;
constexpr ImVec4 TextDisabled = Foreground4;

constexpr ImVec4 Red =
    ImVec4(241.0f / 255.0f, 91.0f / 255.0f, 80.0f / 255.0f, 1.0f);
constexpr ImVec4 Green =
    ImVec4(42.0f / 255.0f, 187.0f / 255.0f, 127.0f / 255.0f, 1.0f);
constexpr ImVec4 Blue =
    ImVec4(70.0f / 255.0f, 136.0f / 255.0f, 236.0f / 255.0f, 1.0f);
constexpr ImVec4 Orange =
    ImVec4(246.0f / 255.0f, 137.0f / 255.0f, 9.0f / 255.0f, 1.0f);
constexpr ImVec4 Yellow =
    ImVec4(207.0f / 255.0f, 159.0f / 255.0f, 2.0f / 255.0f, 1.0f);
constexpr ImVec4 Purple =
    ImVec4(191.0f / 255.0f, 99.0f / 255.0f, 243.0f / 255.0f, 1.0f);
constexpr ImVec4 Cyan =
    ImVec4(0.0f / 255.0f, 255.0f / 255.0f, 255.0f / 255.0f, 1.0f);
constexpr ImVec4 Teal =
    ImVec4(66.0f / 255.0f, 178.0f / 255.0f, 215.0f / 255.0f, 1.0f);
constexpr ImVec4 Lime =
    ImVec4(130.0f / 255.0f, 181.0f / 255.0f, 54.0f / 255.0f, 1.0f);
constexpr ImVec4 Magenta =
    ImVec4(218.0f / 255.0f, 98.0f / 255.0f, 172.0f / 255.0f, 1.0f);
} // namespace SnowEditor::Colors