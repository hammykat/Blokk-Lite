#include "../Console.hpp"
#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

namespace {

class ConsolePanel final : public Panel {
public:
    ConsolePanel() : Panel("Console") {}

    void Draw(EditorState&) override {
        if (!open) return;
        if (!ImGui::Begin(m_title, &open)) { ImGui::End(); return; }
        Console& console = Console::Get();

        if (ImGui::Button("Clear")) console.Clear();
        ImGui::SameLine();
        Toggle("Info", Icon::Info, LogLevel::Info, console, Theme::kTextDim);
        ImGui::SameLine();
        Toggle("Warnings", Icon::Warn, LogLevel::Warn, console, Theme::kWarn);
        ImGui::SameLine();
        Toggle("Errors", Icon::Error, LogLevel::Error, console, Theme::kError);
        ImGui::SameLine();
        ImGui::Checkbox("Auto-scroll", &m_autoScroll);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::V4(Theme::kPanelDark));
        ImGui::BeginChild("##log", ImVec2(0, 0), ImGuiChildFlags_None);
        ImGui::PopStyleColor();

        std::vector<const LogEntry*> rows;
        for (const LogEntry& e : console.Entries())
            if (m_show[static_cast<int>(e.level)]) rows.push_back(&e);

        const float rowH = ImGui::GetFrameHeight();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(rows.size()), rowH);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const LogEntry& e = *rows[static_cast<size_t>(i)];
                ImGui::PushID(i);
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                if (i % 2 == 1) ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w, p.y + rowH), Theme::U32(0xFFFFFF, 6));
                ImGui::InvisibleButton("##row", ImVec2(std::max(w, 1.0f), rowH));
                if (ImGui::BeginPopupContextItem("##ctx")) {
                    if (ImGui::MenuItem("Copy")) ImGui::SetClipboardText(e.text.c_str());
                    ImGui::EndPopup();
                }
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const unsigned color = e.level == LogLevel::Error ? Theme::kError : e.level == LogLevel::Warn ? Theme::kWarn : Theme::kTextDim;
                const Icon icon = e.level == LogLevel::Error ? Icon::Error : e.level == LogLevel::Warn ? Icon::Warn : Icon::Info;
                UI::DrawIcon(dl, icon, ImVec2(p.x + Theme::S(14), p.y + rowH * 0.5f), Theme::S(12), Theme::U32(color));
                dl->AddText(ImVec2(p.x + Theme::S(28), p.y + (rowH - ImGui::GetFontSize()) * 0.5f), Theme::U32(Theme::kTextDim), e.time.c_str());
                dl->AddText(ImVec2(p.x + Theme::S(94), p.y + (rowH - ImGui::GetFontSize()) * 0.5f), Theme::U32(Theme::kText), e.text.c_str());
                ImGui::PopID();
            }
        }
        if (m_autoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - rowH * 2.0f && rows.size() != m_lastCount)
            ImGui::SetScrollHereY(1.0f);
        m_lastCount = rows.size();
        ImGui::EndChild();
        ImGui::End();
    }

private:
    void Toggle(const char* label, Icon icon, LogLevel level, const Console& console, unsigned color) {
        const int idx = static_cast<int>(level);
        const std::string text = std::format("{} {}", console.Count(level), label);
        ImGui::PushID(label);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float h = ImGui::GetFrameHeight();
        const float w = h + ImGui::CalcTextSize(text.c_str()).x + Theme::S(10);
        if (ImGui::InvisibleButton("##t", ImVec2(w, h))) m_show[idx] = !m_show[idx];
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (m_show[idx]) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Theme::U32(Theme::kButton), Theme::S(2));
        else if (ImGui::IsItemHovered()) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Theme::U32(Theme::kHover), Theme::S(2));
        UI::DrawIcon(dl, icon, ImVec2(p.x + h * 0.6f, p.y + h * 0.5f), Theme::S(12), Theme::U32(m_show[idx] ? color : Theme::kTextDim));
        dl->AddText(ImVec2(p.x + h, p.y + (h - ImGui::GetFontSize()) * 0.5f), Theme::U32(m_show[idx] ? Theme::kText : Theme::kTextDim), text.c_str());
        ImGui::PopID();
    }

    bool m_show[3] = { true, true, true };
    bool m_autoScroll = true;
    size_t m_lastCount = 0;
};

} // namespace

std::unique_ptr<Panel> MakeConsolePanel() { return std::make_unique<ConsolePanel>(); }
