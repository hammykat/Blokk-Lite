#include "TestFramework.hpp"
#include "../src/Engine.hpp"
#include "../src/GameObject.hpp"
#include <filesystem>
#include <fstream>
#include <zlib.h>
#include <vector>

namespace {
// Animations need a renderer to upload textures to. SDL_VIDEODRIVER=dummy (set by the test runner) gives us a real,
// invisible window and a software renderer, so animation logic can be tested without a real display.
EngineConfig Testable() { EngineConfig c; c.width = 64; c.height = 64; c.vsync = false; return c; }
void WriteChunk(std::ofstream& f, const char* tag, const std::vector<uint8_t>& data) {
    uint8_t len[4] = { static_cast<uint8_t>(data.size() >> 24), static_cast<uint8_t>(data.size() >> 16), static_cast<uint8_t>(data.size() >> 8), static_cast<uint8_t>(data.size()) };
    f.write(reinterpret_cast<const char*>(len), 4);
    std::vector<uint8_t> tagAndData(tag, tag + 4);
    tagAndData.insert(tagAndData.end(), data.begin(), data.end());
    f.write(reinterpret_cast<const char*>(tagAndData.data()), 4);
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    const uint32_t crc = crc32(0, tagAndData.data(), static_cast<uInt>(tagAndData.size()));
    uint8_t crcBytes[4] = { static_cast<uint8_t>(crc >> 24), static_cast<uint8_t>(crc >> 16), static_cast<uint8_t>(crc >> 8), static_cast<uint8_t>(crc) };
    f.write(reinterpret_cast<const char*>(crcBytes), 4);
}

// Writes a real, valid 2x2 RGBA8 PNG (built with zlib, not hand-typed bytes) so stb_image can decode it genuinely.
void WriteTestImage(const std::filesystem::path& path) {
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(sig), 8);

    std::vector<uint8_t> ihdr = { 0, 0, 0, 2, 0, 0, 0, 2, 8, 6, 0, 0, 0 }; // 2x2, 8-bit, RGBA
    WriteChunk(f, "IHDR", ihdr);

    std::vector<uint8_t> raw; // one filter byte (0) + 4 bytes RGBA per pixel, per row
    for (int y = 0; y < 2; ++y) {
        raw.push_back(0);
        for (int x = 0; x < 2; ++x) { raw.push_back(200); raw.push_back(80); raw.push_back(40); raw.push_back(255); }
    }
    uLongf boundLen = compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> compressed(boundLen);
    compress(compressed.data(), &boundLen, raw.data(), static_cast<uLong>(raw.size()));
    compressed.resize(boundLen);
    WriteChunk(f, "IDAT", compressed);
    WriteChunk(f, "IEND", {});
}
} // namespace

TEST(texture_load_failure_throws) {
    Engine engine(Testable());
    bool threw = false;
    try { engine.CreateAnimation({ "this_file_does_not_exist_12345.png" }, "Missing"); }
    catch (const std::exception&) { threw = true; }
    CHECK(threw);
    CHECK(engine.GetAnimationIndex("Missing") == UINT32_MAX);
}

TEST(frame_count_is_recorded_correctly) {
    // Regression: frame count used to be read after the frame vector was moved from (always 0).
    const auto dir = std::filesystem::temp_directory_path() / "blokk_test_anim";
    std::filesystem::create_directories(dir);
    WriteTestImage(dir / "a.png"); WriteTestImage(dir / "b.png");
    Engine engine(Testable());
    engine.CreateAnimation({ dir / "a.png", dir / "b.png" }, "Walk", 10.0f, true);
    CHECK(engine.GetAnimationFrameCount(engine.GetAnimationIndex("Walk")) == 2);
}

TEST(g4_animation_advances_by_its_own_fps_not_display_rate) {
    const auto dir = std::filesystem::temp_directory_path() / "blokk_test_anim2";
    std::filesystem::create_directories(dir);
    WriteTestImage(dir / "a.png"); WriteTestImage(dir / "b.png"); WriteTestImage(dir / "c.png");
    Engine engine(Testable());
    engine.CreateAnimation({ dir / "a.png", dir / "b.png", dir / "c.png" }, "Spin", 2.0f, true); // 2 fps = 0.5s/frame
    ObjectCreationData cd{ .position = { 0, 0 }, .animationName = "Spin" };
    GameObject<ObjectType::Static> obj(cd);
    // 51, not exactly 50: summing 0.01f fifty times can land a hair under 0.5 due to float rounding, which would
    // leave the frame one step behind at the exact boundary - a test precision issue, not an engine one.
    for (int i = 0; i < 51; ++i) engine.Update(0.01f);
    CHECK(obj.GetFrameNumber() == 1);
    for (int i = 0; i < 51; ++i) engine.Update(0.01f);
    CHECK(obj.GetFrameNumber() == 2);
}

TEST(non_looping_animation_stops_on_the_last_frame) {
    const auto dir = std::filesystem::temp_directory_path() / "blokk_test_anim3";
    std::filesystem::create_directories(dir);
    WriteTestImage(dir / "a.png"); WriteTestImage(dir / "b.png");
    Engine engine(Testable());
    engine.CreateAnimation({ dir / "a.png", dir / "b.png" }, "Once", 10.0f, false);
    ObjectCreationData cd{ .position = { 0, 0 }, .animationName = "Once" };
    GameObject<ObjectType::Static> obj(cd);
    for (int i = 0; i < 300; ++i) engine.Update(1.0f / 60.0f);
    CHECK(obj.GetFrameNumber() == 1);
    CHECK(obj.IsAnimationFinished());
}
