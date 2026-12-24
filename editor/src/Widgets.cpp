#include "Widgets.hpp"
#include "Theme.hpp"

#include <cctype>

namespace UI {

void Tooltip(const char* text) {
    if (text && *text && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", text);
}

void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 c, float s, ImU32 col) {
    const float h = s * 0.5f;
    const float t = std::max(1.0f, s * 0.09f);
    auto P = [&](float x, float y) { return ImVec2(c.x + x * h, c.y + y * h); };

    switch (icon) {
    case Icon::Play:
        dl->AddTriangleFilled(P(-0.55f, -0.8f), P(-0.55f, 0.8f), P(0.85f, 0.0f), col);
        break;
    case Icon::Pause:
        dl->AddRectFilled(P(-0.6f, -0.75f), P(-0.15f, 0.75f), col);
        dl->AddRectFilled(P(0.15f, -0.75f), P(0.6f, 0.75f), col);
        break;
    case Icon::Step:
        dl->AddTriangleFilled(P(-0.8f, -0.7f), P(-0.8f, 0.7f), P(0.35f, 0.0f), col);
        dl->AddRectFilled(P(0.5f, -0.7f), P(0.8f, 0.7f), col);
        break;
    case Icon::Hand: {
        dl->AddRectFilled(P(-0.5f, -0.05f), P(0.5f, 0.85f), col, h * 0.25f);
        const float xs[4] = { -0.375f, -0.125f, 0.125f, 0.375f };
        const float tops[4] = { -0.55f, -0.85f, -0.85f, -0.6f };
        for (int i = 0; i < 4; ++i) dl->AddLine(P(xs[i], 0.0f), P(xs[i], tops[i]), col, t * 1.7f);
        dl->AddLine(P(-0.5f, 0.35f), P(-0.9f, -0.05f), col, t * 1.7f);
        break;
    }
    case Icon::Move:
        dl->AddLine(P(-1, 0), P(1, 0), col, t);
        dl->AddLine(P(0, -1), P(0, 1), col, t);
        dl->AddTriangleFilled(P(1, 0), P(0.55f, -0.32f), P(0.55f, 0.32f), col);
        dl->AddTriangleFilled(P(-1, 0), P(-0.55f, -0.32f), P(-0.55f, 0.32f), col);
        dl->AddTriangleFilled(P(0, -1), P(-0.32f, -0.55f), P(0.32f, -0.55f), col);
        dl->AddTriangleFilled(P(0, 1), P(-0.32f, 0.55f), P(0.32f, 0.55f), col);
        break;
    case Icon::Hitbox: {
        dl->AddRect(P(-0.7f, -0.7f), P(0.7f, 0.7f), col, 0.0f, 0, t);
        const float pts[4][2] = { {-0.7f, -0.7f}, {0.7f, -0.7f}, {0.7f, 0.7f}, {-0.7f, 0.7f} };
        for (auto& q : pts) dl->AddRectFilled(P(q[0] - 0.2f, q[1] - 0.2f), P(q[0] + 0.2f, q[1] + 0.2f), col);
        break;
    }
    case Icon::Folder:
        dl->AddRectFilled(P(-0.9f, -0.7f), P(-0.1f, -0.35f), col, h * 0.1f);
        dl->AddRectFilled(P(-0.9f, -0.45f), P(0.9f, 0.65f), col, h * 0.1f);
        break;
    case Icon::Image:
        dl->AddRect(P(-0.85f, -0.65f), P(0.85f, 0.65f), col, h * 0.1f, 0, t);
        dl->AddCircleFilled(P(-0.38f, -0.2f), h * 0.17f, col);
        dl->AddTriangleFilled(P(-0.7f, 0.5f), P(-0.1f, -0.1f), P(0.4f, 0.5f), col);
        dl->AddTriangleFilled(P(0.0f, 0.5f), P(0.4f, 0.0f), P(0.75f, 0.5f), col);
        break;
    case Icon::Audio: {
        dl->AddRectFilled(P(-0.85f, -0.25f), P(-0.4f, 0.25f), col);
        const ImVec2 cone[4] = { P(-0.4f, -0.25f), P(0.1f, -0.7f), P(0.1f, 0.7f), P(-0.4f, 0.25f) };
        dl->AddConvexPolyFilled(cone, 4, col);
        dl->PathArcTo(P(0.1f, 0.0f), h * 0.55f, -0.9f, 0.9f);
        dl->PathStroke(col, 0, t);
        break;
    }
    case Icon::Scene:
    case Icon::File:
        dl->AddRect(P(-0.65f, -0.85f), P(0.65f, 0.85f), col, h * 0.1f, 0, t);
        dl->AddLine(P(-0.35f, -0.2f), P(0.35f, -0.2f), col, t);
        dl->AddLine(P(-0.35f, 0.15f), P(0.35f, 0.15f), col, t);
        dl->AddLine(P(-0.35f, 0.5f), P(0.1f, 0.5f), col, t);
        break;
    case Icon::Entity: {
        ImVec2 hex[6];
        for (int i = 0; i < 6; ++i) {
            const float a = (-90.0f + 60.0f * static_cast<float>(i)) * 3.14159265f / 180.0f;
            hex[i] = P(std::cos(a) * 0.9f, std::sin(a) * 0.9f);
        }
        dl->AddPolyline(hex, 6, col, ImDrawFlags_Closed, t);
        dl->AddLine(c, hex[0], col, t);
        dl->AddLine(c, hex[2], col, t);
        dl->AddLine(c, hex[4], col, t);
        break;
    }
    case Icon::Search:
        dl->AddCircle(P(-0.15f, -0.15f), h * 0.55f, col, 0, t);
        dl->AddLine(P(0.25f, 0.25f), P(0.85f, 0.85f), col, t * 1.4f);
        break;
    case Icon::Plus:
        dl->AddLine(P(-0.7f, 0), P(0.7f, 0), col, t * 1.3f);
        dl->AddLine(P(0, -0.7f), P(0, 0.7f), col, t * 1.3f);
        break;
    case Icon::Close:
        dl->AddLine(P(-0.6f, -0.6f), P(0.6f, 0.6f), col, t * 1.3f);
        dl->AddLine(P(-0.6f, 0.6f), P(0.6f, -0.6f), col, t * 1.3f);
        break;
    case Icon::Info:
        dl->AddCircle(c, h * 0.85f, col, 0, t);
        dl->AddCircleFilled(P(0, -0.38f), t * 0.9f, col);
        dl->AddLine(P(0, -0.05f), P(0, 0.5f), col, t * 1.3f);
        break;
    case Icon::Warn:
        dl->AddTriangle(P(0, -0.85f), P(0.9f, 0.7f), P(-0.9f, 0.7f), col, t);
        dl->AddLine(P(0, -0.3f), P(0, 0.2f), col, t * 1.3f);
        dl->AddCircleFilled(P(0, 0.45f), t * 0.8f, col);
        break;
    case Icon::Error:
        dl->AddCircle(c, h * 0.85f, col, 0, t);
        dl->AddLine(P(-0.38f, -0.38f), P(0.38f, 0.38f), col, t);
        dl->AddLine(P(-0.38f, 0.38f), P(0.38f, -0.38f), col, t);
        break;
    case Icon::Anim:
        dl->AddRect(P(-0.85f, -0.6f), P(0.85f, 0.6f), col, h * 0.1f, 0, t);
        dl->AddLine(P(-0.3f, -0.6f), P(-0.3f, 0.6f), col, t);
        dl->AddLine(P(0.3f, -0.6f), P(0.3f, 0.6f), col, t);
        break;
    }
}

bool IconButton(const char* id, Icon icon, bool active, const char* tooltip, float size, ImU32 activeBg) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool hov = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImU32 bg = 0;
    if (active) bg = activeBg ? activeBg : Theme::U32(Theme::kButton);
    else if (held) bg = Theme::U32(Theme::kButtonDown);
    else if (hov) bg = Theme::U32(Theme::kHover);
    if (bg) dl->AddRectFilled(p, ImVec2(p.x + size, p.y + size), bg, Theme::S(3));

    const ImU32 fg = (active || hov) ? Theme::U32(0xFFFFFF) : Theme::U32(Theme::kText);
    DrawIcon(dl, icon, ImVec2(p.x + size * 0.5f, p.y + size * 0.5f), size * 0.52f, fg);
    Tooltip(tooltip);
    return pressed;
}

bool ListRow(const char* id, bool selected, float height, bool* hovered) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
    const bool pressed = ImGui::Selectable(id, selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, height));
    ImGui::PopStyleColor(3);
    const bool hov = ImGui::IsItemHovered();
    if (hovered) *hovered = hov;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), Theme::U32(Theme::kSelect));
    else if (hov) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), Theme::U32(Theme::kHover));
    return pressed;
}

void PropLabel(const char* label) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(Theme::S(104));
}

static void AxisLabel(const char* text, unsigned color) {
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::V4(color));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
}

bool Vec2Field(const char* label, float* x, float* y, float speed, const char* fmt) {
    bool changed = false;
    ImGui::PushID(label);
    PropLabel(label);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float axisW = ImGui::CalcTextSize("X").x + style.ItemInnerSpacing.x;
    const float fieldW = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x - 2.0f * axisW) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        if (i) ImGui::SameLine();
        AxisLabel(i == 0 ? "X" : "Y", i == 0 ? Theme::kAxisX : Theme::kAxisY);
        ImGui::SetNextItemWidth(fieldW);
        ImGui::PushID(i);
        changed |= ImGui::DragFloat("##v", i == 0 ? x : y, speed, 0.0f, 0.0f, fmt);
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

bool IntPairField(const char* label, int* a, int* b, const char* la, const char* lb, int minValue) {
    bool changed = false;
    ImGui::PushID(label);
    PropLabel(label);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float axisW = std::max(ImGui::CalcTextSize(la).x, ImGui::CalcTextSize(lb).x) + style.ItemInnerSpacing.x;
    const float fieldW = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x - 2.0f * axisW) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        if (i) ImGui::SameLine();
        AxisLabel(i == 0 ? la : lb, Theme::kTextDim);
        ImGui::SetNextItemWidth(fieldW);
        ImGui::PushID(i);
        changed |= ImGui::DragInt("##v", i == 0 ? a : b, 0.5f, minValue, 1 << 20, "%d");
        ImGui::PopID();
    }
    ImGui::PopID();
    if (changed) { *a = std::max(*a, minValue); *b = std::max(*b, minValue); }
    return changed;
}

bool ContainsNoCase(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
        [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
    return it != hay.end();
}

void DrawTextureFit(const Texture& tex, ImVec2 boxMin, ImVec2 boxSize) {
    if (!tex.IsValid() || tex.width <= 0 || tex.height <= 0) return;
    float s = std::min(boxSize.x / static_cast<float>(tex.width), boxSize.y / static_cast<float>(tex.height));
    if (s >= 1.0f) s = std::floor(s);
    const int dw = std::max(1, static_cast<int>(static_cast<float>(tex.width) * s));
    const int dh = std::max(1, static_cast<int>(static_cast<float>(tex.height) * s));
    const ImVec2 saved = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(ImVec2(std::floor(boxMin.x + (boxSize.x - static_cast<float>(dw)) * 0.5f),
                                     std::floor(boxMin.y + (boxSize.y - static_cast<float>(dh)) * 0.5f)));
    // Dear ImGui's SDL_Renderer backend treats an ImTextureID as an SDL_Texture*.
    ImGui::Image(reinterpret_cast<ImTextureID>(tex.handle), ImVec2(static_cast<float>(dw), static_cast<float>(dh)));
    ImGui::SetCursorScreenPos(saved);
}

} // namespace UI
