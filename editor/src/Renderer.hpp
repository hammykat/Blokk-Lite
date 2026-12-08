#pragma once
#include "EditorState.hpp"

namespace Renderer {

// Position to display: the live engine position while playing, otherwise the authored one.
V2 EffectivePosition(const EditorState& st, const Entity& e);

// World-space rectangle used for picking and the selection outline.
Rectangle EntityBounds(const EditorState& st, const Entity& e);

// Draws every entity. With 'markers', entities without a sprite get a placeholder box and inactive ones are dimmed
// (Scene view). Without, it matches what the engine draws (Game view). 'px' is one screen pixel in world units.
void DrawEntities(const EditorState& st, bool markers, float px);

Color ProjectBackground(const Project& p);

} // namespace Renderer
