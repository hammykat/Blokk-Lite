#include "TestFramework.hpp"
#include "../common/Tilemap.hpp"

TEST(merge_tiles_combines_a_solid_rectangle) {
    TileLayer layer; layer.cols = 4; layer.rows = 3;
    layer.tiles.assign(12, -1);
    for (int y = 0; y < 3; ++y) for (int x = 0; x < 4; ++x) layer.Set(x, y, 1);
    std::vector<TileRect> rects = MergeTiles(layer);
    CHECK(rects.size() == 1);
    CHECK(rects[0].x == 0 && rects[0].y == 0 && rects[0].w == 4 && rects[0].h == 3);
}
TEST(merge_tiles_keeps_an_l_shape_as_two_rects) {
    TileLayer layer; layer.cols = 3; layer.rows = 2;
    layer.tiles.assign(6, -1);
    layer.Set(0, 0, 1); layer.Set(1, 0, 1); layer.Set(2, 0, 1); layer.Set(0, 1, 1);
    CHECK(MergeTiles(layer).size() == 2);
}
TEST(entity_unique_name_increments_a_counter) {
    Scene s;
    Entity a; a.id = s.nextId++; a.name = "Crate";
    s.entities.push_back(a);
    CHECK(s.UniqueName("Crate") == "Crate (1)");
}
