#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Renderer.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

#include <rlImGui.h>

namespace {

// What the game will show: world rectangle (0,0)-(width,height). Static preview while stopped, live engine output
// while playing.
class GameView final : public Panel {
public:
    GameView() : Panel("Game") {}
    ~GameView() override {
        if (m_rt.id != 0) UnloadRenderTexture(m_rt);
    }

    void Draw(EditorState& st) override {
        if (!open) return;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        const bool visible = ImGui::Begin(m_title, &open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        if (visible) {
            const int gw = std::max(16, st.project.settings.width), gh = std::max(16, st.project.settings.height);
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            if (avail.x >= 16 && avail.y >= 16) {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(origin, ImVec2(origin.x + avail.x, origin.y + avail.y), Theme::U32(Theme::kBase));

                if (m_rt.id == 0 || m_rt.texture.width != gw || m_rt.texture.height != gh) {
                    if (m_rt.id != 0) UnloadRenderTexture(m_rt);
                    m_rt = LoadRenderTexture(gw, gh);
                    m_valid = false;
                }
                Render(st);

                float scale = std::min(avail.x / static_cast<float>(gw), avail.y / static_cast<float>(gh));
                if (scale >= 1.0f) scale = std::floor(scale); // crisp integer scaling when there is room
                const int dw = std::max(1, static_cast<int>(static_cast<float>(gw) * scale));
                const int dh = std::max(1, static_cast<int>(static_cast<float>(gh) * scale));
                ImGui::SetCursorScreenPos(ImVec2(std::floor(origin.x + (avail.x - static_cast<float>(dw)) * 0.5f),
                                                 std::floor(origin.y + (avail.y - static_cast<float>(dh)) * 0.5f)));
                rlImGuiImageRect(&m_rt.texture, dw, dh,
                    Rectangle{ 0, 0, static_cast<float>(m_rt.texture.width), -static_cast<float>(m_rt.texture.height) });

                const std::string info = std::format("{} x {}   {:.0f} FPS   {} object(s)", gw, gh, ImGui::GetIO().Framerate,
                                                     st.mode == PlayMode::Stopped ? st.scene.entities.size() : st.play.ObjectCount());
                dl->AddText(ImVec2(origin.x + Theme::S(10), origin.y + avail.y - ImGui::GetFontSize() - Theme::S(8)), Theme::U32(Theme::kText, 150), info.c_str());
                if (st.mode != PlayMode::Stopped)
                    dl->AddRect(origin, ImVec2(origin.x + avail.x, origin.y + avail.y), Theme::U32(Theme::kAccent, 200), 0.0f, 0, Theme::S(2));
            }
        }
        ImGui::End();
    }

private:
    void Render(EditorState& st) {
        const Color bg = Renderer::ProjectBackground(st.project);
        if (st.mode == PlayMode::Stopped) {
            BeginTextureMode(m_rt);
            ClearBackground(bg);
            Renderer::DrawEntities(st, false, 1.0f);
            EndTextureMode();
        } else if (st.mode == PlayMode::Playing || st.TakeRenderRequest() || !m_valid) {
            st.play.Render(m_rt, bg);
        }
        m_valid = true;
    }

    RenderTexture2D m_rt{};
    bool m_valid = false;
};

} // namespace

std::unique_ptr<Panel> MakeGameView() { return std::make_unique<GameView>(); }
