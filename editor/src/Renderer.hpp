#pragma once
#include "EditorState.hpp"

#include <functional>

namespace Renderer {

// Position to display: the live engine position while playing, otherwise the authored one.
V2 EffectivePosition(const EditorState& st, const Entity& e);

// World-space rectangle used for picking and the selection outline.
Rectangle EntityBounds(const EditorState& st, const Entity& e);

// World-to-screen transform for one render target: takes a world rect, returns its screen rect.
using ToScreenFn = std::function<Rectangle(Rectangle)>;

// Draws every entity into 'renderer' via 'toScreen'. With 'markers', entities without a sprite get a placeholder
// box and inactive ones are dimmed (Scene view). Without, it matches what the engine draws (Game view).
void DrawEntities(const EditorState& st, bool markers, SDL_Renderer* renderer, const ToScreenFn& toScreen);

Color ProjectBackground(const Project& p);

} // namespace Renderer
