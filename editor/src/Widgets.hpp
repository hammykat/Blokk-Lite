#pragma once
#include "Common.hpp"

enum class Icon { Play, Pause, Step, Hand, Move, Hitbox, Folder, Image, Audio, Scene, Entity, Search, Plus, Close, Info, Warn, Error, Anim, File };

namespace UI {

// Vector icons drawn with ImDrawList (no icon font needed). 'size' is the icon's extent in pixels.
void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 color);

// Square icon button with hover/active states and a tooltip. 'activeBg' = 0 uses the default pressed color.
bool IconButton(const char* id, Icon icon, bool active, const char* tooltip, float size, ImU32 activeBg = 0);

// A full-width selectable row with Unity-style selection/hover colors. Draw icon/text yourself afterwards at the
// cursor position that was current before the call. Returns true when clicked.
bool ListRow(const char* id, bool selected, float height, bool* hovered = nullptr);

// Inspector rows: label on the left, widget on the right.
void PropLabel(const char* label);
bool Vec2Field(const char* label, float* x, float* y, float speed = 1.0f, const char* fmt = "%.1f");
bool IntPairField(const char* label, int* a, int* b, const char* la, const char* lb, int minValue);

bool ContainsNoCase(const std::string& hay, const std::string& needle);

// Draws a texture scaled to fit a box (integer upscaling keeps pixel art crisp). The cursor is restored afterwards,
// but the texture becomes the "last item": finish the tile with ImGui::Dummy() if you need item state.
void DrawTextureFit(const Texture2D& tex, ImVec2 boxMin, ImVec2 boxSize);

void Tooltip(const char* text);

} // namespace UI
