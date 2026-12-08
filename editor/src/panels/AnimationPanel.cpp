#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

#include <imgui_stdlib.h>
#include <rlImGui.h>

namespace {

// Animations are named lists of image frames (the engine's CreateAnimation). Drag images in from the Project panel.
class AnimationPanel final : public Panel {
public:
    AnimationPanel() : Panel("Animations") {}

    void Draw(EditorState& st) override {
        if (!open) return;
        if (!ImGui::Begin(m_title, &open)) { ImGui::End(); return; }

        const float listW = Theme::S(190);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::V4(Theme::kPanelDark));
        ImGui::BeginChild("##animlist", ImVec2(listW, 0), ImGuiChildFlags_None);
        ImGui::PopStyleColor();
        DrawList(st);
        ImGui::EndChild();

        ImGui::SameLine();
        ImGui::BeginChild("##animdetail", ImVec2(0, 0), ImGuiChildFlags_None);
        DrawDetail(st);
        ImGui::EndChild();
        ImGui::End();
    }

private:
    void DrawList(EditorState& st) {
        if (ImGui::Button("New Animation", ImVec2(-FLT_MIN, 0))) {
            m_selected = st.CreateAnimation("Animation").name;
        }
        const float rowH = ImGui::GetFrameHeight();
        std::string toDelete;
        for (const AnimationAsset& a : st.project.animations) {
            ImGui::PushID(a.name.c_str());
            const ImVec2 p = ImGui::GetCursorScreenPos();
            if (UI::ListRow("##row", a.name == m_selected, rowH)) m_selected = a.name;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            UI::DrawIcon(dl, Icon::Anim, ImVec2(p.x + Theme::S(14), p.y + rowH * 0.5f), Theme::S(13), Theme::U32(Theme::kText));
            const std::string label = std::format("{}  ({})", a.name, a.frames.size());
            dl->AddText(ImVec2(p.x + Theme::S(28), p.y + (rowH - ImGui::GetFontSize()) * 0.5f), Theme::U32(Theme::kText), label.c_str());
            if (ImGui::BeginPopupContextItem("##ctx")) {
                if (ImGui::MenuItem("Delete")) toDelete = a.name;
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        if (!toDelete.empty()) {
            st.DeleteAnimation(toDelete);
            if (m_selected == toDelete) m_selected.clear();
        }
    }

    void DrawDetail(EditorState& st) {
        AnimationAsset* anim = st.FindAnimation(m_selected);
        if (!anim) {
            ImGui::TextDisabled("Select an animation, or create one and drag images from the Project panel into it.");
            return;
        }

        // Rename
        if (m_nameFor != anim->name) { m_nameBuf = anim->name; m_nameFor = anim->name; }
        ImGui::SetNextItemWidth(Theme::S(220));
        const bool enter = ImGui::InputText("##name", &m_nameBuf, ImGuiInputTextFlags_EnterReturnsTrue);
        if (enter || ImGui::IsItemDeactivatedAfterEdit()) {
            const std::string from = anim->name;
            if (st.RenameAnimation(from, m_nameBuf)) { m_selected = m_nameBuf; m_nameFor = m_nameBuf; }
            else m_nameBuf = from;
            anim = st.FindAnimation(m_selected);
            if (!anim) return;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%zu frame(s)", anim->frames.size());

        const float box = Theme::S(72);
        int remove = -1, moveLeft = -1;
        for (size_t i = 0; i < anim->frames.size(); ++i) {
            if (i) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##frame", ImVec2(box, box + ImGui::GetTextLineHeight() + Theme::S(4)));
            const bool hov = ImGui::IsItemHovered();
            if (ImGui::BeginPopupContextItem("##ctx")) {
                if (ImGui::MenuItem("Move Left", nullptr, false, i > 0)) moveLeft = static_cast<int>(i);
                if (ImGui::MenuItem("Remove Frame")) remove = static_cast<int>(i);
                ImGui::EndPopup();
            }
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p, ImVec2(p.x + box, p.y + box), hov ? Theme::U32(Theme::kHover) : Theme::U32(Theme::kInput), Theme::S(2));
            if (const Texture2D* t = st.assets.GetTexture(anim->frames[i])) UI::DrawTextureFit(*t, ImVec2(p.x + 4, p.y + 4), ImVec2(box - 8, box - 8));
            const std::string idx = std::to_string(i);
            dl->AddText(ImVec2(p.x + (box - ImGui::CalcTextSize(idx.c_str()).x) * 0.5f, p.y + box + Theme::S(2)), Theme::U32(Theme::kTextDim), idx.c_str());
            ImGui::SetCursorScreenPos(p);
            ImGui::Dummy(ImVec2(box, box + ImGui::GetTextLineHeight() + Theme::S(4)));
            ImGui::PopID();
        }

        // Drop zone to append frames
        if (!anim->frames.empty()) ImGui::SameLine();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##drop", ImVec2(box, box));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRect(p, ImVec2(p.x + box, p.y + box), Theme::U32(Theme::kTextDim, 140), Theme::S(2), 0, 1.0f);
        UI::DrawIcon(dl, Icon::Plus, ImVec2(p.x + box * 0.5f, p.y + box * 0.5f), Theme::S(16), Theme::U32(Theme::kTextDim));
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("BLOKK_ASSET")) {
                const std::string rel(static_cast<const char*>(pl->Data));
                if (AssetRegistry::Classify(PathFromUtf8(rel)) == AssetKind::Image) {
                    anim->frames.push_back(rel);
                    st.projectDirty = true;
                }
            }
            ImGui::EndDragDropTarget();
        }

        if (remove >= 0) { anim->frames.erase(anim->frames.begin() + remove); st.projectDirty = true; }
        if (moveLeft > 0) { std::swap(anim->frames[static_cast<size_t>(moveLeft)], anim->frames[static_cast<size_t>(moveLeft) - 1]); st.projectDirty = true; }
    }

    std::string m_selected;
    std::string m_nameBuf, m_nameFor;
};

} // namespace

std::unique_ptr<Panel> MakeAnimationPanel() { return std::make_unique<AnimationPanel>(); }
