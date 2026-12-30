// Compiled once for every instruction set listed in BLOKK_SIMD_TARGETS, each time with
//   BLOKK_SIMD_NS   = the namespace name (avx2, sse2, neon64, ...)
//   BLOKK_SIMD_ARCH = the xsimd architecture type
// and that instruction set's compiler flags. Without those definitions this file compiles to nothing.
#ifdef BLOKK_SIMD_ARCH

#include "Simd.hpp"
#include "SimdKernels.hpp"
#include "../SpatialGrid.hpp"

#define BLOKK_STR2(x) #x
#define BLOKK_STR(x) BLOKK_STR2(x)

namespace Simd::BLOKK_SIMD_NS {
namespace {
using Arch = ::xsimd::BLOKK_SIMD_ARCH;
void ApplyGravity(float* vy, const float* scale, float g, float dt, float terminal, uint32_t n) { Kernels::ApplyGravity<Arch>(vy, scale, g, dt, terminal, n); }
void MoveAxis(float* pos, const float* vel, float dt, uint32_t n) { Kernels::MoveAxis<Arch>(pos, vel, dt, n); }
void Add(const float* a, const float* b, float* out, uint32_t n) { Kernels::Add<Arch>(a, b, out, n); }
void ChunkCoords(const float* v, int32_t* out, uint32_t n) { Kernels::ChunkCoords<Arch, Chunk::kShift>(v, out, n); }
} // namespace

const KernelTable& Table() {
    static const KernelTable table{ BLOKK_STR(BLOKK_SIMD_NS), static_cast<int>(::xsimd::batch<float, Arch>::size), &ApplyGravity, &MoveAxis, &Add, &ChunkCoords };
    return table;
}
} // namespace Simd::BLOKK_SIMD_NS

#endif // BLOKK_SIMD_ARCH