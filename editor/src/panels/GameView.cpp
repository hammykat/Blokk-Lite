#include "../Draw.hpp"
#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Renderer.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

namespace {

// What the game will show: world rectangle (0,0)-(width,height). Static preview while stopped, live engine output
// while playing.
class GameView final : public Panel {
public:
    GameView() : Panel("Game") {}
    ~GameView() override {
        if (m_rt.handle) DestroyTexture(m_rt);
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

                if (!m_rt.handle || m_rt.width != gw || m_rt.height != gh) {
                    if (m_rt.handle) DestroyTexture(m_rt);
                    SDL_Texture* handle = SDL_CreateTexture(st.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, gw, gh);
                    m_rt = Texture{ handle, gw, gh };
                    m_valid = false;
                }
                Render(st);

                float scale = std::min(avail.x / static_cast<float>(gw), avail.y / static_cast<float>(gh));
                if (scale >= 1.0f) scale = std::floor(scale); // crisp integer scaling when there is room
                const int dw = std::max(1, static_cast<int>(static_cast<float>(gw) * scale));
                const int dh = std::max(1, static_cast<int>(static_cast<float>(gh) * scale));
                ImGui::SetCursorScreenPos(ImVec2(std::floor(origin.x + (avail.x - static_cast<float>(dw)) * 0.5f),
                                                 std::floor(origin.y + (avail.y - static_cast<float>(dh)) * 0.5f)));
                ImGui::Image(reinterpret_cast<ImTextureID>(m_rt.handle), ImVec2(static_cast<float>(dw), static_cast<float>(dh)));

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
            SDL_Texture* previousTarget = SDL_GetRenderTarget(st.renderer);
            SDL_SetRenderTarget(st.renderer, m_rt.handle);
            SDL_SetRenderDrawColor(st.renderer, bg.r, bg.g, bg.b, 255);
            SDL_RenderClear(st.renderer);
            // 1:1 with the game resolution: world coordinates already equal target pixels, so no transform is needed.
            Renderer::DrawEntities(st, false, st.renderer, [](Rectangle r) { return r; });
            SDL_SetRenderTarget(st.renderer, previousTarget);
        } else if (st.mode == PlayMode::Playing || st.TakeRenderRequest() || !m_valid) {
            st.play.Render(m_rt.handle, bg);
        }
        m_valid = true;
    }

    Texture m_rt{};
    bool m_valid = false;
};

} // namespace

std::unique_ptr<Panel> MakeGameView() { return std::make_unique<GameView>(); }
