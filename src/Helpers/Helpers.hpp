#include "../Types.hpp"

#include <cmath>
#include <algorithm>

inline void Normalize(vec2& _vec) {
	float x = _vec.x; float y = _vec.y;
	float currentLength = std::sqrt((x * x) + (y * y));
	if (currentLength <= 0.0001f) return;
	_vec = { x / currentLength, y / currentLength };
}

inline void Scale(vec2& _vec, float _sf) {
	_vec.x *= _sf; _vec.y *= _sf;
}

[[nodiscard]] inline float DistanceSquared(vec2 _vec1, vec2 _vec2) {
	float dx = _vec2.x - _vec1.x;
	float dy = _vec2.y - _vec1.y;
	return (dx * dx) + (dy * dy);
}

[[nodiscard]] inline float Distance(vec2 _vec1, vec2 _vec2) {
	return std::sqrt(DistanceSquared(_vec1, _vec2));
}



[[nodiscard]] inline float LengthSquared(vec2 _vec) {
	return (_vec.x * _vec.x) + (_vec.y * _vec.y);
}

[[nodiscard]] inline float Length(vec2 _vec) {
	return std::sqrt(LengthSquared(_vec));
}


[[nodiscard]] inline float Clamp01(float v) noexcept {
	return std::clamp(v, 0.0f, 1.0f);
}

[[nodiscard]] inline float Lerp(float a, float b, float t) noexcept {
	return a + (b - a) * t;
}

[[nodiscard]] inline float LerpClamped(float a, float b, float t) noexcept {
	return a + (b - a) * Clamp01(t);
}

[[nodiscard]] inline float InverseLerp(float a, float b, float v) noexcept {
	float span = b - a;
	if (std::abs(span) <= 0.000001f) {
		return 0.0f;
	}
	return (v - a) / span;
}
