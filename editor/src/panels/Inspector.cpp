#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

#include <imgui_stdlib.h>
#include <rlImGui.h>

namespace {

class InspectorPanel final : public Panel {
public:
    InspectorPanel() : Panel("Inspector") {}

    void Draw(EditorState& st) override {
        if (!open) return;
        if (!ImGui::Begin(m_title, &open)) { ImGui::End(); return; }

        Entity* e = st.Selected();
        if (!e) {
            const char* msg = "No entity selected";
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            ImGui::SetCursorPos(ImVec2((ImGui::GetWindowWidth() - ImGui::CalcTextSize(msg).x) * 0.5f, ImGui::GetCursorPosY() + avail.y * 0.35f));
            ImGui::TextDisabled("%s", msg);
            ImGui::End();
            return;
        }

        const bool locked = !st.IsEditable();
        if (locked) ImGui::TextDisabled("Read-only while playing");
        ImGui::BeginDisabled(locked);

        // Header: active toggle + name
        if (ImGui::Checkbox("##active", &e->active)) st.MarkEdited("Toggle Active");
        UI::Tooltip("Active");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputText("##name", &e->name)) st.MarkEdited("Rename Entity");
        if (ImGui::IsItemDeactivatedAfterEdit() && e->name.empty()) e->name = "Entity";
        ImGui::TextDisabled("ID %u", e->id);
        ImGui::Spacing();

        DrawTransform(st, *e);
        DrawSprite(st, *e);
        DrawHitbox(st, *e);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        if (ImGui::Button("Add Component", ImVec2(-FLT_MIN, 0))) ImGui::OpenPopup("##addcomp");
        if (ImGui::BeginPopup("##addcomp")) {
            if (ImGui::MenuItem("Hitbox", nullptr, false, !e->hasHitbox)) {
                e->hasHitbox = true;
                e->hitbox = HitBox{ 0, 0, 32, 32 };
                if (const Texture2D* t = st.EntityTexture(*e)) e->hitbox = HitBox{ 0, 0, t->width, t->height };
                st.MarkEdited("Add Hitbox");
            }
            ImGui::EndPopup();
        }

        ImGui::EndDisabled();
        ImGui::End();
    }

private:
    static void DrawTransform(EditorState& st, Entity& e) {
        if (!ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) return;
        bool changed = false;
        changed |= UI::Vec2Field("Position", &e.position.x, &e.position.y, 0.5f, "%.1f");
        changed |= UI::Vec2Field("Velocity", &e.velocity.x, &e.velocity.y, 0.5f, "%.1f");
        if (changed) st.MarkEdited("Edit Transform");
        ImGui::TextDisabled("Velocity is in pixels per second");
    }

    static void DrawSprite(EditorState& st, Entity& e) {
        if (!ImGui::CollapsingHeader("Sprite Animation", ImGuiTreeNodeFlags_DefaultOpen)) return;
        bool changed = false;

        UI::PropLabel("Animation");
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool missing = !e.animation.empty() && !st.FindAnimation(e.animation);
        const std::string current = e.animation.empty() ? "None" : (missing ? e.animation + " (missing)" : e.animation);
        if (ImGui::BeginCombo("##anim", current.c_str())) {
            if (ImGui::Selectable("None", e.animation.empty())) { e.animation.clear(); e.frame = 0; changed = true; }
            for (const AnimationAsset& a : st.project.animations) {
                const bool sel = a.name == e.animation;
                if (ImGui::Selectable(a.name.c_str(), sel)) { e.animation = a.name; e.frame = 0; changed = true; }
                if (sel) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        const AnimationAsset* anim = st.FindAnimation(e.animation);
        const int frameCount = anim ? static_cast<int>(anim->frames.size()) : 0;
        UI::PropLabel("Frame");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::BeginDisabled(frameCount <= 1);
        changed |= ImGui::SliderInt("##frame", &e.frame, 0, std::max(0, frameCount - 1));
        ImGui::EndDisabled();

        // Preview, also a drop target for images from the Project panel
        const float box = Theme::S(96);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + box, p.y + box), Theme::U32(Theme::kInput), Theme::S(2));
        if (const Texture2D* t = st.EntityTexture(e)) UI::DrawTextureFit(*t, ImVec2(p.x + 4, p.y + 4), ImVec2(box - 8, box - 8));
        ImGui::Dummy(ImVec2(box, box));
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("BLOKK_ASSET")) {
                const std::string rel(static_cast<const char*>(pl->Data));
                if (AssetRegistry::Classify(PathFromUtf8(rel)) == AssetKind::Image) {
                    e.animation = st.EnsureAnimationForImage(rel);
                    e.frame = 0;
                    changed = true;
                }
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::SameLine();
        ImGui::BeginGroup();
        if (const Texture2D* t = st.EntityTexture(e)) ImGui::TextDisabled("%d x %d px", t->width, t->height);
        else ImGui::TextDisabled("No sprite");
        if (frameCount > 0) ImGui::TextDisabled("%d frame%s", frameCount, frameCount == 1 ? "" : "s");
        ImGui::TextDisabled("Drop an image here");
        ImGui::EndGroup();

        if (changed) st.MarkEdited("Edit Sprite");
    }

    static void DrawHitbox(EditorState& st, Entity& e) {
        if (!e.hasHitbox) return;
        bool keep = true;
        if (ImGui::CollapsingHeader("Hitbox", &keep, ImGuiTreeNodeFlags_DefaultOpen)) {
            bool changed = false;
            changed |= UI::IntPairField("Offset", &e.hitbox.x, &e.hitbox.y, "X", "Y", -(1 << 20));
            changed |= UI::IntPairField("Size", &e.hitbox.w, &e.hitbox.h, "W", "H", 1);
            if (changed) st.MarkEdited("Edit Hitbox");
        }
        if (!keep) {
            e.hasHitbox = false;
            st.MarkEdited("Remove Hitbox");
        }
    }
};

} // namespace

std::unique_ptr<Panel> MakeInspectorPanel() { return std::make_unique<InspectorPanel>(); }
