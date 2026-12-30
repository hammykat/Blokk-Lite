#pragma once
// Templated xsimd kernels. Included only by SimdKernelsImpl.cpp, which is compiled once per instruction set with
// that instruction set's compiler flags enabled.
#include <xsimd/xsimd.hpp>
#include <cmath>
#include <cstdint>

namespace Simd::Kernels {

template <class Arch>
void ApplyGravity(float* vy, const float* scale, float gravity, float dt, float terminal, uint32_t n) 
{
    using Batch = ::xsimd::batch<float, Arch>;
    constexpr uint32_t lanes = static_cast<uint32_t>(Batch::size);
    const Batch gdt(gravity * dt);
    const Batch term(terminal);

    uint32_t i = 0;
    for (; i + lanes <= n; i += lanes) {
        Batch v = Batch::load_unaligned(vy + i);
        const Batch s = Batch::load_unaligned(scale + i);
        v = xsimd::min(v + gdt * s, term);
        v.store_unaligned(vy + i);
    }

    for (; i < n; ++i) { 
        const float v = vy[i] + gravity * scale[i] * dt; 
        vy[i] = v < terminal ? v : terminal; // Clamp
    }
}

template <class Arch>
void MoveAxis(float* pos, const float* vel, float deltaTime, uint32_t n) 
{
    using Batch = ::xsimd::batch<float, Arch>;
    constexpr uint32_t lanes = static_cast<uint32_t>(Batch::size);
    const Batch delta(deltaTime);

    uint32_t i = 0;
    for (; i + lanes <= n; i += lanes) {
        const Batch p = Batch::load_unaligned(pos + i);
        const Batch v = Batch::load_unaligned(vel + i);
        (p + (v * delta)).store_unaligned(pos + i);
    }

    for (; i < n; ++i) {
        pos[i] += vel[i] * deltaTime;
    }
}

template <class Arch>
void Add(const float* a, const float* b, float* out, uint32_t n) {
    using Batch = ::xsimd::batch<float, Arch>;
    constexpr uint32_t W = static_cast<uint32_t>(Batch::size);
    uint32_t i = 0;
    for (; i + W <= n; i += W) {
        auto ba = Batch::load_unaligned(a + i);
        auto bb = Batch::load_unaligned(b + i);
        (ba + bb).store_unaligned(out + i); // Add + store
    }
        
    // Scalar remainder
    for (; i < n; ++i) {
        out[i] = a[i] + b[i];
    }
}

template <class Arch, int Shift>
void ChunkCoords(const float* v, int32_t* out, uint32_t n) 
{
    using Batch = ::xsimd::batch<float, Arch>;
    using IntBatch = ::xsimd::batch<int32_t, Arch>;
    constexpr uint32_t lanes = static_cast<uint32_t>(Batch::size);

    uint32_t i = 0;
    for (; i + lanes <= n; i += lanes) {
        const IntBatch c = xsimd::to_int(xsimd::floor(Batch::load_unaligned(v + i))); // floor before converting (see SpatialGrid.hpp)
        (c >> Shift).store_unaligned(out + i);
    }

    for (; i < n; ++i) {
        out[i] = static_cast<int32_t>(std::floor(v[i])) >> Shift;
    }
}

} // namespace Simd::Kernels
