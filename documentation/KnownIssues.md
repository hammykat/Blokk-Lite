# Known Issues

A list of current defects and limitations, found by compiling every source file with g++ 13 (`-std=c++20`) against current raylib and xsimd and by reading the code. The rest of the documentation describes the **intended** behavior; where the code differs, it is listed here.

> Blockers (B1-B3) have been fixed so the engine compiles cleanly. 
> Crashes (C1-C7) have been almost fixed and will be reviewed soon.
> Some of the other bugs have already been fixed but not verified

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
| G3 | `ExecuteFrame` | No `ClearBackground`, so frames smear. `BeginDrawing/EndDrawing` are inside the engine, so you can't draw text/UI on top. | Split into `Update()` and `Render()`, or a clear-color setting. |
| G4 | `UpdateFrameNumbers` | Animations advance one frame **per engine frame**, so they play at the display rate with no timing control. | Per-animation frames-per-second and a timer. |
| G5 | `RunCollisionsForObjects` | The velocity arrays are indexed with the loop indices (`XVelocities[i]`), not the object's velocity index (values are currently unused). | Use `data.velocity` / `otherData.velocity` or remove. |
| G6 | `Engine.hpp` | `CollisionChunkSize = 1024` is declared but unused. The kernel uses 512 (`>> 9`). | Single constant. |
| G7 | Chunking | Every object is placed in chunks, including ones with no hitbox. | Only chunk objects with `collisionRect != UINT32_MAX`. |
| G8 | Chunk kernel | The `xsimd` int-to-float conversion on store is unverified. | Add a unit test for chunk coordinates. |

## Build, docs and tooling

| ID | Problem | Fix |
|---|---|---|
| D1 | `CMakeLists.txt` comment says "Create executable" but it creates a library; there is no example target. | Add `add_executable(Example documentation/Template.cpp)` behind an option. |
| D2 | raylib and xsimd are unpinned submodules (`main`). | Pin to release tags. |
| D3 | Possible duplicate `miniaudio` symbols when using raylib's own audio. | Don't mix, or disable raylib's audio module. |
| D4 | Everything is in the global namespace (`Engine`, `Rect`, `Handle`, `vec2`). | Move into `namespace Blokk`. |
| D5 | No tests, no CI. | Add doctest/Catch2 and GitHub Actions (Windows, Linux, macOS). |
| D6 | `Use.md` has a stray ```` ```j ```` and outdated notes (hitbox, `OnCollision` pointer vs reference). | Superseded by this documentation set. |
| D7 | `xsimd` uses only instruction sets enabled at compile time. | Document `-mavx2` / `/arch:AVX2`. |

## Limitations (not bugs)

- No immovable/solid objects: both colliding objects are pushed half the overlap.
- No sprite sheets, rotation, scale, tint or draw layers.
- No object destruction API (see C7).
- Single engine instance, single thread.
- No camera, tilemap, UI or scene system.

See the [Roadmap](Roadmap.md) for when these are planned.
