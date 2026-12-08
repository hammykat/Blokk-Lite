#pragma once
// Shared includes and tiny helpers used by every editor file.
#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

namespace fs = std::filesystem;

inline ImVec2 ToIm(Vector2 v) { return ImVec2(v.x, v.y); }
inline Vector2 ToRl(ImVec2 v) { return Vector2{ v.x, v.y }; }

// raylib wants UTF-8 paths; std::filesystem::path::string() is not UTF-8 on Windows.
inline std::string PathUtf8(const fs::path& p) {
    auto u = p.u8string();
    return std::string(u.begin(), u.end());
}
inline fs::path PathFromUtf8(const std::string& s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}
