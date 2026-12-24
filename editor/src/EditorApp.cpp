#include "EditorApp.hpp"
#include "Console.hpp"
#include "../../common/Json.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <backends/imgui_impl_sdl2.h>
#include <backends/imgui_impl_sdlrenderer2.h>

#include <fstream>
#include <sstream>

using Theme::S;

namespace {

const char* ModalName(int m) {
    static const char* names[] = { "", "Unsaved Changes", "Open Scene", "Save Scene As", "New Project", "Open Project", "Project Settings", "About Blokk Editor" };
    return names[m];
}

void CenterNextWindow() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
}

} // namespace

namespace {
std::string AppDir() {
    char* p = SDL_GetBasePath();
    std::string s = p ? p : "./";
    if (p) SDL_free(p);
    return s;
}
} // namespace

EditorApp::EditorApp(SDL_Window* window, SDL_Renderer* renderer, const std::string& startupPath)
    : m_window(window), m_renderer(renderer) {
    const std::string appDir = AppDir();
    m_iniPath = appDir + "BlokkEditor.ini";
    m_prefsPath = appDir + "BlokkEditor.prefs.json";

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = m_iniPath.c_str();

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);
    Theme::LoadFonts(window);
    Theme::ApplyStyle();

    m_state.renderer = renderer;
    m_state.assets.SetRenderer(renderer);

    m_panels.push_back(MakeHierarchyPanel());
    m_panels.push_back(MakeSceneView());
    m_panels.push_back(MakeGameView());
    m_panels.push_back(MakeInspectorPanel());
    m_panels.push_back(MakeProjectPanel());
    m_panels.push_back(MakeConsolePanel());
    m_panels.push_back(MakeAnimationPanel());

    // Which project to open: command line, then last used, then the bundled sample.
    fs::path toOpen;
    std::error_code ec;
    if (!startupPath.empty()) toOpen = PathFromUtf8(startupPath);
    if (toOpen.empty()) {
        std::ifstream f(m_prefsPath);
        if (f) {
            std::stringstream ss;
            ss << f.rdbuf();
            json::Value v;
            std::string err;
            if (json::Parse(ss.str(), v, err) && v.find("lastProject")) toOpen = PathFromUtf8(v.find("lastProject")->asString());
        }
    }
    if ((toOpen.empty() || !fs::exists(toOpen, ec)) ) {
        const fs::path projects = PathFromUtf8(appDir) / "Projects";
        const fs::path sample = projects / "SampleProject" / "SampleProject.blokkproject";
        if (fs::exists(sample, ec)) toOpen = sample;
        else if (m_state.CreateProject(projects, "SampleProject")) toOpen = fs::path();
    }
    if (!toOpen.empty() && !m_state.OpenProject(toOpen)) LogError("Could not open " + PathUtf8(toOpen));
    if (m_state.project.IsOpen()) SavePrefs();
    LogInfo("Blokk Editor ready");
}

EditorApp::~EditorApp() {
    m_state.StopPlay();
    m_panels.clear();   // unloads render textures while the renderer is still alive
    m_state.assets.Shutdown();
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
}

void EditorApp::SavePrefs() const {
    json::Value v = json::Value::Object();
    v.set("lastProject", PathUtf8(m_state.project.file));
    std::ofstream f(m_prefsPath, std::ios::trunc);
    if (f) f << v.dump();
}

void EditorApp::OpenProjectAndRemember(const fs::path& p) {
    if (m_state.OpenProject(p)) SavePrefs();
}

void EditorApp::Run() {
    while (m_running) {
        if (!PumpEvents()) ConfirmThen([this] { m_running = false; });
        Frame();
    }
}

// Reads SDL events: forwards them to Dear ImGui, watches for the window being closed, and collects dropped files
// (handled afterwards by HandleFileDrop(), once per frame, so a multi-file drop is processed as one batch).
bool EditorApp::PumpEvents() {
    SDL_Event e;
    bool quit = false;
    while (SDL_PollEvent(&e)) {
        ImGui_ImplSDL2_ProcessEvent(&e);
        if (e.type == SDL_QUIT) quit = true;
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE && e.window.windowID == SDL_GetWindowID(m_window)) quit = true;
        if (e.type == SDL_DROPFILE) {
            m_droppedFiles.push_back(PathFromUtf8(e.drop.file));
            SDL_free(e.drop.file);
        }
    }
    return !quit;
}

void EditorApp::Frame() {
    const auto now = std::chrono::steady_clock::now();
    double dt = 1.0 / 60.0;
    if (m_hasLastTime) dt = std::chrono::duration<double>(now - m_lastTime).count();
    m_lastTime = now;
    m_hasLastTime = true;

    const bool focused = (SDL_GetWindowFlags(m_window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    m_state.Update(static_cast<float>(std::min(dt, 0.25)), focused);

    ImGui_ImplSDLRenderer2_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    DrawMenuBar();
    DrawToolbar();
    DrawStatusBar();
    DrawDockSpace();

    if (!m_state.focusWindowRequest.empty()) {
        ImGui::SetWindowFocus(m_state.focusWindowRequest.c_str());
        m_state.focusWindowRequest.clear();
    }
    for (auto& p : m_panels) p->Draw(m_state);

    if (!m_state.openSceneRequest.empty()) {
        const fs::path file = m_state.openSceneRequest;
        m_state.openSceneRequest.clear();
        ConfirmThen([this, file] { m_state.OpenScene(file); });
    }
    DrawModals();
    HandleShortcuts();
    m_state.CommitPending(ImGui::IsAnyItemActive());

    ImGui::Render();
    const Color bg = Theme::Rl(Theme::kBase);
    SDL_SetRenderDrawColor(m_renderer, bg.r, bg.g, bg.b, 255);
    SDL_RenderClear(m_renderer);
    ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), m_renderer);
    SDL_RenderPresent(m_renderer);

    HandleFileDrop();
    UpdateTitle();
}

// ---- Layout --------------------------------------------------------------------------------------

void EditorApp::BuildDefaultLayout(ImGuiID dock, ImVec2 size) {
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock, size);

    ImGuiID center = dock;
    const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.22f, nullptr, &center);
    const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.28f, nullptr, &center);
    const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.20f, nullptr, &center);

    ImGui::DockBuilderDockWindow("Hierarchy", left);
    ImGui::DockBuilderDockWindow("Scene", center);
    ImGui::DockBuilderDockWindow("Game", center);
    ImGui::DockBuilderDockWindow("Inspector", right);
    ImGui::DockBuilderDockWindow("Project", bottom);
    ImGui::DockBuilderDockWindow("Console", bottom);
    ImGui::DockBuilderDockWindow("Animations", bottom);
    ImGui::DockBuilderFinish(dock);
}

void EditorApp::DrawDockSpace() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                                   ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground;
    ImGui::Begin("##DockHost", nullptr, flags);
    ImGui::PopStyleVar(3);

    const ImGuiID id = ImGui::GetID("BlokkDockSpace");
    if (m_resetLayout || ImGui::DockBuilderGetNode(id) == nullptr) {
        BuildDefaultLayout(id, vp->WorkSize);
        m_resetLayout = false;
    }
    ImGui::DockSpace(id, ImVec2(0, 0), ImGuiDockNodeFlags_None);
    ImGui::End();
}

// ---- Menu / toolbar / status ---------------------------------------------------------------------

void EditorApp::DrawMenuBar() {
    EditorState& st = m_state;
    const bool editable = st.IsEditable();
    if (!ImGui::BeginMainMenuBar()) return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New Scene", "Ctrl+N", false, editable)) ActionNewScene();
        if (ImGui::MenuItem("Open Scene...", "Ctrl+O", false, editable)) RequestModal(Modal::OpenScene);
        ImGui::Separator();
        if (ImGui::MenuItem("Save", "Ctrl+S", false, editable)) ActionSave(false);
        if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, editable)) ActionSave(true);
        ImGui::Separator();
        if (ImGui::MenuItem("New Project...")) RequestModal(Modal::NewProject);
        if (ImGui::MenuItem("Open Project...")) RequestModal(Modal::OpenProject);
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) ConfirmThen([this] { m_running = false; });
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        const std::string undo = st.history.CanUndo() ? "Undo " + st.history.UndoLabel() : "Undo";
        const std::string redo = st.history.CanRedo() ? "Redo " + st.history.RedoLabel() : "Redo";
        if (ImGui::MenuItem(undo.c_str(), "Ctrl+Z", false, editable && st.history.CanUndo())) st.Undo();
        if (ImGui::MenuItem(redo.c_str(), "Ctrl+Y", false, editable && st.history.CanRedo())) st.Redo();
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, editable && st.selected)) st.DuplicateEntity(st.selected);
        if (ImGui::MenuItem("Delete", "Del", false, editable && st.selected)) st.DeleteEntity(st.selected);
        ImGui::Separator();
        if (ImGui::MenuItem("Project Settings...")) RequestModal(Modal::Settings);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Entity")) {
        if (ImGui::MenuItem("Create Empty", nullptr, false, editable)) st.CreateEntity(st.viewCenter);
        if (ImGui::MenuItem("Create With Hitbox", nullptr, false, editable)) {
            Entity& e = st.CreateEntity(st.viewCenter, "Entity");
            e.hasHitbox = true;
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Play")) {
        if (ImGui::MenuItem(st.mode == PlayMode::Stopped ? "Play" : "Stop", "Ctrl+P")) st.TogglePlay();
        if (ImGui::MenuItem("Pause", "Ctrl+Shift+P", st.mode == PlayMode::Paused, st.mode != PlayMode::Stopped)) st.TogglePause();
        if (ImGui::MenuItem("Step", "Ctrl+Alt+P")) st.StepPlay();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Window")) {
        for (auto& p : m_panels) ImGui::MenuItem(p->Title(), nullptr, &p->open);
        ImGui::Separator();
        if (ImGui::MenuItem("Reset Layout")) m_resetLayout = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("About")) RequestModal(Modal::About);
        ImGui::EndMenu();
    }

    const std::string label = st.project.settings.name + "  /  " + st.scene.name + (st.scene.dirty ? "*" : "");
    const float w = ImGui::CalcTextSize(label.c_str()).x;
    ImGui::SameLine(ImGui::GetWindowWidth() - w - S(12));
    ImGui::TextDisabled("%s", label.c_str());
    ImGui::EndMainMenuBar();
}

void EditorApp::DrawToolbar() {
    EditorState& st = m_state;
    const float b = S(28);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8), S(4)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::V4(Theme::kToolbar));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool open = ImGui::BeginViewportSideBar("##Toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, S(36), flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (open) {
        if (UI::IconButton("##hand", Icon::Hand, st.tool == Tool::Hand, "Hand Tool (Q)", b)) st.tool = Tool::Hand;
        ImGui::SameLine();
        if (UI::IconButton("##move", Icon::Move, st.tool == Tool::Move, "Move Tool (W)", b)) st.tool = Tool::Move;
        ImGui::SameLine();
        if (UI::IconButton("##hitbox", Icon::Hitbox, st.tool == Tool::Hitbox, "Hitbox Tool (E)", b)) st.tool = Tool::Hitbox;

        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        ImGui::SameLine();
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - (3.0f * b + 2.0f * spacing)) * 0.5f);
        const ImU32 blue = Theme::U32(Theme::kSelect);
        if (UI::IconButton("##play", Icon::Play, st.mode != PlayMode::Stopped, st.mode == PlayMode::Stopped ? "Play (Ctrl+P)" : "Stop (Ctrl+P)", b, blue)) st.TogglePlay();
        ImGui::SameLine();
        if (UI::IconButton("##pause", Icon::Pause, st.mode == PlayMode::Paused, "Pause (Ctrl+Shift+P)", b)) st.TogglePause();
        ImGui::SameLine();
        if (UI::IconButton("##step", Icon::Step, false, "Step (Ctrl+Alt+P)", b)) st.StepPlay();
    }
    ImGui::End();
}

void EditorApp::DrawStatusBar() {
    const bool playing = m_state.mode != PlayMode::Stopped;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(10), S(3)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Theme::V4(playing ? Theme::kPlayTint : Theme::kToolbar));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    const bool open = ImGui::BeginViewportSideBar("##StatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, S(24), flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (open) {
        const LogEntry* last = Console::Get().Last();
        if (last) {
            const unsigned c = last->level == LogLevel::Error ? Theme::kError : last->level == LogLevel::Warn ? Theme::kWarn : Theme::kTextDim;
            const Icon icon = last->level == LogLevel::Error ? Icon::Error : last->level == LogLevel::Warn ? Icon::Warn : Icon::Info;
            const ImVec2 p = ImGui::GetCursorScreenPos();
            UI::DrawIcon(ImGui::GetWindowDrawList(), icon, ImVec2(p.x + S(7), p.y + ImGui::GetTextLineHeight() * 0.5f), S(12), Theme::U32(c));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + S(20));
            ImGui::TextUnformatted(last->text.c_str());
        }
        std::string right = std::format("{} entities    {:.0f} FPS", m_state.scene.entities.size(), ImGui::GetIO().Framerate);
        if (m_state.mode == PlayMode::Playing) right = "PLAYING    " + right;
        else if (m_state.mode == PlayMode::Paused) right = "PAUSED    " + right;
        ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(right.c_str()).x - S(10));
        ImGui::TextDisabled("%s", right.c_str());
    }
    ImGui::End();
}

// ---- Shortcuts / files ---------------------------------------------------------------------------

void EditorApp::HandleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsAnyItemActive() || m_modal != Modal::None) return;
    EditorState& st = m_state;
    auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    const bool ctrl = io.KeyCtrl, shift = io.KeyShift, alt = io.KeyAlt;
    const bool editable = st.IsEditable();

    if (ctrl && pressed(ImGuiKey_P)) {
        if (shift) st.TogglePause();
        else if (alt) st.StepPlay();
        else st.TogglePlay();
    }
    if (!editable) return;

    if (ctrl && pressed(ImGuiKey_S)) ActionSave(shift);
    if (ctrl && pressed(ImGuiKey_N)) ActionNewScene();
    if (ctrl && pressed(ImGuiKey_O)) RequestModal(Modal::OpenScene);
    if (ctrl && pressed(ImGuiKey_Z)) { if (shift) st.Redo(); else st.Undo(); }
    if (ctrl && pressed(ImGuiKey_Y)) st.Redo();
    if (ctrl && pressed(ImGuiKey_D) && st.selected) st.DuplicateEntity(st.selected);
    if (pressed(ImGuiKey_Delete) && st.selected) st.DeleteEntity(st.selected);
    if (!ctrl && !alt) {
        if (pressed(ImGuiKey_Q)) st.tool = Tool::Hand;
        if (pressed(ImGuiKey_W)) st.tool = Tool::Move;
        if (pressed(ImGuiKey_E)) st.tool = Tool::Hitbox;
    }
}

void EditorApp::HandleFileDrop() {
    if (m_droppedFiles.empty()) return;
    std::vector<fs::path> files;
    files.swap(m_droppedFiles);
    bool imported = false;
    for (const fs::path& src : files) {
        std::error_code ec;
        if (src.extension() == ".blokkproject" || (fs::is_directory(src, ec) && !fs::is_empty(src, ec))) {
            ConfirmThen([this, src] { OpenProjectAndRemember(src); });
            continue;
        }
        if (!m_state.project.IsOpen()) continue;
        const fs::path dest = m_state.assets.Root() / src.filename();
        fs::copy_file(src, dest, fs::copy_options::overwrite_existing, ec);
        if (ec) LogError("Import failed: " + ec.message());
        else { LogInfo("Imported " + PathUtf8(src.filename())); imported = true; }
    }
    if (imported) {
        m_state.assets.ReloadTextures();
        m_state.assetsDirty = true;
    }
}

void EditorApp::UpdateTitle() {
    const std::string t = std::format("{}{} - {} - Blokk Editor", m_state.scene.name, m_state.scene.dirty ? "*" : "", m_state.project.settings.name);
    if (t != m_title) {
        m_title = t;
        SDL_SetWindowTitle(m_window, m_title.c_str());
    }
}

// ---- Actions -------------------------------------------------------------------------------------

void EditorApp::ConfirmThen(std::function<void()> action) {
    if (!m_state.NeedsSave()) { action(); return; }
    m_afterConfirm = std::move(action);
    RequestModal(Modal::Unsaved);
}

void EditorApp::ActionSave(bool saveAs) {
    if (saveAs || m_state.scene.path.empty()) {
        m_textBuf = m_state.scene.name;
        RequestModal(Modal::SaveAs);
    } else {
        m_state.SaveScene();
        if (m_state.projectDirty) m_state.SaveProject();
    }
}

void EditorApp::ActionNewScene() {
    ConfirmThen([this] { m_state.NewScene(); });
}

// ---- Modals --------------------------------------------------------------------------------------

void EditorApp::DrawModals() {
    if (m_pendingModal != Modal::None) {
        m_modal = m_pendingModal;
        m_pendingModal = Modal::None;
        if (m_modal == Modal::OpenScene) {
            m_sceneFiles.clear();
            std::error_code ec;
            for (const auto& e : fs::recursive_directory_iterator(m_state.project.ScenesDir(), ec))
                if (e.path().extension() == ".blokkscene") m_sceneFiles.push_back(e.path());
            std::sort(m_sceneFiles.begin(), m_sceneFiles.end());
        } else if (m_modal == Modal::OpenProject) {
            m_textBuf = PathUtf8(m_state.project.root);
        } else if (m_modal == Modal::NewProject) {
            m_textBuf = "MyGame";
            m_textBuf2 = PathUtf8(PathFromUtf8(AppDir()) / "Projects");
        }
        ImGui::OpenPopup(ModalName(static_cast<int>(m_modal)));
    }
    switch (m_modal) {
    case Modal::Unsaved: DrawUnsavedModal(); break;
    case Modal::OpenScene: DrawOpenSceneModal(); break;
    case Modal::SaveAs: DrawSaveAsModal(); break;
    case Modal::NewProject: DrawNewProjectModal(); break;
    case Modal::OpenProject: DrawOpenProjectModal(); break;
    case Modal::Settings: DrawSettingsModal(); break;
    case Modal::About: DrawAboutModal(); break;
    case Modal::None: break;
    }
}

void EditorApp::DrawUnsavedModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::Unsaved)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("You have unsaved changes.");
    ImGui::TextDisabled("%s", m_state.scene.name.c_str());
    ImGui::Spacing();
    auto finish = [this](bool run) {
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
        auto f = std::move(m_afterConfirm);
        m_afterConfirm = nullptr;
        if (run && f) f();
    };
    if (ImGui::Button("Save", ImVec2(S(90), 0))) {
        if (m_state.scene.path.empty()) {
            ImGui::CloseCurrentPopup();
            m_modal = Modal::None;
            m_textBuf = m_state.scene.name;
            RequestModal(Modal::SaveAs); // m_afterConfirm runs after the name is chosen
        } else {
            m_state.SaveScene();
            if (m_state.projectDirty) m_state.SaveProject();
            finish(true);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Don't Save", ImVec2(S(90), 0))) { m_state.scene.dirty = false; m_state.projectDirty = false; finish(true); }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) finish(false);
    ImGui::EndPopup();
}

void EditorApp::DrawOpenSceneModal() {
    CenterNextWindow();
    ImGui::SetNextWindowSize(ImVec2(S(420), S(320)), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::OpenScene)), nullptr, ImGuiWindowFlags_NoResize)) return;
    ImGui::BeginChild("##scenes", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_None);
    fs::path chosen;
    if (m_sceneFiles.empty()) ImGui::TextDisabled("No scenes in this project yet.");
    for (const fs::path& f : m_sceneFiles) {
        const std::string name = PathUtf8(fs::relative(f, m_state.project.ScenesDir()).replace_extension());
        bool hov = false;
        if (UI::ListRow(("##" + name).c_str(), false, ImGui::GetFrameHeight(), &hov) || (hov && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))) chosen = f;
        ImGui::SameLine(S(8));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(name.c_str());
    }
    ImGui::EndChild();
    if (ImGui::Button("Cancel", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); m_modal = Modal::None; }
    if (!chosen.empty()) {
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
        ConfirmThen([this, chosen] { m_state.OpenScene(chosen); });
    }
    ImGui::EndPopup();
}

void EditorApp::DrawSaveAsModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::SaveAs)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Scene name");
    ImGui::SetNextItemWidth(S(320));
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    const bool enter = ImGui::InputText("##name", &m_textBuf, ImGuiInputTextFlags_EnterReturnsTrue);
    std::error_code ec;
    const bool exists = !m_textBuf.empty() && fs::exists(m_state.project.ScenesDir() / PathFromUtf8(m_textBuf + ".blokkscene"), ec);
    if (exists) ImGui::TextColored(Theme::V4(Theme::kWarn), "A scene with this name exists and will be overwritten.");
    ImGui::Spacing();
    if ((ImGui::Button("Save", ImVec2(S(90), 0)) || enter) && !m_textBuf.empty()) {
        if (m_state.SaveSceneAs(m_textBuf)) {
            if (m_state.projectDirty) m_state.SaveProject();
            ImGui::CloseCurrentPopup();
            m_modal = Modal::None;
            auto f = std::move(m_afterConfirm);
            m_afterConfirm = nullptr;
            if (f) f();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
        m_afterConfirm = nullptr;
    }
    ImGui::EndPopup();
}

void EditorApp::DrawNewProjectModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::NewProject)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Project name");
    ImGui::SetNextItemWidth(S(420));
    ImGui::InputText("##pname", &m_textBuf);
    ImGui::TextUnformatted("Location");
    ImGui::SetNextItemWidth(S(420));
    ImGui::InputText("##ploc", &m_textBuf2);
    ImGui::Spacing();
    if (ImGui::Button("Create", ImVec2(S(90), 0)) && !m_textBuf.empty()) {
        const std::string name = m_textBuf;
        const fs::path parent = PathFromUtf8(m_textBuf2);
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
        ConfirmThen([this, name, parent] { if (m_state.CreateProject(parent, name)) SavePrefs(); });
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); m_modal = Modal::None; }
    ImGui::EndPopup();
}

void EditorApp::DrawOpenProjectModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::OpenProject)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Project folder or .blokkproject file");
    ImGui::TextDisabled("You can also drop a project folder onto the editor window.");
    ImGui::SetNextItemWidth(S(480));
    ImGui::InputText("##path", &m_textBuf);
    ImGui::Spacing();
    if (ImGui::Button("Open", ImVec2(S(90), 0)) && !m_textBuf.empty()) {
        const fs::path p = PathFromUtf8(m_textBuf);
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
        ConfirmThen([this, p] { OpenProjectAndRemember(p); });
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); m_modal = Modal::None; }
    ImGui::EndPopup();
}

void EditorApp::DrawSettingsModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::Settings)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ProjectSettings& ps = m_state.project.settings;
    bool changed = false;
    UI::PropLabel("Name");
    ImGui::SetNextItemWidth(S(240));
    changed |= ImGui::InputText("##n", &ps.name);
    UI::PropLabel("Window size");
    ImGui::SetNextItemWidth(S(110));
    changed |= ImGui::DragInt("##w", &ps.width, 1, 16, 8192, "%d px");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(S(110));
    changed |= ImGui::DragInt("##h", &ps.height, 1, 16, 8192, "%d px");
    UI::PropLabel("Target FPS");
    ImGui::SetNextItemWidth(S(110));
    changed |= ImGui::DragInt("##f", &ps.fps, 1, 1, 1000);
    UI::PropLabel("Grid size");
    ImGui::SetNextItemWidth(S(110));
    changed |= ImGui::DragInt("##g", &ps.gridSize, 1, 1, 1024, "%d px");
    UI::PropLabel("Background");
    ImGui::SetNextItemWidth(S(240));
    changed |= ImGui::ColorEdit3("##bg", ps.background, ImGuiColorEditFlags_NoInputs);
    if (changed) m_state.projectDirty = true;
    ImGui::Spacing();
    if (ImGui::Button("Close", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        m_state.assetsDirty = true;
        m_state.fitRequest = true;
        ImGui::CloseCurrentPopup();
        m_modal = Modal::None;
    }
    ImGui::EndPopup();
}

void EditorApp::DrawAboutModal() {
    CenterNextWindow();
    if (!ImGui::BeginPopupModal(ModalName(static_cast<int>(Modal::About)), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Blokk Editor");
    ImGui::TextDisabled("Visual editor for the Blokk Lite engine");
    ImGui::Spacing();
    ImGui::TextDisabled("Dear ImGui %s", IMGUI_VERSION);
    ImGui::Spacing();
    if (ImGui::Button("Close", ImVec2(S(90), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { ImGui::CloseCurrentPopup(); m_modal = Modal::None; }
    ImGui::EndPopup();
}
