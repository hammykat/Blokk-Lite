#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

#include <imgui_stdlib.h>

namespace {

class HierarchyPanel final : public Panel {
public:
    HierarchyPanel() : Panel("Hierarchy") {}

    void Draw(EditorState& st) override {
        if (!open) return;
        if (!ImGui::Begin(m_title, &open)) { ImGui::End(); return; }

        const bool editable = st.IsEditable();
        const float rowH = ImGui::GetFrameHeight();

        // Search + create
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - rowH - ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##search", "Search", &m_filter);
        ImGui::SameLine();
        ImGui::BeginDisabled(!editable);
        if (UI::IconButton("##create", Icon::Plus, false, "Create Entity", rowH)) st.CreateEntity(st.viewCenter);
        ImGui::EndDisabled();

        // Scene header
        {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            UI::DrawIcon(dl, Icon::Scene, ImVec2(p.x + Theme::S(8), p.y + rowH * 0.5f), Theme::S(13), Theme::U32(Theme::kTextDim));
            const std::string title = st.scene.name + (st.scene.dirty ? "*" : "");
            dl->AddText(ImVec2(p.x + Theme::S(22), p.y + (rowH - ImGui::GetFontSize()) * 0.5f), Theme::U32(Theme::kTextDim), title.c_str());
            ImGui::Dummy(ImVec2(0, rowH));
        }

        ImGui::BeginChild("##entities", ImVec2(0, 0), ImGuiChildFlags_None);

        enum class Action { None, Delete, Duplicate } action = Action::None;
        EntityId actionId = 0;

        if (editable && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && st.selected && ImGui::IsKeyPressed(ImGuiKey_F2, false))
            BeginRename(st, st.selected);

        for (Entity& e : st.scene.entities) {
            if (!UI::ContainsNoCase(e.name, m_filter)) continue;
            ImGui::PushID(static_cast<int>(e.id));
            const ImVec2 p = ImGui::GetCursorScreenPos();

            if (m_renaming == e.id) {
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (m_focusRename) { ImGui::SetKeyboardFocusHere(); m_focusRename = false; }
                const bool enter = ImGui::InputText("##rename", &m_renameBuf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                const bool cancel = ImGui::IsKeyPressed(ImGuiKey_Escape);
                const bool commit = enter || (!cancel && ImGui::IsItemDeactivated());
                if (commit && !m_renameBuf.empty() && m_renameBuf != e.name) {
                    e.name = m_renameBuf;
                    st.MarkEdited("Rename Entity");
                }
                if (commit || cancel) m_renaming = 0;
            } else {
                bool hovered = false;
                if (UI::ListRow("##row", e.id == st.selected, rowH, &hovered)) st.selected = e.id;
                if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) st.frameRequest = e.id;
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) st.selected = e.id;

                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImU32 col = e.active ? Theme::U32(Theme::kText) : Theme::U32(Theme::kTextDim);
                UI::DrawIcon(dl, Icon::Entity, ImVec2(p.x + Theme::S(14), p.y + rowH * 0.5f), Theme::S(12), col);
                dl->AddText(ImVec2(p.x + Theme::S(28), p.y + (rowH - ImGui::GetFontSize()) * 0.5f), col, e.name.c_str());

                if (ImGui::BeginPopupContextItem("##ctx")) {
                    ImGui::BeginDisabled(!editable);
                    if (ImGui::MenuItem("Rename", "F2")) BeginRename(st, e.id);
                    if (ImGui::MenuItem("Duplicate", "Ctrl+D")) { action = Action::Duplicate; actionId = e.id; }
                    ImGui::Separator();
                    if (ImGui::MenuItem("Delete", "Del")) { action = Action::Delete; actionId = e.id; }
                    ImGui::EndDisabled();
                    ImGui::EndPopup();
                }
            }
            ImGui::PopID();
        }

        // Empty space: click to deselect, right-click to create
        ImVec2 rest = ImGui::GetContentRegionAvail();
        rest.x = std::max(rest.x, 1.0f);
        rest.y = std::max(rest.y, 1.0f);
        ImGui::InvisibleButton("##blank", rest);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) st.selected = 0;
        if (ImGui::BeginPopupContextItem("##blankctx")) {
            ImGui::BeginDisabled(!editable);
            if (ImGui::MenuItem("Create Entity")) st.CreateEntity(st.viewCenter);
            ImGui::EndDisabled();
            ImGui::EndPopup();
        }
        ImGui::EndChild();

        if (action == Action::Delete) st.DeleteEntity(actionId);
        if (action == Action::Duplicate) st.DuplicateEntity(actionId);

        ImGui::End();
    }

private:
    void BeginRename(EditorState& st, EntityId id) {
        if (const Entity* e = st.scene.Find(id)) {
            m_renaming = id;
            m_renameBuf = e->name;
            m_focusRename = true;
        }
    }

    std::string m_filter;
    std::string m_renameBuf;
    EntityId m_renaming = 0;
    bool m_focusRename = false;
};

} // namespace

std::unique_ptr<Panel> MakeHierarchyPanel() { return std::make_unique<HierarchyPanel>(); }
