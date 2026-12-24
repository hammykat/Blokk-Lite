#pragma once
#include "SdlInclude.hpp"
#include <cstdint>
#include <filesystem>
#include <string>

// A texture living on the GPU (an SDL_Texture plus its size in pixels).
struct Texture {
    SDL_Texture* handle = nullptr;
    int width = 0;
    int height = 0;
    [[nodiscard]] bool IsValid() const { return handle != nullptr; }
};

// Loads an image file (PNG, JPG, BMP, ...) with stb_image and uploads it to the GPU.
// Returns an invalid Texture if loading fails; the reason is written to 'error' when it is not null.
Texture LoadTextureFile(SDL_Renderer* renderer, const std::filesystem::path& path, std::string* error = nullptr, bool smooth = false);
Texture CreateTextureFromPixels(SDL_Renderer* renderer, const uint8_t* rgba, int width, int height, bool smooth = false);
void DestroyTexture(Texture& texture);
