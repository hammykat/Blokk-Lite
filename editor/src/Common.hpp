#pragma once
// Shared includes and tiny helpers used by every editor file.
#include <imgui.h>
#include "../../src/SdlInclude.hpp"
#include "../../src/Texture.hpp"

#include "../../common/Base.hpp"
#include "../../common/Scene.hpp"

using Vector2 = V2; // raylib-style alias kept so panel math reads the same as before

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Plain color/rect types (ImGui and SDL don't define these as structs we can pass around freely).
struct Color { uint8_t r = 0, g = 0, b = 0, a = 255; };
struct Rectangle { float x = 0, y = 0, width = 0, height = 0; };

inline SDL_Color ToSdlColor(Color c) { return SDL_Color{ c.r, c.g, c.b, c.a }; }
inline ImVec2 ToIm(ImVec2 v) { return v; }
