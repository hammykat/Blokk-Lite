#include "Renderer.hpp"
#include "Draw.hpp"

namespace Renderer {

V2 EffectivePosition(const EditorState& st, const Entity& e) {
    V2 p = e.position;
    if (st.mode != PlayMode::Stopped) st.play.LivePosition(e.id, p);
    return p;
}

Rectangle EntityBounds(const EditorState& st, const Entity& e) {
    const V2 p = EffectivePosition(st, e);
    if (const Texture* t = st.EntityTexture(e))
        return Rectangle{ p.x, p.y, static_cast<float>(t->width), static_cast<float>(t->height) };
    if (e.hasHitbox)
        return Rectangle{ p.x + static_cast<float>(e.hitbox.x), p.y + static_cast<float>(e.hitbox.y),
                          static_cast<float>(e.hitbox.w), static_cast<float>(e.hitbox.h) };
    return Rectangle{ p.x, p.y, 16.0f, 16.0f };
}

void DrawEntities(const EditorState& st, bool markers, SDL_Renderer* renderer, const ToScreenFn& toScreen) {
    for (const Entity& e : st.scene.entities) {
        if (!e.active && !markers) continue;
        const V2 p = EffectivePosition(st, e);
        if (const Texture* t = st.EntityTexture(e)) {
            const Color tint = e.active ? Color{ 255, 255, 255, 255 } : Color{ 255, 255, 255, 70 };
            const Rectangle src{ p.x, p.y, static_cast<float>(t->width), static_cast<float>(t->height) };
            const Rectangle dst = toScreen(src);
            SDL_SetTextureColorMod(t->handle, tint.r, tint.g, tint.b);
            SDL_SetTextureAlphaMod(t->handle, tint.a);
            const SDL_FRect sdlDst{ dst.x, dst.y, dst.width, dst.height };
            SDL_RenderCopyF(renderer, t->handle, nullptr, &sdlDst);
            SDL_SetTextureColorMod(t->handle, 255, 255, 255);
            SDL_SetTextureAlphaMod(t->handle, 255);
        } else if (markers) {
            const Rectangle b = toScreen(EntityBounds(st, e));
            SdlDraw::FillRect(renderer, b, Color{ 255, 255, 255, static_cast<unsigned char>(e.active ? 20 : 8) });
            SdlDraw::RectLines(renderer, b, Color{ 255, 255, 255, static_cast<unsigned char>(e.active ? 90 : 40) });
        }
    }
}

Color ProjectBackground(const Project& p) {
    auto ch = [](float v) { return static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return Color{ ch(p.settings.background[0]), ch(p.settings.background[1]), ch(p.settings.background[2]), 255 };
}

} // namespace Renderer
