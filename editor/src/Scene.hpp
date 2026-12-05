#pragma once
#include "Common.hpp"

// Editor-side document model. Deliberately independent from the engine's types: edit mode never touches an Engine.

using EntityId = uint32_t;

struct V2 {
    float x = 0, y = 0;
    bool operator==(const V2&) const = default;
};

struct HitBox {
    int x = 0, y = 0, w = 32, h = 32; // offset from the entity position, and size
    bool operator==(const HitBox&) const = default;
};

struct Entity {
    EntityId id = 0;
    std::string name = "Entity";
    bool active = true;
    V2 position;
    V2 velocity;
    std::string animation; // empty = no sprite
    int frame = 0;
    bool hasHitbox = false;
    HitBox hitbox;
    bool operator==(const Entity&) const = default;
};

struct Scene {
    std::string name = "Untitled";
    fs::path path; // empty until saved
    std::vector<Entity> entities;
    EntityId nextId = 1;
    bool dirty = false;

    Entity* Find(EntityId id) {
        for (Entity& e : entities) if (e.id == id) return &e;
        return nullptr;
    }
    const Entity* Find(EntityId id) const {
        for (const Entity& e : entities) if (e.id == id) return &e;
        return nullptr;
    }
    bool NameExists(const std::string& n) const {
        for (const Entity& e : entities) if (e.name == n) return true;
        return false;
    }
    std::string UniqueName(std::string base) const {
        // "Crate (3)" -> "Crate"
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
    std::vector<std::string> frames; // paths relative to the assets folder, '/' separators
};

struct ProjectSettings {
    std::string name = "Untitled Project";
    int width = 800, height = 450, fps = 60;
    int gridSize = 32;
    float background[3] = { 0.125f, 0.13f, 0.145f };
};

struct Project {
    fs::path root; // folder containing the .blokkproject file
    fs::path file;
    ProjectSettings settings;
    std::string startScene = "scenes/Main.blokkscene";
    std::vector<AnimationAsset> animations;

    fs::path AssetsDir() const { return root / "assets"; }
    fs::path ScenesDir() const { return root / "scenes"; }
    bool IsOpen() const { return !root.empty(); }
};
