# Known Issues

A list of current defects and limitations, found by compiling the sources with g++ 13 (`-std=c++20`) and by reading the code. The SDL2 port has been checked against the real libSDL2 runtime with the test suite; the editor and Android builds have not yet been compiled on their target platforms. The rest of the documentation describes the **intended** behavior; where the code differs, it is listed here.

Severity: **Blocker** = does not build; **Crash** = undefined behavior or crash at runtime; **Bug** = wrong behavior; **Limitation** = missing feature.

## Blockers (build fails)

| ID | Where | Problem | Fix |
|---|---|---|---|
| B1 | `ObjectHandling.cpp` (`AddObject`) | `m_ObjectLocationData.push_back({object, UINT32_MAX, idx, idx, idx, idx})` has 6 values but `ObjectIndexesData` has 5 members (`isVisible` was removed). | Remove one `idx`: `{object, UINT32_MAX, idx, idx, idx}` |
| B2 | `Engine.hpp`, `Systems.cpp` | Chunk containers use `std::unique_ptr<ObjectIndexesData>`. `unique_ptr` cannot be copied (`currentData = GetGroup(...)`, `insert`), and `UpdateCollisionChunksKernel` takes `CoordinateTree2D<ObjectIndexesData*>&`, which does not match `m_ChunkData`. | Use a **non-owning raw pointer** `ObjectIndexesData*` everywhere (`m_ChunkData`, `RunCollisionsForObjects`, `currentData`). `m_ObjectLocationData` owns the data. |
| B3 | `Systems.cpp` (chunk kernel) | `chunkContainer.AddItem(coord, IndexesData[i])` passes an object, not a pointer. | `AddItem(coord, &IndexesData[i])` |

With B1-B3 fixed, all source files compile (verified).

## Crashes

| ID | Where | Problem | Fix |
|---|---|---|---|
| C1 | `AddObject` | `object->EngineIndexesData` is never `Set(...)`. `RegisterCollisionRect` then calls `.get()` on a null handle, so `SetCollisionRect` crashes. | In `AddObject`: `object->EngineIndexesData.Set(m_ObjectLocationData, idx);` |
| C2 | `Systems.cpp` `UpdateFrameNumbers` | `AnimationSizes[AnimationNumbers[i]]` is read for every object. Objects without an animation have `UINT32_MAX` (out-of-bounds), and a zero-frame animation divides by zero (`% 0`). | Skip when `AnimationNumbers[i] >= animationCount` or size is 0. |
| C3 | `GameObject` constructor | `EngineInstance->AddObject(...)` with no engine created is a null dereference (docs say it throws). | Check for null and `throw std::runtime_error("Blokk Error: create an Engine before any GameObject")` |
| C4 | `Sound.cpp` `LoadSound` | If loading fails, the name is already registered and the pool slot is uninitialized. A later `PlaySoundEffect` uses garbage. Failures of `ma_sound_init_copy` are not checked. | Register the name only after success, or erase it on failure; check copy results. |
| C5 | Chunk coordinates | The Y coordinate is computed with `static_cast<uint32_t>(y) >> 9` (X uses `int32_t`). Negative positions are undefined/huge. `Vector2Hash` casts floats to `uint32_t` (undefined for negatives). | Use `int32_t` for both axes; hash `int32_t` values. |
| C6 | Objects | `GameObject` can be copied or moved, but the engine stores a raw `GameObject*` to it. A copy/move dangles. | `= delete` copy and move on `GameObject` and `Engine`. |
| C7 | Objects | `RemoveObject()` is declared but never defined, and there is no `~GameObject`. Destroyed objects remain in the engine and their callbacks may be called on dead memory. | Implement swap-remove and update indices and handles. |

## Bugs

| ID | Where | Problem | Fix |
|---|---|---|---|
| G1 | `Systems.cpp` `RunCollisions` | For each neighbor chunk the combined list (current + neighbor) is re-checked all-pairs, so pairs inside the current chunk are resolved again for every neighbor (duplicate push-out and duplicate callbacks). | Test current chunk against itself once, then current x neighbor only. |
| G2 | `ExecuteFrame` | `RunUpdateFunction` is never called, so `SetUpdateFunction` callbacks never run. | Call update callbacks at the start of the frame. |
| G3 | ~~`ExecuteFrame` had no clear and blocked HUD drawing.~~ | Fixed: the frame clears, draws the world, then calls your HUD callback (`ExecuteFrame(drawHud, beforeUpdate)`). |
| G4 | `UpdateFrameNumbers` | Animations advance one frame **per engine frame**, so they play at the display rate with no timing control. | Per-animation frames-per-second and a timer. |
| G5 | `RunCollisionsForObjects` | The velocity arrays are indexed with the loop indices (`XVelocities[i]`), not the object's velocity index (values are currently unused). | Use `data.velocity` / `otherData.velocity` or remove. |
| G6 | `Engine.hpp` | `CollisionChunkSize = 1024` is declared but unused. The kernel uses 512 (`>> 9`). | Single constant. |
| G7 | Chunking | Every object is placed in chunks, including ones with no hitbox. | Only chunk objects with `collisionRect != UINT32_MAX`. |
| G8 | Chunk kernel | The `xsimd` int-to-float conversion on store is unverified. | Add a unit test for chunk coordinates. |

## Build, docs and tooling

| ID | Problem | Fix |
|---|---|---|
| D1 | ~~No example target.~~ | Fixed: `examples/mario` builds with `BLOKK_BUILD_EXAMPLES`; `documentation/Template.cpp` is the quick-start. |
| D2 | `vendor/SDL` tracks branch `SDL2` and `xsimd`/`spdlog` track their default branches, so builds are not reproducible. | Pin each submodule to a release tag. |
| D3 | ~~Possible duplicate `miniaudio` symbols with raylib.~~ | Resolved: raylib is removed. |
| D4 | Everything is in the global namespace (`Engine`, `Rect`, `Handle`, `vec2`). | Move into `namespace Blokk`. |
| D5 | Tests exist (`tests/`, 25 cases) but there is no CI yet. | Add GitHub Actions (Windows, Linux, macOS, Android NDK). |
| D6 | `Use.md` has a stray ```` ```j ```` and outdated notes (hitbox, `OnCollision` pointer vs reference). | Superseded by this documentation set. |
| D7 | `xsimd` uses only instruction sets enabled at compile time. | Document `-mavx2` / `/arch:AVX2`. |

## Limitations (not bugs)

- No immovable/solid objects: both colliding objects are pushed half the overlap.
- No sprite sheets, rotation, scale, tint or draw layers.
- No object destruction API (see C7).
- Single engine instance, single thread.
- Positions are `float`; hitbox `Rect` is `int`.
- No camera, tilemap, UI or scene system.

See the [Roadmap](Roadmap.md) for when these are planned.
| D6 | The editor (`BLOKK_BUILD_EDITOR`) was ported from raylib to SDL2 but has not been built against real Dear ImGui yet. | Build it on each platform and fix first-build errors. |
| D7 | Android has CMake and code support but has not been built or run on a device. | Build the APK per `documentation/Android.md`. |
| D8 | Tile layers are drawn but have no collision; games build their own colliders. | Add per-tile collision flags if needed. |
| D9 | Scene-view lines in the editor are 1 px (SDL has no line-thickness primitive). | Cosmetic; draw thick lines as rectangles if needed. |
