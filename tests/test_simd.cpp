#include "TestFramework.hpp"
#include "../src/Simd/Simd.hpp"
#include "../src/SpatialGrid.hpp"
#include <cstdlib>
#include <vector>

TEST(scalar_matches_every_compiled_kernel) {
    const int n = 37;
    std::vector<float> a(n), b(n), scale(n);
    std::srand(1234);
    for (int i = 0; i < n; ++i) {
        a[i] = static_cast<float>(std::rand() % 2000 - 1000) * 0.1f;
        b[i] = static_cast<float>(std::rand() % 2000 - 1000) * 0.1f;
        scale[i] = static_cast<float>(std::rand() % 100) * 0.01f;
    }
    const Simd::KernelTable& ref = Simd::Scalar();
    for (const Simd::KernelTable* t : Simd::Available()) {
        std::vector<float> rPos = a, rVel = b, rOut(n), rGrav = b;
        std::vector<float> tPos = a, tVel = b, tOut(n), tGrav = b;
        std::vector<int32_t> rChunk(n), tChunk(n);
        ref.applyGravity(rGrav.data(), scale.data(), 900.0f, 1.0f / 60.0f, 500.0f, n);
        t->applyGravity(tGrav.data(), scale.data(), 900.0f, 1.0f / 60.0f, 500.0f, n);
        ref.moveAxis(rPos.data(), rVel.data(), 1.0f / 60.0f, n);
        t->moveAxis(tPos.data(), tVel.data(), 1.0f / 60.0f, n);
        ref.add(a.data(), b.data(), rOut.data(), n);
        t->add(a.data(), b.data(), tOut.data(), n);
        ref.chunkCoords(a.data(), rChunk.data(), n);
        t->chunkCoords(a.data(), tChunk.data(), n);
        for (int i = 0; i < n; ++i) {
            CHECK_NEAR(rGrav[i], tGrav[i], 1e-3);
            CHECK_NEAR(rPos[i], tPos[i], 1e-3);
            CHECK_NEAR(rOut[i], tOut[i], 1e-5);
            CHECK(rChunk[i] == tChunk[i]);
        }
    }
}

TEST(gravity_clamps_to_terminal_velocity) {
    std::vector<float> vy{ 0.0f }, scale{ 1.0f };
    const Simd::KernelTable& k = Simd::Active();
    for (int i = 0; i < 1000; ++i) k.applyGravity(vy.data(), scale.data(), 2000.0f, 1.0f / 60.0f, 500.0f, 1);
    CHECK_NEAR(vy[0], 500.0, 1e-3);
}

TEST(chunk_coords_negative_values_round_toward_negative_infinity) {
    // G8 regression: negative-position objects used to land in the wrong chunk.
    std::vector<float> v{ -1.0f, -0.001f, -512.0f, -513.0f, 0.0f, 511.0f, 512.0f };
    std::vector<int32_t> out(v.size());
    Simd::Active().chunkCoords(v.data(), out.data(), static_cast<uint32_t>(v.size()));
    CHECK(out[0] == -1); CHECK(out[1] == -1); CHECK(out[2] == -1); CHECK(out[3] == -2);
    CHECK(out[4] == 0); CHECK(out[5] == 0); CHECK(out[6] == 1);
}

TEST(spatial_grid_reuses_memory_across_clear) {
    SpatialGrid grid;
    grid.Insert(0, 0, 5); grid.Insert(0, 0, 6); grid.Insert(1, 0, 7);
    CHECK(grid.Find(0, 0) != nullptr);
    CHECK(grid.Find(0, 0)->size() == 2);
    CHECK(grid.Find(2, 2) == nullptr);
    grid.Clear();
    CHECK(grid.Find(0, 0) == nullptr);
    grid.Insert(3, -3, 9);
    CHECK(grid.Find(3, -3)->size() == 1);
    CHECK((*grid.Find(3, -3))[0] == 9);
}
