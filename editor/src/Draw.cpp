#include "Draw.hpp"

namespace SdlDraw {

void FillRect(SDL_Renderer* r, Rectangle rect, Color c) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    const SDL_FRect dst{ rect.x, rect.y, rect.width, rect.height };
    SDL_RenderFillRectF(r, &dst);
}

void RectLines(SDL_Renderer* r, Rectangle rect, Color c) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    const SDL_FRect dst{ rect.x, rect.y, rect.width, rect.height };
    SDL_RenderDrawRectF(r, &dst);
}

void Line(SDL_Renderer* r, float x0, float y0, float x1, float y1, Color c) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLineF(r, x0, y0, x1, y1);
}

void Sprite(SDL_Renderer* r, const Texture& tex, float x, float y, Color tint) {
    if (!tex.IsValid()) return;
    SDL_SetTextureColorMod(tex.handle, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(tex.handle, tint.a);
    const SDL_FRect dst{ x, y, static_cast<float>(tex.width), static_cast<float>(tex.height) };
    SDL_RenderCopyF(r, tex.handle, nullptr, &dst);
    SDL_SetTextureColorMod(tex.handle, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex.handle, 255);
}

} // namespace SdlDraw
