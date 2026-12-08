#include "Serialization.hpp"
#include "Json.hpp"

#include <fstream>
#include <set>
#include <sstream>

namespace {

bool ReadFile(const fs::path& path, std::string& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "Cannot open " + PathUtf8(path); return false; }
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool WriteFile(const fs::path& path, const std::string& text, std::string& err) {
    std::error_code ec;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) { err = "Cannot write " + PathUtf8(path); return false; }
    f << text;
    if (!f.good()) { err = "Write failed for " + PathUtf8(path); return false; }
    return true;
}

json::Value PairToJson(float a, float b) {
    json::Value v = json::Value::Array();
    v.push(a);
    v.push(b);
    return v;
}

bool ReadPair(const json::Value* v, float& a, float& b) {
    if (!v || !v->isArray() || v->size() < 2) return false;
    a = v->at(0).asFloat();
    b = v->at(1).asFloat();
    return true;
}

} // namespace

namespace Serialization {

bool SaveScene(const Scene& scene, const fs::path& path, std::string& err) {
    json::Value root = json::Value::Object();
    root.set("version", 1);
    root.set("name", scene.name);
    root.set("nextId", static_cast<unsigned>(scene.nextId));

    json::Value objects = json::Value::Array();
    for (const Entity& e : scene.entities) {
        json::Value o = json::Value::Object();
        o.set("id", static_cast<unsigned>(e.id));
        o.set("name", e.name);
        if (!e.active) o.set("active", false);
        o.set("position", PairToJson(e.position.x, e.position.y));
        if (e.velocity.x != 0.0f || e.velocity.y != 0.0f) o.set("velocity", PairToJson(e.velocity.x, e.velocity.y));
        if (!e.animation.empty()) {
            o.set("animation", e.animation);
            o.set("frame", e.frame);
        }
        if (e.hasHitbox) {
            json::Value h = json::Value::Object();
            h.set("x", e.hitbox.x);
            h.set("y", e.hitbox.y);
            h.set("w", e.hitbox.w);
            h.set("h", e.hitbox.h);
            o.set("hitbox", std::move(h));
        }
        objects.push(std::move(o));
    }
    root.set("objects", std::move(objects));
    return WriteFile(path, root.dump(), err);
}

bool LoadScene(Scene& out, const fs::path& path, std::string& err) {
    std::string text;
    if (!ReadFile(path, text, err)) return false;
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, perr)) { err = PathUtf8(path.filename()) + ": " + perr; return false; }
    if (!root.isObject()) { err = "Scene file is not a JSON object"; return false; }

    Scene s;
    s.name = root.find("name") ? root.find("name")->asString("Untitled") : path.stem().string();
    std::set<EntityId> used;
    EntityId maxId = 0;
    if (const json::Value* objs = root.find("objects"); objs && objs->isArray()) {
        for (const json::Value& o : objs->items()) {
            if (!o.isObject()) continue;
            Entity e;
            e.id = o.find("id") ? static_cast<EntityId>(o.find("id")->asInt(0)) : 0;
            e.name = o.find("name") ? o.find("name")->asString("Entity") : "Entity";
            e.active = o.find("active") ? o.find("active")->asBool(true) : true;
            ReadPair(o.find("position"), e.position.x, e.position.y);
            ReadPair(o.find("velocity"), e.velocity.x, e.velocity.y);
            e.animation = o.find("animation") ? o.find("animation")->asString() : "";
            e.frame = o.find("frame") ? std::max(0, o.find("frame")->asInt(0)) : 0;
            if (const json::Value* h = o.find("hitbox"); h && h->isObject()) {
                e.hasHitbox = true;
                e.hitbox.x = h->find("x") ? h->find("x")->asInt() : 0;
                e.hitbox.y = h->find("y") ? h->find("y")->asInt() : 0;
                e.hitbox.w = std::max(1, h->find("w") ? h->find("w")->asInt(32) : 32);
                e.hitbox.h = std::max(1, h->find("h") ? h->find("h")->asInt(32) : 32);
            }
            if (e.id == 0 || used.contains(e.id)) e.id = 0; // fixed up below
            else { used.insert(e.id); maxId = std::max(maxId, e.id); }
            s.entities.push_back(std::move(e));
        }
    }
    EntityId next = root.find("nextId") ? static_cast<EntityId>(root.find("nextId")->asInt(1)) : 1;
    next = std::max(next, maxId + 1);
    for (Entity& e : s.entities) if (e.id == 0) e.id = next++;
    s.nextId = next;
    s.path = path;
    s.dirty = false;
    out = std::move(s);
    return true;
}

bool SaveProject(const Project& p, std::string& err) {
    json::Value root = json::Value::Object();
    root.set("version", 1);
    root.set("name", p.settings.name);
    root.set("assetRoot", "assets");
    root.set("startScene", p.startScene);

    json::Value window = json::Value::Object();
    window.set("width", p.settings.width);
    window.set("height", p.settings.height);
    window.set("fps", p.settings.fps);
    root.set("window", std::move(window));

    json::Value editor = json::Value::Object();
    editor.set("gridSize", p.settings.gridSize);
    json::Value bg = json::Value::Array();
    for (float c : p.settings.background) bg.push(c);
    editor.set("background", std::move(bg));
    root.set("editor", std::move(editor));

    json::Value anims = json::Value::Array();
    for (const AnimationAsset& a : p.animations) {
        json::Value o = json::Value::Object();
        o.set("name", a.name);
        json::Value frames = json::Value::Array();
        for (const std::string& f : a.frames) frames.push(f);
        o.set("frames", std::move(frames));
        anims.push(std::move(o));
    }
    root.set("animations", std::move(anims));
    return WriteFile(p.file, root.dump(), err);
}

bool LoadProject(Project& out, const fs::path& file, std::string& err) {
    std::string text;
    if (!ReadFile(file, text, err)) return false;
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, perr)) { err = PathUtf8(file.filename()) + ": " + perr; return false; }
    if (!root.isObject()) { err = "Project file is not a JSON object"; return false; }

    Project p;
    p.file = file;
    p.root = file.parent_path();
    p.settings.name = root.find("name") ? root.find("name")->asString("Untitled Project") : file.stem().string();
    p.startScene = root.find("startScene") ? root.find("startScene")->asString(p.startScene) : p.startScene;
    if (const json::Value* w = root.find("window"); w && w->isObject()) {
        p.settings.width = std::max(16, w->find("width") ? w->find("width")->asInt(800) : 800);
        p.settings.height = std::max(16, w->find("height") ? w->find("height")->asInt(450) : 450);
        p.settings.fps = std::max(1, w->find("fps") ? w->find("fps")->asInt(60) : 60);
    }
    if (const json::Value* e = root.find("editor"); e && e->isObject()) {
        p.settings.gridSize = std::max(1, e->find("gridSize") ? e->find("gridSize")->asInt(32) : 32);
        if (const json::Value* bg = e->find("background"); bg && bg->isArray() && bg->size() >= 3)
            for (size_t i = 0; i < 3; ++i) p.settings.background[i] = bg->at(i).asFloat();
    }
    if (const json::Value* anims = root.find("animations"); anims && anims->isArray()) {
        for (const json::Value& a : anims->items()) {
            if (!a.isObject() || !a.find("name")) continue;
            AnimationAsset asset;
            asset.name = a.find("name")->asString();
            if (const json::Value* fr = a.find("frames"); fr && fr->isArray())
                for (const json::Value& f : fr->items()) asset.frames.push_back(f.asString());
            p.animations.push_back(std::move(asset));
        }
    }
    out = std::move(p);
    return true;
}

} // namespace Serialization
