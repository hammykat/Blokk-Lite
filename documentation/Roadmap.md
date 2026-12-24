# Roadmap

Plans can change. Each milestone ends with something you can run.

## v0.1.0: First release ("it works")
- Fix all **Blockers** and **Crashes** in [Known Issues](KnownIssues.md).
- Fix collision duplication (G1), update callbacks (G2), frame clear/UI split (G3).
- Delete copy/move on `Engine` and `GameObject`; object destruction.
- CMake example target (done: `examples/mario`); pin SDL2/xsimd/spdlog to release tags.
- Pong example in `examples/`.
- Tests (chunk coordinates, collision resolution, animation bounds) and CI on three OSes.
- **Tag `v0.1.0`.**

## v0.2: Make real games possible
- **Static/solid objects** and collision layers/masks, trigger vs solid.
- Sprite sheets/atlases; rotation, scale, tint; draw layers.
- Animation timing (frames per second per animation).
- `namespace Blokk`.
- Camera.
- Breakout and a shooter example.

## v0.3: Performance
- Multithreaded systems (worker pool over index ranges).
- Collision only for objects with hitboxes; cache-friendly chunk rebuild.
- Benchmark suite and published results.

## v0.4: Content pipeline (editor prerequisites)
- Names/IDs for objects, handle-based references.
- Scene file format (JSON) with save/load.
- Asset manager with stable asset IDs.
- Tilemap.
- Engine split into `Update()` / `Render()` and render-to-texture.

## v0.5: Visual editor
See [Editor Design](EditorDesign.md): docking UI, viewport, outliner, details panel, content browser, play-in-editor.

## v1.0
- Stable API, full documentation, sample games, packaged releases.

## Beyond Blokk Lite
A separate, from-scratch project is planned for a cross-platform 3D/FPS-oriented engine. Reusable pieces (math, job system, SIMD, CMake setup) can move over.
