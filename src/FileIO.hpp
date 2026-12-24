#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Reads a whole file through SDL's RWops. Unlike std::ifstream this also works for files packed inside an Android
// APK, and for paths with non-ASCII characters on Windows.
bool ReadFileBytes(const std::filesystem::path& path, std::vector<uint8_t>& out, std::string* error = nullptr);
