#pragma once
// Templated xsimd kernels. Included only by SimdKernelsImpl.cpp, which is compiled once per instruction set with
// that instruction set's compiler flags enabled.
#include <xsimd/xsimd.hpp>
#include <cmath>
#include <cstdint>

namespace Simd::Kernels {

template <class Arch>
void ApplyGravity(float* vy, const float* scale, float gravity, float dt, float terminal, uint32_t n) {
    using B = xsimd::batch<float, Arch>;
    constexpr uint32_t W = static_cast<uint32_t>(B::size);
    const B gdt(gravity * dt);
    const B term(terminal);
    uint32_t i = 0;
    for (; i + W <= n; i += W) {
        B v = B::load_unaligned(vy + i);
        const B s = B::load_unaligned(scale + i);
        v = xsimd::min(v + gdt * s, term);
        v.store_unaligned(vy + i);
    }
    for (; i < n; ++i) { const float v = vy[i] + gravity * scale[i] * dt; vy[i] = v < terminal ? v : terminal; }
}

template <class Arch>
void MoveAxis(float* pos, const float* vel, float dt, uint32_t n) {
    using B = xsimd::batch<float, Arch>;
    constexpr uint32_t W = static_cast<uint32_t>(B::size);
    const B d(dt);
    uint32_t i = 0;
    for (; i + W <= n; i += W) {
        const B p = B::load_unaligned(pos + i);
        const B v = B::load_unaligned(vel + i);
        (p + v * d).store_unaligned(pos + i);
    }
    for (; i < n; ++i) pos[i] += vel[i] * dt;
}

template <class Arch>
void Add(const float* a, const float* b, float* out, uint32_t n) {
    using B = xsimd::batch<float, Arch>;
    constexpr uint32_t W = static_cast<uint32_t>(B::size);
    uint32_t i = 0;
    for (; i + W <= n; i += W) (B::load_unaligned(a + i) + B::load_unaligned(b + i)).store_unaligned(out + i);
    for (; i < n; ++i) out[i] = a[i] + b[i];
}

template <class Arch, int Shift>
void ChunkCoords(const float* v, int32_t* out, uint32_t n) {
    using B = xsimd::batch<float, Arch>;
    using IB = xsimd::batch<int32_t, Arch>;
    constexpr uint32_t W = static_cast<uint32_t>(B::size);
    uint32_t i = 0;
    for (; i + W <= n; i += W) {
        const IB c = xsimd::to_int(xsimd::floor(B::load_unaligned(v + i))); // floor before converting (see SpatialGrid.hpp)
        (c >> Shift).store_unaligned(out + i);
    }
    for (; i < n; ++i) out[i] = static_cast<int32_t>(std::floor(v[i])) >> Shift;
}

} // namespace Simd::Kernels
