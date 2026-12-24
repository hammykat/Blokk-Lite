#pragma once
#include <cstdint>
#include <vector>

// Vector kernels used by the physics step, compiled once per instruction set (see CMakeLists.txt, BLOKK_SIMD_TARGETS)
// and chosen at runtime from what the CPU supports.
namespace Simd {

struct KernelTable {
    const char* name;
    int width;
    void (*applyGravity)(float* vy, const float* scale, float gravity, float dt, float terminal, uint32_t n);
    void (*moveAxis)(float* pos, const float* vel, float dt, uint32_t n);
    void (*add)(const float* a, const float* b, float* out, uint32_t n);
    void (*chunkCoords)(const float* v, int32_t* out, uint32_t n);
};

const KernelTable& Scalar();
std::vector<const KernelTable*> Available();
const KernelTable& Active();
bool Select(const char* name); // "scalar", "sse2", "sse4_1", "avx", "avx2", "avx512f", "neon64"; nullptr = automatic

} // namespace Simd
