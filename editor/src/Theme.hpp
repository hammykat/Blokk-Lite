#pragma once
#include "Common.hpp"

// Unity-style dark theme. One place for every color and metric.
namespace Theme {

// Palette, 0xRRGGBB
inline constexpr unsigned kMenuBar = 0x1F1F1F;
inline constexpr unsigned kToolbar = 0x282828;
inline constexpr unsigned kBase = 0x232323;      // dock background, tab strip
inline constexpr unsigned kPanel = 0x383838;     // panel bodies
inline constexpr unsigned kPanelDark = 0x2B2B2B; // wells, lists
inline constexpr unsigned kInput = 0x2A2A2A;
inline constexpr unsigned kButton = 0x585858;
inline constexpr unsigned kButtonHot = 0x676767;
inline constexpr unsigned kButtonDown = 0x464646;
inline constexpr unsigned kHover = 0x444444;
inline constexpr unsigned kBorder = 0x1A1A1A;
inline constexpr unsigned kText = 0xD2D2D2;
inline constexpr unsigned kTextDim = 0x8C8C8C;
inline constexpr unsigned kSelect = 0x2C5D87;
inline constexpr unsigned kAccent = 0x4C9AFF;
inline constexpr unsigned kWarn = 0xE0A030;
inline constexpr unsigned kError = 0xD65050;
inline constexpr unsigned kAxisX = 0xE05A5A;
inline constexpr unsigned kAxisY = 0x6CC24A;
inline constexpr unsigned kHitbox = 0x7BD36B;
inline constexpr unsigned kHot = 0xFFD24A;       // hovered / active gizmo
inline constexpr unsigned kSceneBg = 0x3C3C3C;
inline constexpr unsigned kPlayTint = 0x24384F;

float Scale(); // DPI scale
inline float S(float v) { return v * Scale(); }

constexpr ImU32 U32(unsigned rgb, unsigned a = 255) {
    return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a);
}
inline ImVec4 V4(unsigned rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, a);
}
inline Color Rl(unsigned rgb, unsigned char a = 255) {
    return Color{ static_cast<unsigned char>((rgb >> 16) & 255), static_cast<unsigned char>((rgb >> 8) & 255),
                  static_cast<unsigned char>(rgb & 255), a };
}

// Call between rlImGuiBeginInitImGui() and rlImGuiEndInitImGui().
void LoadFonts();
// Call after rlImGuiEndInitImGui().
void ApplyStyle();

} // namespace Theme
