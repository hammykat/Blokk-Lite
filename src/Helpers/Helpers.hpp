#pragma once

#include <chrono>
#include <cstdint>

struct vec2;

void Normalize(vec2& _vec); // Normalize a vector
void Scale(vec2& _vec, float _sf); // Scale a vector

// Find the distance between 2 points
[[nodiscard]] inline float Distance(vec2 _vec1, vec2 _vec2); 
[[nodiscard]] float DistanceSquared(vec2 _vec1, vec2 _vec2); // Faster (no sqrt())

// Find the length of a vector
[[nodiscard]] inline float Length(vec2 _vec); 
[[nodiscard]] inline float LengthSquared(vec2 _vec); // Faster (no sqrt())

[[nodiscard]] inline float Lerp(float a, float b, float t) noexcept; 
[[nodiscard]] inline float LerpClamped(float a, float b, float t) noexcept;
[[nodiscard]] inline float InverseLerp(float a, float b, float v) noexcept;

struct RNG {
    uint32_t state = 0x9E3779B9u; // non-zero default seed

    explicit RNG(uint32_t seed) {
        Seed(seed);
    }

    void Seed(uint32_t seed) {
        // Guard against 0 so the generator never gets stuck
        state = (seed != 0u) ? seed : 0x9E3779B9u;
    }

    [[nodiscard]] uint32_t NextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    // Returns float in [0.0f, 1.0f)
    [[nodiscard]] float NextFloat() {
        return static_cast<float>(NextU32() >> 8) * (1.0f / 16777216.0f); 
    }

    // Returns float in [minVal, maxVal]
    [[nodiscard]] float RangeFloat(float minVal, float maxVal) {
        return minVal + (maxVal - minVal) * NextFloat01();
    }

    // Returns int in [minVal, maxVal]
    [[nodiscard]] int RangeInt(int minVal, int maxVal) {
        if (maxVal <= minVal) return minVal;
        uint32_t span = static_cast<uint32_t>(maxVal - minVal) + 1u;
        return minVal + static_cast<int>(NextU32() % span);
    }
};


