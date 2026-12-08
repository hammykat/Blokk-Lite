#include "Renderer.hpp"

namespace Renderer {

V2 EffectivePosition(const EditorState& st, const Entity& e) {
    V2 p = e.position;
    if (st.mode != PlayMode::Stopped) st.play.LivePosition(e.id, p);
    return p;
}

Rectangle EntityBounds(const EditorState& st, const Entity& e) {
    const V2 p = EffectivePosition(st, e);
    if (const Texture2D* t = st.EntityTexture(e))
        return Rectangle{ p.x, p.y, static_cast<float>(t->width), static_cast<float>(t->height) };
    if (e.hasHitbox)
        return Rectangle{ p.x + static_cast<float>(e.hitbox.x), p.y + static_cast<float>(e.hitbox.y),
                          static_cast<float>(e.hitbox.w), static_cast<float>(e.hitbox.h) };
    return Rectangle{ p.x, p.y, 16.0f, 16.0f };
}

void DrawEntities(const EditorState& st, bool markers, float px) {
    for (const Entity& e : st.scene.entities) {
        if (!e.active && !markers) continue;
        const V2 p = EffectivePosition(st, e);
        if (const Texture2D* t = st.EntityTexture(e)) {
            const Color tint = e.active ? WHITE : Color{ 255, 255, 255, 70 };
            DrawTextureV(*t, Vector2{ p.x, p.y }, tint);
        } else if (markers) {
            const Rectangle b = EntityBounds(st, e);
            DrawRectangleRec(b, Color{ 255, 255, 255, static_cast<unsigned char>(e.active ? 20 : 8) });
            DrawRectangleLinesEx(b, px, Color{ 255, 255, 255, static_cast<unsigned char>(e.active ? 90 : 40) });
        }
    }
}

Color ProjectBackground(const Project& p) {
    auto ch = [](float v) { return static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return Color{ ch(p.settings.background[0]), ch(p.settings.background[1]), ch(p.settings.background[2]), 255 };
}

} // namespace Renderer
