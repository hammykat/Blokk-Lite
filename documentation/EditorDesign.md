> **Note:** the editor now uses Dear ImGui with its official SDL2 and SDL_Renderer backends, not rlImGui. The sections below are the original design notes, kept for reference; see `editor/README.md` for the current build and shortcuts.

# Editor Design: BlokkEditor

A plan for a professional, Unreal-style visual editor for Blokk Lite. Status: **design only**, scheduled after the v0.4 prerequisites in the [Roadmap](Roadmap.md).

## 1. Goals and non-goals

**Goals**
- Dockable, polished desktop editor: viewport, outliner, details, content browser, console.
- Edit scenes visually, save/load them, and run the game inside the editor (play-in-editor).
- Stay a **separate program**: `BlokkLite` (the engine library) must not depend on the editor.

**Non-goals (for now)**
- Matching Unreal's feature set. Unreal's editor is built by hundreds of engineers; the aim is the same *workflow and feel* on a much smaller scope.
- Node-based visual scripting, 3D, networking, or a material editor.

## 2. Technology

| Choice | Why |
|---|---|
| **Dear ImGui (docking branch)** | Dockable windows, multi-viewport, huge ecosystem, proven in many game editors. Immediate mode keeps editor code small. MIT licensed. |
| **SDL2 backends** (official) | Dear ImGui's own SDL2 and SDL_Renderer backends, so the editor shares the engine's SDL window and renderer. |
| **Font Awesome** (via `IconFontCppHeaders`) | Icons in toolbars, tabs and tree rows. |
| **nlohmann/json** | Readable scene/project files that diff well in Git. |
| **ImPlot** | Profiler graphs (frame time, per-system timing). |
| **portable-file-dialogs** or `tinyfiledialogs` | Native open/save dialogs. |

Alternatives considered:

| Option | Verdict |
|---|---|
| Qt Widgets | Most "native professional" result and great docking, but heavy, LGPL licensing care, and embedding a raylib viewport is awkward. Reasonable later if the team grows. |
| raygui | Too limited for docking, trees, property grids. |
| Web UI (Electron/Tauri) | Large dependency, hard to share a GPU viewport with the engine. |

Recommendation: **ImGui docking + the SDL2 backends**, styled carefully (section 3).

## 3. Making it *look* professional

ImGui looks like a debug tool by default. The gap to a polished editor is mostly design discipline:

**Theme (Unreal-like dark)**

| Token | Suggested | Use |
|---|---|---|
| `bg.window` | `#1A1A1A` | Window/background |
| `bg.panel` | `#242424` | Panel bodies |
| `bg.widget` | `#2E2E2E` | Inputs, buttons |
| `bg.hover` | `#3A3A3A` | Hover |
| `border` | `#0F0F0F` | 1px separators |
| `text` | `#C8C8C8` | Primary text |
| `text.dim` | `#808080` | Secondary text |
| `accent` | `#0E86D4` | Selection, active tab, focus |
| `warn` / `error` | `#E0A030` / `#D04040` | Console, validation |

**Rules**
1. **One 4 px spacing grid.** Padding, gaps and row heights are multiples of 4.
2. **Small radii** (2-4 px), 1 px borders, no heavy shadows.
3. **One font family** (Inter or Roboto), 2-3 sizes, plus an icon font merged into it. Load fonts at the DPI scale.
4. **Consistent states:** every control has normal/hover/active/disabled styling.
5. **Icons everywhere:** tabs, tree nodes, toolbar, content browser types.
6. **Tooltips and shortcut hints** on every toolbar button.
7. **Status bar and toasts** for save/build/errors instead of silent failures.
8. **Persist layout** (`imgui.ini`) and ship a good default layout.
9. **High-DPI aware**: scale fonts and metrics together.
10. **Keyboard-first**: shortcuts below.

## 4. Layout

```
┌────────────────────────────────────────────────────────────────────────────┐
│ File  Edit  Window  Help                      Project: MyGame              │ menu
├────────────────────────────────────────────────────────────────────────────┤
│ [Save] │ ◀ Select  ✥ Move  ⤢ Scale │ Grid ▾ Snap ▾ │      ▶ Play ⏸ ⏹ Step │ toolbar
├─────────────┬──────────────────────────────────────────────┬───────────────┤
│  Outliner   │                  Viewport                    │   Details     │
│  ▸ Player   │   ┌────────────────────────────────────┐     │  Name  Player │
│  ▸ Enemy_1  │   │      scene rendered to texture      │     │  ▾ Transform  │
│  ▸ Wall     │   │   grid, gizmos, hitbox outlines     │     │   Position    │
│             │   │                                    │     │   Velocity    │
│  (search)   │   └────────────────────────────────────┘     │  ▾ Animation  │
│             │                                              │  ▾ Collision  │
├─────────────┴───────────────────────┬──────────────────────┴───────────────┤
│  Content Browser                    │  Output / Console    Stats / Profiler │
│  assets/ ▸ sprites  ▸ audio         │  [12:01] Loaded scene "Level1"        │
├─────────────────────────────────────┴──────────────────────────────────────┤
│ ● Ready    Objects: 128   Chunks: 9   FPS: 144                             │ status bar
└────────────────────────────────────────────────────────────────────────────┘
```

All panels are dockable and can be dragged out into their own windows.

## 5. Panels

| Panel | Function |
|---|---|
| **Viewport** | Renders the engine into a `RenderTexture2D` shown with `ImGui::Image`. Pan (middle mouse/Space+drag), zoom (wheel), grid, snapping, selection outline, gizmos, hitbox overlay, chunk-grid overlay (very useful for the collision system), stats overlay. |
| **Outliner** | Tree/list of all objects with search, rename, multi-select, visibility toggle, drag to reorder/parent (when hierarchy exists). Right-click: duplicate, delete, create. |
| **Details** | Properties of the selection, auto-generated from the property registry (section 7): position, velocity, animation, frame, hitbox, name, tags, custom properties. Multi-edit. |
| **Content Browser** | Folder tree and thumbnails for images, animations, sounds, scenes. Drag assets into the viewport to create objects. Import, rename, delete. |
| **Animation Editor** | Frame list, reorder, preview playback, frames-per-second, create animation from selected images. |
| **Output / Console** | Engine log, errors with click-to-locate, filter by level. |
| **Stats / Profiler** | `ImPlot` graphs of frame time and each system's time, object and chunk counts. |
| **Project Settings** | Window size, target FPS, chunk size, asset paths. |

## 6. Editor features and shortcuts

| Feature | Notes |
|---|---|
| Select / Move / Scale gizmos | Custom 2D gizmos drawn with `ImDrawList` |
| Box select, click select | Picking uses the same AABBs as collision |
| Duplicate, delete, copy/paste | `Ctrl+D`, `Del`, `Ctrl+C/V` |
| **Undo/Redo** | `Ctrl+Z` / `Ctrl+Y` via a command stack; merge drags into one step |
| Save / Save As / Open | `Ctrl+S` etc. |
| Play-in-editor | Play, Pause, Step, Stop, with state restored on Stop |
| Focus selection | `F` |
| Tool switch | `Q` select, `W` move, `R` scale (Unreal-style) |
| Snapping | Grid, with `Ctrl` toggling |

## 7. What the engine must provide first

The editor can only edit what the engine can describe. These are prerequisites (Roadmap v0.4):

1. **Fix the core bugs** in [Known Issues](KnownIssues.md) (the editor will hit them immediately).
2. **Stable object identity:** a unique ID and a name per object, and handles that survive swap-remove destruction.
3. **Object destruction and creation at runtime** (`CreateObject`, `DestroyObject`), not just constructing `GameObject`s on the stack.
4. **`Update()` / `Render()` split**, and rendering into a caller-provided `RenderTexture2D` (the editor owns `BeginDrawing/EndDrawing`).
5. **Scene serialization:** save/load all objects (name, position, velocity, animation, hitbox, custom properties) as JSON.
6. **Asset registry:** stable asset IDs/paths for textures and sounds; load by ID.
7. **Property registry** (a light reflection layer), so the Details panel needs no hand-written UI per type:

   ```cpp
   struct PropertyDesc {
       const char* name;
       PropertyType type;        // Float, Vec2, Int, Bool, String, Asset...
       std::function<void*(GameObject&)> access;
       float min, max;           // optional range for sliders
       const char* category;     // "Transform", "Collision", ...
   };
   ```
   Game code can register its own properties, so custom fields appear in the editor automatically (the equivalent of Unreal's `UPROPERTY`).
8. **Debug hooks:** read-only access to chunk grid and per-system timings for overlays and the profiler.

## 8. Architecture

```
BlokkEditor (executable)
├── EditorApp            window, main loop, ImGui frame, docking
├── Panels/              Viewport, Outliner, Details, ContentBrowser, Console, Profiler...
├── EditorState          selection, active tool, settings
├── CommandStack         undo/redo (Command: Do(), Undo(), optional merge)
├── SceneSerializer      JSON <-> engine objects
├── AssetRegistry        scan project folders, thumbnails, IDs
├── PlaySession          snapshot, run, restore
└── links ──► BlokkLite (engine library)   // one-way dependency
```

**Play-in-editor.** On Play, serialize the scene to memory, run the engine normally, and on Stop destroy everything and deserialize the snapshot. Serialization is more robust than copying raw arrays because it also restores handles and callbacks correctly.

## 9. File formats

`MyGame.blokkproject`

```json
{ "name": "MyGame", "version": 1, "assetRoot": "assets", "startScene": "scenes/Level1.blokkscene",
  "window": { "width": 800, "height": 450, "fps": 60 } }
```

`scenes/Level1.blokkscene`

```json
{
  "version": 1,
  "objects": [
    { "id": 1, "name": "Player",
      "position": [400, 225], "velocity": [0, 0],
      "animation": "Idle", "frame": 0,
      "hitbox": { "x": 0, "y": 0, "w": 32, "h": 32 },
      "class": "Player" }
  ]
}
```

Include a `version` field from day one so formats can migrate.

## 9a. Build integration

```cmake
option(BLOKK_BUILD_EDITOR "Build BlokkEditor" OFF)
if (BLOKK_BUILD_EDITOR)
    add_subdirectory(editor)      # Dear ImGui (fetched), SDL2 backends, zlib
endif()
```

The core library and games never pull in editor dependencies.

## 10. Phases

| Phase | Deliverable | Done when |
|---|---|---|
| **E0** Engine prerequisites | Section 7 items 1-6 | A scene can be saved and loaded from code; `Update()/Render()` split exists |
| **E1** Shell | Docking window, theme, fonts, icons, menu, status bar, viewport showing the engine | You can open a scene and see it in a dock panel |
| **E2** Core editing | Outliner, Details (property registry), selection, move gizmo, save/load, undo/redo | You can build and save a small level without writing code |
| **E3** Content | Content Browser, drag-drop assets, Animation Editor, console | You can import sprites and make animations in the editor |
| **E4** Play | Play/Pause/Step/Stop, stats overlay, profiler, chunk/hitbox overlays | You can test a level without leaving the editor |
| **E5** Polish | Duplicate/copy/paste, multi-edit, project launcher, preferences, tilemap painter | A new user can make a game from the editor |

## 11. Risks

| Risk | Mitigation |
|---|---|
| Scope creep | Ship E1-E2 before anything else; each phase is usable on its own |
| Engine API churn breaks the editor | Build E0 first; keep the editor on the public API only |
| Immediate-mode state bugs (selection, popups) | Keep all editor state in `EditorState`, not in widgets |
| Looks amateur | Follow section 3; theme and fonts are done in E1, not at the end |
| Time | The editor is a second project; plan engine fixes and the first release (v0.1.0) before starting |
