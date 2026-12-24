#include "EditorState.hpp"
#include "Console.hpp"
#include "../../common/Serialization.hpp"

#include <array>
#include <fstream>
#include <zlib.h>

namespace {

// Writes a tiny flat-color PNG with a border and a highlight square, using zlib directly (stb_image is read-only).
void WritePng(const fs::path& path, int w, int h, Color border, Color fill, Color detail) {
    auto crc32_ = [](const std::vector<uint8_t>& d) { return crc32(0, d.data(), static_cast<uInt>(d.size())); };
    auto writeChunk = [&](std::ofstream& f, const char* tag, const std::vector<uint8_t>& data) {
        uint8_t len[4] = { static_cast<uint8_t>(data.size() >> 24), static_cast<uint8_t>(data.size() >> 16), static_cast<uint8_t>(data.size() >> 8), static_cast<uint8_t>(data.size()) };
        f.write(reinterpret_cast<const char*>(len), 4);
        std::vector<uint8_t> tagAndData(tag, tag + 4);
        tagAndData.insert(tagAndData.end(), data.begin(), data.end());
        f.write(reinterpret_cast<const char*>(tagAndData.data()), static_cast<std::streamsize>(tagAndData.size()));
        const uint32_t crc = crc32_(tagAndData);
        uint8_t c[4] = { static_cast<uint8_t>(crc >> 24), static_cast<uint8_t>(crc >> 16), static_cast<uint8_t>(crc >> 8), static_cast<uint8_t>(crc) };
        f.write(reinterpret_cast<const char*>(c), 4);
    };

    std::vector<std::array<Color, 3>> grid; // unused, kept simple below
    std::vector<uint8_t> raw;
    for (int y = 0; y < h; ++y) {
        raw.push_back(0); // filter: none
        for (int x = 0; x < w; ++x) {
            Color c = border;
            const bool insideFill = x >= 2 && x < w - 2 && y >= 2 && y < h - 2;
            const bool insideDetail = x >= 6 && x < 6 + std::min(8, w - 12) && y >= 6 && y < 6 + std::min(8, h - 12);
            if (insideDetail) c = detail; else if (insideFill) c = fill;
            raw.insert(raw.end(), { c.r, c.g, c.b, c.a });
        }
    }
    uLongf boundLen = compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> compressed(boundLen);
    compress(compressed.data(), &boundLen, raw.data(), static_cast<uLong>(raw.size()));
    compressed.resize(boundLen);

    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::binary);
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    f.write(reinterpret_cast<const char*>(sig), 8);
    std::vector<uint8_t> ihdr = {
        static_cast<uint8_t>(w >> 24), static_cast<uint8_t>(w >> 16), static_cast<uint8_t>(w >> 8), static_cast<uint8_t>(w),
        static_cast<uint8_t>(h >> 24), static_cast<uint8_t>(h >> 16), static_cast<uint8_t>(h >> 8), static_cast<uint8_t>(h),
        8, 6, 0, 0, 0
    };
    writeChunk(f, "IHDR", ihdr);
    writeChunk(f, "IDAT", compressed);
    writeChunk(f, "IEND", {});
}

std::string SanitizeName(std::string s) {
    for (char& c : s)
        if (std::string("\\/:*?\"<>|").find(c) != std::string::npos) c = '_';
    return s;
}

} // namespace

EditorState::~EditorState() {
    play.Stop();
    assets.Shutdown();
}

// ---- Project / scene IO ------------------------------------------------------------------------

bool EditorState::OpenProject(const fs::path& input) {
    StopPlay();
    std::error_code ec;
    fs::path file = input;
    if (fs::is_directory(input, ec)) {
        file.clear();
        for (const auto& entry : fs::directory_iterator(input, ec)) {
            if (entry.path().extension() == ".blokkproject") { file = entry.path(); break; }
        }
        if (file.empty()) {
            LogError("No .blokkproject file found in " + PathUtf8(input));
            return false;
        }
    }
    Project p;
    std::string err;
    if (!Serialization::LoadProject(p, file, err)) {
        LogError("Failed to open project: " + err);
        return false;
    }
    fs::create_directories(p.AssetsDir(), ec);
    fs::create_directories(p.ScenesDir(), ec);

    project = std::move(p);
    projectDirty = false;
    assets.Shutdown();
    assets.SetRoot(project.AssetsDir());
    assetsDirty = true;
    fitRequest = true;

    const fs::path start = project.root / PathFromUtf8(project.startScene);
    if (fs::exists(start, ec)) OpenScene(start);
    else NewScene();
    LogInfo("Opened project '" + project.settings.name + "'");
    return true;
}

bool EditorState::CreateProject(const fs::path& parentDir, const std::string& rawName) {
    const std::string name = SanitizeName(rawName);
    if (name.empty()) { LogError("Project name is empty"); return false; }
    const fs::path root = parentDir / PathFromUtf8(name);
    std::error_code ec;
    if (fs::exists(root / PathFromUtf8(name + ".blokkproject"), ec)) {
        LogError("A project named '" + name + "' already exists there");
        return false;
    }
    fs::create_directories(root / "assets" / "sprites", ec);
    fs::create_directories(root / "scenes", ec);
    if (ec) { LogError("Cannot create project folder: " + ec.message()); return false; }

    // Starter content so the first scene isn't empty.
    WritePng(root / "assets/sprites/player.png", 32, 32, Color{ 28, 62, 110, 255 }, Color{ 76, 154, 255, 255 }, Color{ 220, 235, 255, 255 });
    WritePng(root / "assets/sprites/crate.png", 32, 32, Color{ 110, 64, 20, 255 }, Color{ 214, 140, 56, 255 }, Color{ 245, 210, 150, 255 });

    Project p;
    p.root = root;
    p.file = root / PathFromUtf8(name + ".blokkproject");
    p.settings.name = name;
    p.animations.push_back({ "Player", { "sprites/player.png" } });
    p.animations.push_back({ "Crate", { "sprites/crate.png" } });

    Scene s;
    s.name = "Main";
    auto add = [&](const char* n, float x, float y, float vx, const char* anim) {
        Entity e;
        e.id = s.nextId++;
        e.name = n;
        e.position = { x, y };
        e.velocity = { vx, 0 };
        e.animation = anim;
        e.hasHitbox = true;
        e.hitbox = { 0, 0, 32, 32 };
        s.entities.push_back(e);
    };
    add("Player", 96, 160, 90, "Player");
    add("Crate", 352, 160, 0, "Crate");
    add("Crate (1)", 352, 192, 0, "Crate");

    std::string err;
    if (!Serialization::SaveScene(s, root / "scenes/Main.blokkscene", err) || !Serialization::SaveProject(p, err)) {
        LogError("Cannot write project: " + err);
        return false;
    }
    return OpenProject(p.file);
}

bool EditorState::OpenScene(const fs::path& file) {
    StopPlay();
    Scene s;
    std::string err;
    if (!Serialization::LoadScene(s, file, err)) {
        LogError("Failed to open scene: " + err);
        return false;
    }
    s.name = file.stem().string();
    scene = std::move(s);
    selected = 0;
    history.Reset(scene);
    m_pending = false;
    LogInfo("Opened scene '" + scene.name + "'");
    return true;
}

void EditorState::NewScene() {
    StopPlay();
    scene = Scene();
    selected = 0;
    history.Reset(scene);
    m_pending = false;
}

bool EditorState::SaveProject() {
    if (!project.IsOpen()) return false;
    std::string err;
    if (!Serialization::SaveProject(project, err)) { LogError("Save project failed: " + err); return false; }
    projectDirty = false;
    return true;
}

bool EditorState::SaveScene() {
    CommitPending(false);
    if (scene.path.empty()) return false;
    std::string err;
    if (!Serialization::SaveScene(scene, scene.path, err)) { LogError("Save failed: " + err); return true; }
    scene.dirty = false;
    if (projectDirty) SaveProject();
    LogInfo("Saved scene '" + scene.name + "'");
    return true;
}

bool EditorState::SaveSceneAs(const std::string& rawName) {
    const std::string name = SanitizeName(rawName);
    if (name.empty() || !project.IsOpen()) return false;
    scene.path = project.ScenesDir() / PathFromUtf8(name + ".blokkscene");
    scene.name = name;
    if (project.startScene.empty()) { project.startScene = "scenes/" + name + ".blokkscene"; projectDirty = true; }
    return SaveScene();
}

// ---- Editing -----------------------------------------------------------------------------------

void EditorState::MarkEdited(const char* label) {
    m_pending = true;
    m_pendingLabel = label;
}

void EditorState::CommitPending(bool interactionActive) {
    if (!m_pending || interactionActive) return;
    m_pending = false;
    if (history.Commit(scene, m_pendingLabel)) scene.dirty = true;
}

Entity& EditorState::CreateEntity(V2 pos, const std::string& baseName) {
    Entity e;
    e.id = scene.nextId++;
    e.name = scene.UniqueName(baseName);
    e.position = { std::round(pos.x), std::round(pos.y) };
    scene.entities.push_back(std::move(e));
    selected = scene.entities.back().id;
    MarkEdited("Create Entity");
    return scene.entities.back();
}

void EditorState::DeleteEntity(EntityId id) {
    const size_t before = scene.entities.size();
    std::erase_if(scene.entities, [id](const Entity& e) { return e.id == id; });
    if (scene.entities.size() != before) {
        if (selected == id) selected = 0;
        MarkEdited("Delete Entity");
    }
}

void EditorState::DuplicateEntity(EntityId id) {
    const Entity* src = scene.Find(id);
    if (!src) return;
    Entity copy = *src;
    copy.id = scene.nextId++;
    copy.name = scene.UniqueName(src->name);
    copy.position.x += 16;
    copy.position.y += 16;
    scene.entities.push_back(std::move(copy));
    selected = scene.entities.back().id;
    MarkEdited("Duplicate Entity");
}

void EditorState::Undo() {
    CommitPending(false);
    if (history.Undo(scene)) {
        scene.dirty = true;
        if (!scene.Find(selected)) selected = 0;
    }
}

void EditorState::Redo() {
    CommitPending(false);
    if (history.Redo(scene)) {
        scene.dirty = true;
        if (!scene.Find(selected)) selected = 0;
    }
}

// ---- Animations --------------------------------------------------------------------------------

AnimationAsset* EditorState::FindAnimation(const std::string& name) {
    for (AnimationAsset& a : project.animations) if (a.name == name) return &a;
    return nullptr;
}

const AnimationAsset* EditorState::FindAnimation(const std::string& name) const {
    for (const AnimationAsset& a : project.animations) if (a.name == name) return &a;
    return nullptr;
}

const Texture* EditorState::FrameTexture(const std::string& animation, int frame) const {
    if (animation.empty()) return nullptr;
    const AnimationAsset* a = FindAnimation(animation);
    if (!a || a->frames.empty()) return nullptr;
    const int idx = std::clamp(frame, 0, static_cast<int>(a->frames.size()) - 1);
    return assets.GetTexture(a->frames[static_cast<size_t>(idx)]);
}

AnimationAsset& EditorState::CreateAnimation(const std::string& baseName) {
    std::string name = baseName.empty() ? "Animation" : baseName;
    if (FindAnimation(name)) {
        for (int i = 1;; ++i) {
            std::string candidate = std::format("{} {}", baseName.empty() ? "Animation" : baseName, i);
            if (!FindAnimation(candidate)) { name = std::move(candidate); break; }
        }
    }
    project.animations.push_back({ name, {} });
    projectDirty = true;
    return project.animations.back();
}

std::string EditorState::EnsureAnimationForImage(const std::string& imageRel) {
    for (const AnimationAsset& a : project.animations)
        if (a.frames.size() == 1 && a.frames[0] == imageRel) return a.name;
    AnimationAsset& a = CreateAnimation(PathFromUtf8(imageRel).stem().string());
    a.frames.push_back(imageRel);
    return a.name;
}

bool EditorState::RenameAnimation(const std::string& from, const std::string& to) {
    if (to.empty() || from == to || FindAnimation(to)) return false;
    AnimationAsset* a = FindAnimation(from);
    if (!a) return false;
    a->name = to;
    for (Entity& e : scene.entities) if (e.animation == from) e.animation = to;
    projectDirty = true;
    MarkEdited("Rename Animation");
    return true;
}

void EditorState::DeleteAnimation(const std::string& name) {
    std::erase_if(project.animations, [&](const AnimationAsset& a) { return a.name == name; });
    projectDirty = true; // entities keep the dangling name and show a placeholder
}

// ---- Play mode ---------------------------------------------------------------------------------

bool EditorState::StartPlay() {
    if (mode != PlayMode::Stopped) return true;
    CommitPending(false);
    std::string err;
    if (!play.Start(scene, project, renderer, err)) {
        LogError("Cannot enter Play mode: " + err);
        return false;
    }
    mode = PlayMode::Playing;
    m_renderOnce = true;
    focusWindowRequest = "Game";
    LogInfo(std::format("Play mode: {} object(s)", play.ObjectCount()));
    return true;
}

void EditorState::StopPlay() {
    if (mode == PlayMode::Stopped) return;
    play.Stop();
    mode = PlayMode::Stopped;
    focusWindowRequest = "Scene";
}

void EditorState::TogglePause() {
    if (mode == PlayMode::Playing) mode = PlayMode::Paused;
    else if (mode == PlayMode::Paused) mode = PlayMode::Playing;
}

void EditorState::StepPlay() {
    if (mode == PlayMode::Stopped) {
        if (!StartPlay()) return;
        mode = PlayMode::Paused;
    }
    if (mode == PlayMode::Paused) {
        if (!play.Step(1.0f / static_cast<float>(std::max(1, project.settings.fps)))) { StopPlay(); return; }
        m_renderOnce = true;
    }
}

void EditorState::Update(float dt, bool focused) {
    // Like Unity: re-read assets when the editor window regains focus.
    if (focused && !m_wasFocused) {
        assets.ReloadTextures();
        assetsDirty = true;
    }
    m_wasFocused = focused;

    if (mode == PlayMode::Playing && !play.Step(dt)) StopPlay();
}
