#pragma once
#include "Assets.hpp"
#include "History.hpp"
#include "PlaySession.hpp"
#include "../../common/Scene.hpp"

enum class Tool { Hand, Move, Hitbox };
enum class PlayMode { Stopped, Playing, Paused };

struct ViewOptions {
    bool grid = true;
    bool hitboxes = true;
    bool chunks = false;
    bool gameBounds = true;
    bool snap = false;
};

// Everything the panels share. Panels read and modify this; they never own document data themselves.
class EditorState {
public:
    ~EditorState();

    // Document
    Project project;
    Scene scene;
    History history;
    AssetRegistry assets;
    PlaySession play;
    SDL_Renderer* renderer = nullptr; // set once by EditorApp; shared by the editor UI and Play mode

    // Editor state
    EntityId selected = 0;
    Tool tool = Tool::Move;
    PlayMode mode = PlayMode::Stopped;
    ViewOptions view;
    V2 viewCenter;                 // world position at the center of the Scene view
    EntityId frameRequest = 0;     // Scene view: center on this entity
    bool fitRequest = false;       // Scene view: fit the game area
    bool projectDirty = false;
    bool assetsDirty = true;       // Project panel: rescan the folder
    fs::path openSceneRequest;     // set by the Project panel, handled by the app (unsaved-changes prompt)
    std::string focusWindowRequest;

    // Project / scene IO
    bool OpenProject(const fs::path& fileOrFolder);
    bool CreateProject(const fs::path& parentDir, const std::string& name);
    bool OpenScene(const fs::path& file);
    void NewScene();
    bool SaveScene();                          // false if the scene is untitled (needs Save As)
    bool SaveSceneAs(const std::string& name);
    bool SaveProject();
    bool NeedsSave() const { return scene.dirty || projectDirty; }
    bool IsEditable() const { return mode == PlayMode::Stopped; }

    // Editing
    Entity* Selected() { return scene.Find(selected); }
    Entity& CreateEntity(V2 pos, const std::string& baseName = "Entity");
    void DeleteEntity(EntityId id);
    void DuplicateEntity(EntityId id);
    void MarkEdited(const char* label);        // an edit happened; it becomes an undo step when the interaction ends
    void CommitPending(bool interactionActive);
    void Undo();
    void Redo();

    // Animations
    AnimationAsset* FindAnimation(const std::string& name);
    const AnimationAsset* FindAnimation(const std::string& name) const;
    const Texture* FrameTexture(const std::string& animation, int frame) const;
    const Texture* EntityTexture(const Entity& e) const { return FrameTexture(e.animation, e.frame); }
    AnimationAsset& CreateAnimation(const std::string& baseName);
    std::string EnsureAnimationForImage(const std::string& imageRel);
    bool RenameAnimation(const std::string& from, const std::string& to);
    void DeleteAnimation(const std::string& name);

    // Play mode
    bool StartPlay();
    void StopPlay();
    void TogglePlay() { mode == PlayMode::Stopped ? (void)StartPlay() : StopPlay(); }
    void TogglePause();
    void StepPlay();
    bool TakeRenderRequest() { const bool r = m_renderOnce; m_renderOnce = false; return r; }

    void Update(float dt, bool windowFocused); // once per frame, before the UI

private:
    bool m_pending = false;
    std::string m_pendingLabel;
    bool m_renderOnce = false;
    bool m_wasFocused = true;
};
