# BlokkEditor

Visual scene editor for Blokk Lite, built with Dear ImGui (docking) and rlImGui. Unity-style dark layout:
Hierarchy, Scene/Game views, Inspector, Project browser, Console and Animations.

## Build

```powershell
cmake -S . -B build -DBLOKK_BUILD_EDITOR=ON      # downloads Dear ImGui + rlImGui once
cmake --build build --target BlokkEditor
build\editor\Debug\BlokkEditor.exe [path\to\Project or .blokkproject]
```

With no argument it reopens the last project, or creates `Projects/SampleProject` next to the executable.
If a newer Dear ImGui breaks rlImGui, pin both: `-DBLOKK_IMGUI_TAG=<tag> -DBLOKK_RLIMGUI_TAG=<tag>`.
Optional: put `Inter-Regular.ttf` in `fonts/` next to the executable (otherwise Segoe UI is used on Windows).

## Shortcuts

| Key | Action |
|---|---|
| Q / W / E | Hand / Move / Hitbox tool |
| F | Frame selection (Scene view) |
| Ctrl+S, Ctrl+Shift+S | Save, Save As |
| Ctrl+Z, Ctrl+Y | Undo, Redo |
| Ctrl+D, Del, F2 | Duplicate, Delete, Rename |
| Ctrl+P, Ctrl+Shift+P, Ctrl+Alt+P | Play, Pause, Step |
| MMB / RMB drag, Alt+LMB, wheel | Pan, zoom |
| Hold Ctrl while dragging | Toggle grid snapping |

Drop image files onto the window to import them into the current Project folder. Drag images from the
Project panel into the Scene view to create entities.

## Design notes

* **Edit mode never touches an `Engine`.** The editor owns its own scene model (`Scene.hpp`) and draws it itself.
  Play creates a fresh `Engine`, loads the project's animations, spawns one `GameObject` per active entity and runs
  `Engine::Update()` / `Engine::Render()`. Stop destroys it, so the scene is always restored exactly.
* Files: `.blokkproject` (settings, animations) and `scenes/*.blokkscene`, both plain JSON.
* Undo is snapshot based; a drag or typing session is one undo step.

## Limits (engine side)

* Play runs the engine's systems (movement, collisions, animation). Your C++ `GameObject` subclasses and their
  update/collision callbacks are not loaded; that needs the roadmap's class registry / reflection.
* The engine has no object destruction, scale, rotation or camera, so the editor has none either.
* Engine animations advance one frame per rendered frame (KnownIssues G4), so Game view animations run at display rate.
