# BlokkEditor

Visual scene editor for Blokk Lite, built with Dear ImGui (docking) and its official SDL2 and SDL_Renderer backends. Unity-style dark layout: Hierarchy, Scene and Game views, Inspector, Project browser, Console and Animations.

## Build (desktop only)

```bash
cmake -S . -B build -DBLOKK_BUILD_EDITOR=ON      # fetches Dear ImGui once
cmake --build build --target BlokkEditor
build/editor/BlokkEditor [path/to/Project.blokkproject]
```

Dear ImGui is pinned by `-DBLOKK_IMGUI_TAG=<tag>` (must be a docking build). The editor needs zlib (for writing the sample project's PNGs); CMake finds it with `find_package(ZLIB)`.

The first launch creates `Projects/SampleProject` next to the executable. Reopens the last project on later runs.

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

Drop image files onto the window to import them into the current Project folder. Drag images from the Project panel into the Scene view to create entities.

## Design notes

- Edit mode never touches an `Engine`. The editor owns its scene model (`common/Scene.hpp`) and draws it with the SDL renderer.
- Play mode creates a real `Engine` that shares the editor's `SDL_Renderer`, spawns one `GameObject` per active entity, and runs `Update()` / `Render()`. Stopping destroys it, so the scene is always restored.
- Files are plain JSON: `.blokkproject` and `scenes/*.blokkscene`.
- Undo is snapshot based; a drag or a typing session is one step.

## Limits

- Play mode runs the engine's systems only. Your own `GameObject` subclasses and their callbacks are not loaded in the editor.
- Single selection only; no native file dialogs (drag and drop instead).
- The Scene view draws 1 px lines (SDL has no line-thickness primitive).
- The editor has not yet been compiled against real Dear ImGui and SDL2 on every platform; report build errors if you hit any.
