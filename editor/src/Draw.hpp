#pragma once
#include "Common.hpp"

// World-space drawing helpers for the Scene/Game render targets, replacing raylib's DrawRectangleRec /
// DrawRectangleLinesEx / DrawLineEx / DrawTextureV. Every call takes screen-space (already-transformed) coordinates;
// panels do their own world-to-screen math (they need it for gizmos anyway) and pass the result in here.
namespace SdlDraw {

void FillRect(SDL_Renderer* r, Rectangle rect, Color c);
void RectLines(SDL_Renderer* r, Rectangle rect, Color c); // 1px outline; SDL has no line-thickness primitive
void Line(SDL_Renderer* r, float x0, float y0, float x1, float y1, Color c);
// Draws the whole texture at (x, y) with the given tint (sets and clears color/alpha mod around the draw).
void Sprite(SDL_Renderer* r, const Texture& tex, float x, float y, Color tint = Color{ 255, 255, 255, 255 });

} // namespace SdlDraw
