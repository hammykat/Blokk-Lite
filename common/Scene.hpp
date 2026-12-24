#pragma once
#include "Base.hpp"

// The document model shared by the editor (edits it), the serializer (saves it) and the game runtime (plays it).
// It is deliberately independent from the engine's types.

using EntityId = uint32_t;

struct V2 {
    float x = 0, y = 0;
    bool operator==(const V2&) const = default;
};

struct HitBox {
    int x = 0, y = 0, w = 32, h = 32;
    bool operator==(const HitBox&) const = default;
};

enum class BodyType : uint8_t { Static, Dynamic };

struct Param {
    std::string key;
    float value = 0.0f;
    std::string text;
    bool operator==(const Param&) const = default;
};

inline constexpr int kSceneDrawLayers = 8;
inline constexpr int kSceneCollisionLayers = 8;

struct Entity {
    EntityId id = 0;
    std::string name = "Entity";
    bool active = true;
    V2 position;
    V2 velocity;

    std::string animation;
    int frame = 0;
    bool flipX = false;
    int drawLayer = 3;

    BodyType body = BodyType::Static;
    bool hasHitbox = false;
    HitBox hitbox;
    bool trigger = false;
    bool oneWay = false;
    int layer = 0;
    float gravityScale = 1.0f;

    std::string behavior;
    std::vector<Param> params;

    float Num(const std::string& key, float def = 0.0f) const {
        for (const Param& p : params) if (p.key == key) return p.value;
        return def;
    }
    std::string Text(const std::string& key, const std::string& def = std::string()) const {
        for (const Param& p : params) if (p.key == key) return p.text;
        return def;
    }
    void SetNum(const std::string& key, float v) {
        for (Param& p : params) if (p.key == key) { p.value = v; return; }
        params.push_back(Param{ key, v, {} });
    }
    void SetText(const std::string& key, const std::string& t) {
        for (Param& p : params) if (p.key == key) { p.text = t; return; }
        params.push_back(Param{ key, 0.0f, t });
    }

    bool operator==(const Entity&) const = default;
};

struct TileLayer {
    std::string name = "Tiles";
    std::string tileset;
    int tileW = 16, tileH = 16;
    int cols = 64, rows = 36;
    int originX = 0, originY = 0;
    int drawLayer = 1;
    bool solid = false;
    int collisionLayer = 0;
    bool visible = true;
    std::vector<int16_t> tiles; // cols*rows, row-major, -1 = empty

    int16_t At(int x, int y) const {
        if (x < 0 || y < 0 || x >= cols || y >= rows) return -1;
        const size_t i = static_cast<size_t>(y) * static_cast<size_t>(cols) + static_cast<size_t>(x);
        return i < tiles.size() ? tiles[i] : int16_t(-1);
    }
    bool Set(int x, int y, int16_t v) {
        if (x < 0 || y < 0 || x >= cols || y >= rows) return false;
        EnsureSize();
        int16_t& t = tiles[static_cast<size_t>(y) * static_cast<size_t>(cols) + static_cast<size_t>(x)];
        if (t == v) return false;
        t = v;
        return true;
    }
    void EnsureSize() {
        if (tiles.size() != static_cast<size_t>(cols) * static_cast<size_t>(rows)) tiles.resize(static_cast<size_t>(cols) * static_cast<size_t>(rows), int16_t(-1));
    }
    void Resize(int newCols, int newRows) {
        newCols = std::max(1, newCols);
        newRows = std::max(1, newRows);
        std::vector<int16_t> n(static_cast<size_t>(newCols) * static_cast<size_t>(newRows), int16_t(-1));
        for (int y = 0; y < std::min(rows, newRows); ++y)
            for (int x = 0; x < std::min(cols, newCols); ++x) n[static_cast<size_t>(y) * static_cast<size_t>(newCols) + static_cast<size_t>(x)] = At(x, y);
        cols = newCols; rows = newRows; tiles = std::move(n);
    }
    bool operator==(const TileLayer&) const = default;
};

struct ParallaxLayer {
    std::string image;
    float scrollX = 0.5f, scrollY = 0.0f;
    float offsetX = 0, offsetY = 0;
    bool repeatX = true;
    bool visible = true;
    bool operator==(const ParallaxLayer&) const = default;
};

struct SceneSettings {
    int boundsX = 0, boundsY = 0, boundsW = 0, boundsH = 0;
    float cameraZoom = 1.0f;
    float cameraSmoothing = 8.0f;
    std::string music;
    bool operator==(const SceneSettings&) const = default;
};

struct SceneContent {
    std::vector<Entity> entities;
    EntityId nextId = 1;
    std::vector<TileLayer> tileLayers;
    std::vector<ParallaxLayer> parallax;
    SceneSettings settings;
    bool operator==(const SceneContent&) const = default;
};

struct Scene : SceneContent {
    std::string name = "Untitled";
    fs::path path;
    bool dirty = false;

    Entity* Find(EntityId id) {
        for (Entity& e : entities) if (e.id == id) return &e;
        return nullptr;
    }
    const Entity* Find(EntityId id) const {
        for (const Entity& e : entities) if (e.id == id) return &e;
        return nullptr;
    }
    const Entity* FindByName(const std::string& n) const {
        for (const Entity& e : entities) if (e.name == n) return &e;
        return nullptr;
    }
    bool NameExists(const std::string& n) const { return FindByName(n) != nullptr; }
    std::string UniqueName(std::string base) const {
        if (base.size() > 4 && base.back() == ')') {
            const size_t open = base.rfind(" (");
            if (open != std::string::npos) {
                bool digits = base.size() - open > 3;
                for (size_t i = open + 2; i + 1 < base.size(); ++i) digits = digits && std::isdigit(static_cast<unsigned char>(base[i]));
                if (digits) base.erase(open);
            }
        }
        if (!NameExists(base)) return base;
        for (int i = 1;; ++i) {
            std::string n = std::format("{} ({})", base, i);
            if (!NameExists(n)) return n;
        }
    }
};

struct AnimationAsset {
    std::string name;
    std::vector<std::string> frames;
    float fps = 12.0f;
    bool loop = true;
};

struct ProjectSettings {
    std::string name = "Untitled Project";
    int width = 800, height = 450, fps = 60;
    int gridSize = 32;
    float background[3] = { 0.125f, 0.13f, 0.145f };
    float gravity = 1800.0f;
    float terminalVelocity = 900.0f;
    std::string layerNames[kSceneCollisionLayers] = { "World", "Player", "Enemy", "Hazard", "Pickup", "Trigger", "Layer 6", "Layer 7" };
    uint8_t layerMask[kSceneCollisionLayers] = { 255, 255, 255, 255, 255, 255, 255, 255 };
};

struct Project {
    fs::path root;
    fs::path file;
    ProjectSettings settings;
    std::string startScene = "scenes/Main.blokkscene";
    std::vector<AnimationAsset> animations;

    fs::path AssetsDir() const { return root / "assets"; }
    fs::path ScenesDir() const { return root / "scenes"; }
    bool IsOpen() const { return !root.empty(); }
    const AnimationAsset* FindAnimation(const std::string& n) const {
        for (const AnimationAsset& a : animations) if (a.name == n) return &a;
        return nullptr;
    }
};
