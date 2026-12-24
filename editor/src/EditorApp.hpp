#pragma once
#include "EditorState.hpp"
#include "Panel.hpp"

#include <chrono>
#include <functional>
#include <memory>

class EditorApp {
public:
    EditorApp(SDL_Window* window, SDL_Renderer* renderer, const std::string& startupPath);
    ~EditorApp();
    void Run();

private:
    enum class Modal { None, Unsaved, OpenScene, SaveAs, NewProject, OpenProject, Settings, About };

    void Frame();
    bool PumpEvents(); // false on quit; forwards events to ImGui and collects drops
    void DrawMenuBar();
    void DrawToolbar();
    void DrawStatusBar();
    void DrawDockSpace();
    void BuildDefaultLayout(ImGuiID dockId, ImVec2 size);
    void HandleShortcuts();
    void HandleFileDrop();
    void UpdateTitle();

    // Modals
    void RequestModal(Modal m) { m_pendingModal = m; }
    void DrawModals();
    void DrawUnsavedModal();
    void DrawOpenSceneModal();
    void DrawSaveAsModal();
    void DrawNewProjectModal();
    void DrawOpenProjectModal();
    void DrawSettingsModal();
    void DrawAboutModal();

    // Actions
    void ConfirmThen(std::function<void()> action);
    void ActionSave(bool saveAs);
    void ActionNewScene();
    void OpenProjectAndRemember(const fs::path& p);
    void SavePrefs() const;

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    std::chrono::steady_clock::time_point m_lastTime{};
    bool m_hasLastTime = false;
    std::vector<fs::path> m_droppedFiles;

    EditorState m_state;
    std::vector<std::unique_ptr<Panel>> m_panels;

    bool m_running = true;
    bool m_resetLayout = false;
    std::string m_iniPath;
    std::string m_prefsPath;
    std::string m_title;

    Modal m_modal = Modal::None;
    Modal m_pendingModal = Modal::None;
    std::function<void()> m_afterConfirm;
    std::vector<fs::path> m_sceneFiles;
    std::string m_textBuf;       // SaveAs / OpenProject path
    std::string m_textBuf2;      // NewProject location
};
