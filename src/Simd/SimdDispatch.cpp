#include "Simd.hpp"
#include "../SpatialGrid.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#include <immintrin.h>
#endif

// Tables compiled by CMake. BLOKK_HAS_SIMD_<NAME> is defined for every instruction set that was built.
namespace Simd {
#ifdef BLOKK_HAS_SIMD_SSE2
namespace sse2 { const KernelTable& Table(); }
#endif
#ifdef BLOKK_HAS_SIMD_SSE4_1
namespace sse4_1 { const KernelTable& Table(); }
#endif
#ifdef BLOKK_HAS_SIMD_AVX
namespace avx { const KernelTable& Table(); }
#endif
#ifdef BLOKK_HAS_SIMD_AVX2
namespace avx2 { const KernelTable& Table(); }
#endif
#ifdef BLOKK_HAS_SIMD_AVX512F
namespace avx512f { const KernelTable& Table(); }
#endif
#ifdef BLOKK_HAS_SIMD_NEON64
namespace neon64 { const KernelTable& Table(); }
#endif

namespace {

void ApplyGravityScalar(float* vy, const float* scale, float g, float dt, float terminal, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) { const float v = vy[i] + g * scale[i] * dt; vy[i] = v < terminal ? v : terminal; }
}
void MoveAxisScalar(float* pos, const float* vel, float dt, uint32_t n) { for (uint32_t i = 0; i < n; ++i) pos[i] += vel[i] * dt; }
void AddScalar(const float* a, const float* b, float* out, uint32_t n) { for (uint32_t i = 0; i < n; ++i) out[i] = a[i] + b[i]; }
void ChunkCoordsScalar(const float* v, int32_t* out, uint32_t n) { for (uint32_t i = 0; i < n; ++i) out[i] = Chunk::Of(v[i]); }

const KernelTable kScalarTable{ "scalar", 1, &ApplyGravityScalar, &MoveAxisScalar, &AddScalar, &ChunkCoordsScalar };

struct Cpu { bool sse2{}, sse4_1{}, avx{}, avx2{}, avx512f{}, neon64{}; };


// Finds supported SIMD architectures
Cpu DetectCpu() {
    Cpu c;
#if defined(__aarch64__) || defined(_M_ARM64)
    c.neon64 = true; // mandatory on 64-bit ARM (Android arm64-v8a, Apple Silicon)
#elif defined(__x86_64__) || defined(__i386__)
    __builtin_cpu_init();
    c.sse2 = __builtin_cpu_supports("sse2");
    c.sse4_1 = __builtin_cpu_supports("sse4.1");
    c.avx = __builtin_cpu_supports("avx");
    c.avx2 = __builtin_cpu_supports("avx2");
    c.avx512f = __builtin_cpu_supports("avx512f");
#elif defined(_M_X64) || defined(_M_IX86)
    int r[4];
    __cpuid(r, 0);
    const int maxId = r[0];
    if (maxId >= 1) {
        __cpuid(r, 1);

        c.sse2 = (r[3] & (1 << 26)) != 0;
        c.sse4_1 = (r[2] & (1 << 19)) != 0;

        const bool osxsave = (r[2] & (1 << 27)) != 0;
        const bool hasAvx = (r[2] & (1 << 28)) != 0;
        bool avxOs{}, avx512Os{};

        if (osxsave && hasAvx) {
            const unsigned long long xcr0 = _xgetbv(0);
            avxOs = (xcr0 & 0x6) == 0x6;
            avx512Os = (xcr0 & 0xE6) == 0xE6;
        }

        c.avx = hasAvx && avxOs;
        if (maxId >= 7) {
            __cpuidex(r, 7, 0);
            c.avx2 = c.avx && (r[1] & (1 << 5)) != 0;
            c.avx512f = hasAvx && avx512Os && (r[1] & (1 << 16)) != 0;
        }
    }
#endif
    return c;
}

const KernelTable* g_forced = nullptr;

} // namespace

const KernelTable& Scalar() { return kScalarTable; }

std::vector<const KernelTable*> Available() {
    std::vector<const KernelTable*> out;
    [[maybe_unused]] const Cpu cpu = DetectCpu();
#ifdef BLOKK_HAS_SIMD_AVX512F
    if (cpu.avx512f) out.push_back(&avx512f::Table());
#endif
#ifdef BLOKK_HAS_SIMD_AVX2
    if (cpu.avx2) out.push_back(&avx2::Table());
#endif
#ifdef BLOKK_HAS_SIMD_AVX
    if (cpu.avx) out.push_back(&avx::Table());
#endif
#ifdef BLOKK_HAS_SIMD_SSE4_1
    if (cpu.sse4_1) out.push_back(&sse4_1::Table());
#endif
#ifdef BLOKK_HAS_SIMD_SSE2
    if (cpu.sse2) out.push_back(&sse2::Table());
#endif
#ifdef BLOKK_HAS_SIMD_NEON64
    if (cpu.neon64) out.push_back(&neon64::Table());
#endif
    out.push_back(&kScalarTable);
    return out;
}

const KernelTable& Active() {
    if (g_forced) return *g_forced;
    static const KernelTable* automatic = Available().front();
    return *automatic;
}

bool Select(const char* name) {
    if (!name) { g_forced = nullptr; return true; }

    for (const KernelTable* t : Available()) {
        if (std::strcmp(t->name, name) == 0) {
            g_forced = t; return true;
        }
    }
    return false;
}

} // namespace Simd
