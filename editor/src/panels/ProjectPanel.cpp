#include "../Console.hpp"
#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

#include <imgui_stdlib.h>
namespace {

class ProjectPanel final : public Panel {
public:
    ProjectPanel() : Panel("Project") {}

    void Draw(EditorState& st) override {
        if (!open) return;
        if (!ImGui::Begin(m_title, &open)) { ImGui::End(); return; }

        std::error_code ec;
        if (!m_folder.empty() && !fs::is_directory(st.assets.Root() / PathFromUtf8(m_folder), ec)) { m_folder.clear(); st.assetsDirty = true; }
        const double now = ImGui::GetTime();
        if (st.assetsDirty || now >= m_nextRefresh) {
            m_items = st.assets.List(m_folder);
            m_nextRefresh = now + 1.0;
            st.assetsDirty = false;
        }

        DrawBreadcrumbs(st);
        ImGui::Separator();
        DrawGrid(st);
        ImGui::End();
    }

private:
    void Go(EditorState& st, const std::string& folder) {
        m_folder = folder;
        m_selected.clear();
        st.assetsDirty = true;
    }

    void DrawBreadcrumbs(EditorState& st) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        if (ImGui::Button("Assets")) Go(st, "");
        std::string acc;
        size_t start = 0;
        while (start < m_folder.size()) {
            size_t end = m_folder.find('/', start);
            if (end == std::string::npos) end = m_folder.size();
            const std::string seg = m_folder.substr(start, end - start);
            acc += (acc.empty() ? "" : "/") + seg;
            ImGui::SameLine(0, 2);
            ImGui::TextDisabled(">");
            ImGui::SameLine(0, 2);
            ImGui::PushID(acc.c_str());
            if (ImGui::Button(seg.c_str())) { Go(st, acc); ImGui::PopID(); break; }
            ImGui::PopID();
            start = end + 1;
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        const float searchW = Theme::S(160), sliderW = Theme::S(80), gap = ImGui::GetStyle().ItemSpacing.x;
        ImGui::SameLine(ImGui::GetWindowWidth() - searchW - sliderW - gap * 2 - ImGui::GetStyle().WindowPadding.x);
        ImGui::SetNextItemWidth(sliderW);
        ImGui::SliderFloat("##size", &m_thumb, 40.0f, 128.0f, "");
        UI::Tooltip("Icon size");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(searchW);
        ImGui::InputTextWithHint("##search", "Search", &m_filter);
    }

    void DrawGrid(EditorState& st) {
        ImGui::BeginChild("##assets", ImVec2(0, 0), ImGuiChildFlags_None);
        const float thumb = Theme::S(m_thumb);
        const float labelH = ImGui::GetTextLineHeight() + Theme::S(6);
        const ImVec2 tile(thumb, thumb + labelH);
        const float gap = Theme::S(8);
        const float availW = ImGui::GetContentRegionAvail().x;
        const int cols = std::max(1, static_cast<int>((availW + gap) / (tile.x + gap)));

        int shown = 0;
        for (const AssetItem& item : m_items) {
            if (!UI::ContainsNoCase(item.name, m_filter)) continue;
            if (shown % cols != 0) ImGui::SameLine(0, gap);
            DrawTile(st, item, tile, thumb, labelH);
            ++shown;
        }

        if (m_items.empty()) {
            const char* msg = "Empty folder. Drop image files onto the editor window to import them.";
            ImGui::SetCursorPosX(std::max(0.0f, (availW - ImGui::CalcTextSize(msg).x) * 0.5f));
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + Theme::S(24));
            ImGui::TextDisabled("%s", msg);
        }

        // Context menu on empty space
        if (ImGui::BeginPopupContextWindow("##bgctx", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
            if (ImGui::MenuItem("Create Folder")) CreateFolder(st);
            if (ImGui::MenuItem("Show in Explorer")) ShowInExplorer(st, "");
            if (ImGui::MenuItem("Refresh")) { st.assets.ReloadTextures(); st.assetsDirty = true; }
            ImGui::EndPopup();
        }
        ImGui::EndChild();
    }

    void DrawTile(EditorState& st, const AssetItem& item, ImVec2 tile, float thumb, float labelH) {
        ImGui::PushID(item.rel.c_str());
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##tile", tile);
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) m_selected = item.rel;
        if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            if (item.kind == AssetKind::Folder) Go(st, item.rel);
            else if (item.kind == AssetKind::Scene) st.openSceneRequest = st.assets.Root() / PathFromUtf8(item.rel);
        }

        // Drag images into the Scene view, Inspector or Animations panel
        if (item.kind == AssetKind::Image && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            ImGui::SetDragDropPayload("BLOKK_ASSET", item.rel.c_str(), item.rel.size() + 1);
            ImGui::TextUnformatted(item.name.c_str());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginPopupContextItem("##tilectx")) {
            if (item.kind == AssetKind::Image && ImGui::MenuItem("Create Animation")) {
                AnimationAsset& a = st.CreateAnimation(PathFromUtf8(item.rel).stem().string());
                a.frames.push_back(item.rel);
                LogInfo("Created animation '" + a.name + "'");
            }
            if (ImGui::MenuItem("Show in Explorer")) ShowInExplorer(st, item.rel);
            ImGui::EndPopup();
        }

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const bool sel = item.rel == m_selected;
        if (sel) dl->AddRectFilled(p, ImVec2(p.x + tile.x, p.y + tile.y), Theme::U32(Theme::kSelect), Theme::S(3));
        else if (hovered) dl->AddRectFilled(p, ImVec2(p.x + tile.x, p.y + tile.y), Theme::U32(Theme::kHover), Theme::S(3));
        else dl->AddRectFilled(p, ImVec2(p.x + tile.x, p.y + thumb), Theme::U32(Theme::kPanelDark), Theme::S(3));

        const ImVec2 center(p.x + thumb * 0.5f, p.y + thumb * 0.5f);
        const float iconSize = thumb * 0.45f;
        switch (item.kind) {
        case AssetKind::Folder: UI::DrawIcon(dl, Icon::Folder, center, iconSize, Theme::U32(0xC9A24A)); break;
        case AssetKind::Audio: UI::DrawIcon(dl, Icon::Audio, center, iconSize, Theme::U32(0x7FB3D5)); break;
        case AssetKind::Scene: UI::DrawIcon(dl, Icon::Scene, center, iconSize, Theme::U32(Theme::kText)); break;
        case AssetKind::Other: UI::DrawIcon(dl, Icon::File, center, iconSize, Theme::U32(Theme::kTextDim)); break;
        case AssetKind::Image:
            if (const Texture* t = st.assets.GetTexture(item.rel)) UI::DrawTextureFit(*t, ImVec2(p.x + 4, p.y + 4), ImVec2(thumb - 8, thumb - 8));
            else UI::DrawIcon(dl, Icon::Image, center, iconSize, Theme::U32(Theme::kTextDim));
            break;
        }

        // Label, clipped to the tile
        const ImVec2 lmin(p.x, p.y + thumb);
        const ImVec2 lmax(p.x + tile.x, p.y + tile.y);
        dl->PushClipRect(lmin, lmax, true);
        const float tw = ImGui::CalcTextSize(item.name.c_str()).x;
        const float lx = tw < tile.x ? p.x + (tile.x - tw) * 0.5f : p.x + 2;
        dl->AddText(ImVec2(lx, p.y + thumb + Theme::S(3)), Theme::U32(sel ? 0xFFFFFF : Theme::kText), item.name.c_str());
        dl->PopClipRect();

        // Restore layout flow after the texture item
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy(tile);
        ImGui::PopID();
    }

    void CreateFolder(EditorState& st) {
        std::error_code ec;
        const fs::path base = st.assets.Root() / PathFromUtf8(m_folder);
        fs::path target = base / "New Folder";
        for (int i = 1; fs::exists(target, ec); ++i) target = base / PathFromUtf8(std::format("New Folder {}", i));
        fs::create_directory(target, ec);
        st.assetsDirty = true;
    }

    void ShowInExplorer(EditorState& st, const std::string& rel) {
        fs::path p = st.assets.Root() / PathFromUtf8(rel.empty() ? m_folder : rel);
        std::error_code ec;
        if (!fs::is_directory(p, ec)) p = p.parent_path();
        #if defined(_WIN32)
        const std::string url = "file:///" + PathUtf8(p);
#else
        const std::string url = "file://" + PathUtf8(p);
#endif
        SDL_OpenURL(url.c_str());
    }

    std::string m_folder; // relative to the assets folder
    std::string m_filter;
    std::string m_selected;
    std::vector<AssetItem> m_items;
    double m_nextRefresh = 0.0;
    float m_thumb = 64.0f;
};

} // namespace

std::unique_ptr<Panel> MakeProjectPanel() { return std::make_unique<ProjectPanel>(); }
