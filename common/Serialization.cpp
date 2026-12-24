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

json::Value Pair(float a, float b) { json::Value v = json::Value::Array(); v.push(a); v.push(b); return v; }
bool ReadPair(const json::Value* v, float& a, float& b) {
    if (!v || !v->isArray() || v->size() < 2) return false;
    a = v->at(0).asFloat(); b = v->at(1).asFloat();
    return true;
}
int GetInt(const json::Value& o, const char* key, int def) { const json::Value* v = o.find(key); return v ? v->asInt(def) : def; }
float GetFloat(const json::Value& o, const char* key, float def) { const json::Value* v = o.find(key); return v ? v->asFloat(def) : def; }
bool GetBool(const json::Value& o, const char* key, bool def) { const json::Value* v = o.find(key); return v ? v->asBool(def) : def; }
std::string GetString(const json::Value& o, const char* key, const std::string& def = std::string()) { const json::Value* v = o.find(key); return v ? v->asString(def) : def; }

json::Value EntityToJson(const Entity& e) {
    json::Value o = json::Value::Object();
    o.set("id", static_cast<unsigned>(e.id));
    o.set("name", e.name);
    if (!e.active) o.set("active", false);
    o.set("position", Pair(e.position.x, e.position.y));
    if (e.velocity.x != 0.0f || e.velocity.y != 0.0f) o.set("velocity", Pair(e.velocity.x, e.velocity.y));
    if (e.body == BodyType::Dynamic) o.set("body", "dynamic");
    if (!e.animation.empty()) { o.set("animation", e.animation); if (e.frame != 0) o.set("frame", e.frame); }
    if (e.flipX) o.set("flipX", true);
    if (e.drawLayer != 3) o.set("drawLayer", e.drawLayer);
    if (e.hasHitbox) {
        json::Value h = json::Value::Object();
        h.set("x", e.hitbox.x); h.set("y", e.hitbox.y); h.set("w", e.hitbox.w); h.set("h", e.hitbox.h);
        o.set("hitbox", std::move(h));
    }
    if (e.trigger) o.set("trigger", true);
    if (e.oneWay) o.set("oneWay", true);
    if (e.layer != 0) o.set("layer", e.layer);
    if (e.gravityScale != 1.0f) o.set("gravityScale", e.gravityScale);
    if (!e.behavior.empty()) {
        o.set("behavior", e.behavior);
        json::Value p = json::Value::Object();
        for (const Param& q : e.params) { if (!q.text.empty()) p.set(q.key, q.text); else p.set(q.key, q.value); }
        o.set("params", std::move(p));
    }
    return o;
}

Entity EntityFromJson(const json::Value& o) {
    Entity e;
    e.id = static_cast<EntityId>(std::max(0, GetInt(o, "id", 0)));
    e.name = GetString(o, "name", "Entity");
    e.active = GetBool(o, "active", true);
    ReadPair(o.find("position"), e.position.x, e.position.y);
    ReadPair(o.find("velocity"), e.velocity.x, e.velocity.y);
    e.animation = GetString(o, "animation");
    e.frame = std::max(0, GetInt(o, "frame", 0));
    e.flipX = GetBool(o, "flipX", false);
    e.drawLayer = std::clamp(GetInt(o, "drawLayer", 3), 0, kSceneDrawLayers - 1);
    const std::string body = GetString(o, "body");
    if (!body.empty()) e.body = body == "dynamic" ? BodyType::Dynamic : BodyType::Static;
    else e.body = (e.velocity.x != 0.0f || e.velocity.y != 0.0f) ? BodyType::Dynamic : BodyType::Static;
    if (const json::Value* h = o.find("hitbox"); h && h->isObject()) {
        e.hasHitbox = true;
        e.hitbox.x = GetInt(*h, "x", 0); e.hitbox.y = GetInt(*h, "y", 0);
        e.hitbox.w = std::max(1, GetInt(*h, "w", 32)); e.hitbox.h = std::max(1, GetInt(*h, "h", 32));
    }
    e.trigger = GetBool(o, "trigger", false);
    e.oneWay = GetBool(o, "oneWay", false);
    e.layer = std::clamp(GetInt(o, "layer", 0), 0, kSceneCollisionLayers - 1);
    e.gravityScale = GetFloat(o, "gravityScale", 1.0f);
    e.behavior = GetString(o, "behavior");
    return e;
}

} // namespace

namespace Serialization {

bool SaveScene(const Scene& scene, const fs::path& path, std::string& err) {
    json::Value root = json::Value::Object();
    root.set("version", 2);
    root.set("name", scene.name);
    root.set("nextId", static_cast<unsigned>(scene.nextId));

    json::Value st = json::Value::Object();
    json::Value b = json::Value::Array();
    b.push(scene.settings.boundsX); b.push(scene.settings.boundsY); b.push(scene.settings.boundsW); b.push(scene.settings.boundsH);
    st.set("bounds", std::move(b));
    st.set("cameraZoom", scene.settings.cameraZoom);
    st.set("cameraSmoothing", scene.settings.cameraSmoothing);
    if (!scene.settings.music.empty()) st.set("music", scene.settings.music);
    root.set("settings", std::move(st));

    json::Value par = json::Value::Array();
    for (const ParallaxLayer& p : scene.parallax) {
        json::Value o = json::Value::Object();
        o.set("image", p.image);
        o.set("scroll", Pair(p.scrollX, p.scrollY));
        o.set("offset", Pair(p.offsetX, p.offsetY));
        o.set("repeatX", p.repeatX);
        if (!p.visible) o.set("visible", false);
        par.push(std::move(o));
    }
    root.set("parallax", std::move(par));

    json::Value layers = json::Value::Array();
    for (const TileLayer& t : scene.tileLayers) {
        json::Value o = json::Value::Object();
        o.set("name", t.name);
        o.set("tileset", t.tileset);
        o.set("tileSize", Pair(static_cast<float>(t.tileW), static_cast<float>(t.tileH)));
        o.set("size", Pair(static_cast<float>(t.cols), static_cast<float>(t.rows)));
        o.set("origin", Pair(static_cast<float>(t.originX), static_cast<float>(t.originY)));
        o.set("drawLayer", t.drawLayer);
        o.set("solid", t.solid);
        o.set("collisionLayer", t.collisionLayer);
        if (!t.visible) o.set("visible", false);
        json::Value rows = json::Value::Array();
        for (int y = 0; y < t.rows; ++y) {
            std::string row;
            for (int x = 0; x < t.cols; ++x) { if (x) row += ' '; row += std::to_string(t.At(x, y)); }
            rows.push(std::move(row));
        }
        o.set("data", std::move(rows));
        layers.push(std::move(o));
    }
    root.set("tileLayers", std::move(layers));

    json::Value objects = json::Value::Array();
    for (const Entity& e : scene.entities) objects.push(EntityToJson(e));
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
    s.name = GetString(root, "name", path.stem().string());

    if (const json::Value* st = root.find("settings"); st && st->isObject()) {
        if (const json::Value* b = st->find("bounds"); b && b->isArray() && b->size() >= 4) {
            s.settings.boundsX = b->at(0).asInt(); s.settings.boundsY = b->at(1).asInt();
            s.settings.boundsW = std::max(0, b->at(2).asInt()); s.settings.boundsH = std::max(0, b->at(3).asInt());
        }
        s.settings.cameraZoom = std::clamp(GetFloat(*st, "cameraZoom", 1.0f), 0.25f, 8.0f);
        s.settings.cameraSmoothing = std::max(0.0f, GetFloat(*st, "cameraSmoothing", 8.0f));
        s.settings.music = GetString(*st, "music");
    }
    if (const json::Value* par = root.find("parallax"); par && par->isArray()) {
        for (const json::Value& o : par->items()) {
            if (!o.isObject()) continue;
            ParallaxLayer p;
            p.image = GetString(o, "image");
            ReadPair(o.find("scroll"), p.scrollX, p.scrollY);
            ReadPair(o.find("offset"), p.offsetX, p.offsetY);
            p.repeatX = GetBool(o, "repeatX", true);
            p.visible = GetBool(o, "visible", true);
            s.parallax.push_back(std::move(p));
        }
    }
    if (const json::Value* layers = root.find("tileLayers"); layers && layers->isArray()) {
        for (const json::Value& o : layers->items()) {
            if (!o.isObject()) continue;
            TileLayer t;
            t.name = GetString(o, "name", "Tiles");
            t.tileset = GetString(o, "tileset");
            float a = 16, b = 16;
            if (ReadPair(o.find("tileSize"), a, b)) { t.tileW = std::max(1, static_cast<int>(a)); t.tileH = std::max(1, static_cast<int>(b)); }
            if (ReadPair(o.find("size"), a, b)) { t.cols = std::clamp(static_cast<int>(a), 1, 4096); t.rows = std::clamp(static_cast<int>(b), 1, 4096); }
            if (ReadPair(o.find("origin"), a, b)) { t.originX = static_cast<int>(a); t.originY = static_cast<int>(b); }
            t.drawLayer = std::clamp(GetInt(o, "drawLayer", 1), 0, kSceneDrawLayers - 1);
            t.solid = GetBool(o, "solid", false);
            t.collisionLayer = std::clamp(GetInt(o, "collisionLayer", 0), 0, kSceneCollisionLayers - 1);
            t.visible = GetBool(o, "visible", true);
            t.tiles.assign(static_cast<size_t>(t.cols) * static_cast<size_t>(t.rows), int16_t(-1));
            if (const json::Value* rows = o.find("data"); rows && rows->isArray()) {
                for (int y = 0; y < t.rows && static_cast<size_t>(y) < rows->size(); ++y) {
                    std::istringstream ss(rows->at(static_cast<size_t>(y)).asString());
                    for (int x = 0; x < t.cols; ++x) {
                        int v = -1;
                        if (!(ss >> v)) break;
                        t.tiles[static_cast<size_t>(y) * static_cast<size_t>(t.cols) + static_cast<size_t>(x)] = static_cast<int16_t>(std::clamp(v, -1, 32000));
                    }
                }
            }
            s.tileLayers.push_back(std::move(t));
        }
    }

    std::set<EntityId> used;
    EntityId maxId = 0;
    if (const json::Value* objs = root.find("objects"); objs && objs->isArray()) {
        for (const json::Value& o : objs->items()) {
            if (!o.isObject()) continue;
            Entity e = EntityFromJson(o);
            if (const json::Value* p = o.find("params"); p && p->isObject()) {
                for (size_t i = 0; i < p->size(); ++i) {
                    const json::Value& v = p->at(i);
                    Param q; q.key = p->keyAt(i);
                    if (v.isString()) q.text = v.asString(); else q.value = v.asFloat();
                    e.params.push_back(std::move(q));
                }
            }
            if (e.id == 0 || used.contains(e.id)) e.id = 0;
            else { used.insert(e.id); maxId = std::max(maxId, e.id); }
            s.entities.push_back(std::move(e));
        }
    }
    EntityId next = static_cast<EntityId>(std::max(1, GetInt(root, "nextId", 1)));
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
    root.set("version", 2);
    root.set("name", p.settings.name);
    root.set("assetRoot", "assets");
    root.set("startScene", p.startScene);

    json::Value window = json::Value::Object();
    window.set("width", p.settings.width); window.set("height", p.settings.height); window.set("fps", p.settings.fps);
    root.set("window", std::move(window));

    json::Value physics = json::Value::Object();
    physics.set("gravity", p.settings.gravity);
    physics.set("terminalVelocity", p.settings.terminalVelocity);
    json::Value layers = json::Value::Array();
    for (int i = 0; i < kSceneCollisionLayers; ++i) {
        json::Value l = json::Value::Object();
        l.set("name", p.settings.layerNames[i]);
        l.set("collidesWith", static_cast<int>(p.settings.layerMask[i]));
        layers.push(std::move(l));
    }
    physics.set("layers", std::move(layers));
    root.set("physics", std::move(physics));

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
        o.set("fps", a.fps);
        if (!a.loop) o.set("loop", false);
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
    p.settings.name = GetString(root, "name", file.stem().string());
    p.startScene = GetString(root, "startScene", p.startScene);
    if (const json::Value* w = root.find("window"); w && w->isObject()) {
        p.settings.width = std::max(16, GetInt(*w, "width", 800));
        p.settings.height = std::max(16, GetInt(*w, "height", 450));
        p.settings.fps = std::max(1, GetInt(*w, "fps", 60));
    }
    if (const json::Value* ph = root.find("physics"); ph && ph->isObject()) {
        p.settings.gravity = GetFloat(*ph, "gravity", p.settings.gravity);
        p.settings.terminalVelocity = std::max(1.0f, GetFloat(*ph, "terminalVelocity", p.settings.terminalVelocity));
        if (const json::Value* ls = ph->find("layers"); ls && ls->isArray()) {
            for (size_t i = 0; i < ls->size() && i < static_cast<size_t>(kSceneCollisionLayers); ++i) {
                const json::Value& l = ls->at(i);
                if (!l.isObject()) continue;
                p.settings.layerNames[i] = GetString(l, "name", p.settings.layerNames[i]);
                p.settings.layerMask[i] = static_cast<uint8_t>(std::clamp(GetInt(l, "collidesWith", 255), 0, 255));
            }
        }
    }
    if (const json::Value* e = root.find("editor"); e && e->isObject()) {
        p.settings.gridSize = std::max(1, GetInt(*e, "gridSize", 32));
        if (const json::Value* bg = e->find("background"); bg && bg->isArray() && bg->size() >= 3)
            for (size_t i = 0; i < 3; ++i) p.settings.background[i] = bg->at(i).asFloat();
    }
    if (const json::Value* anims = root.find("animations"); anims && anims->isArray()) {
        for (const json::Value& a : anims->items()) {
            if (!a.isObject() || !a.find("name")) continue;
            AnimationAsset asset;
            asset.name = GetString(a, "name");
            asset.fps = std::max(0.0f, GetFloat(a, "fps", 12.0f));
            asset.loop = GetBool(a, "loop", true);
            if (const json::Value* fr = a.find("frames"); fr && fr->isArray())
                for (const json::Value& f : fr->items()) asset.frames.push_back(f.asString());
            p.animations.push_back(std::move(asset));
        }
    }
    out = std::move(p);
    return true;
}

} // namespace Serialization
