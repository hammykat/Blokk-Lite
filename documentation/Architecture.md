# Architecture

How Blokk Lite works internally. You don't need this to use the engine, but it explains the design and its limits.

## 1. Design goals

- **Small public API.** `Engine` manages everything; `GameObject` is a handle.
- **Data-oriented storage.** Data is grouped by *kind*, not by *object*, so each system reads contiguous memory.
- **Portable speed.** SIMD through `xsimd`, with scalar fallback, instead of hand-written code per CPU.
- **Pay only for what you use.** Objects without a hitbox or animation skip those systems.

## 2. Overview

```
                      ┌────────────────────────── Engine ──────────────────────────┐
 Your game  ───────►  │  SoA arrays: X/Y positions, X/Y velocities                  │
 GameObject handles   │  Animation data: animation id + frame id per object         │
 (Handle<T> → arrays) │  Collision rects, index table, chunk grid                   │
                      │  Animations (textures)   Sounds (miniaudio pools)           │
                      └───────────────┬────────────────────────────────────────────┘
                                      │ ExecuteFrame()
          ┌───────────────┬───────────┴───────────┬──────────────────┐
          ▼               ▼                       ▼                  ▼
     Movement (SIMD)   Chunking (SIMD)     Collisions (per chunk)   Animation + Render
```

## 3. Data layout (Structure of Arrays)

Object data is stored per field:

```
m_XPositions : [ x0  x1  x2  x3 ... ]
m_YPositions : [ y0  y1  y2  y3 ... ]
m_XVelocities: [ vx0 vx1 vx2 vx3 ... ]
m_YVelocities: [ vy0 vy1 vy2 vy3 ... ]
m_AnimationNumbers: [ a0 a1 a2 a3 ... ]
m_FrameNumbers    : [ f0 f1 f2 f3 ... ]
```

Object `i` owns index `i` in every array. A system such as movement reads only the four arrays it needs, in order, which is cache-friendly and easy to vectorize.

### Handles

A `GameObject` stores no data itself. It stores `Handle<Container>` values:

```cpp
template <typename Container>
struct Handle { Container* data; uint32_t idx; auto& get() const { return (*data)[idx]; } };
```

`player.SetPosition(...)` becomes `XPosition.get() = x`, i.e. `m_XPositions[idx] = x`. Handles point at the *vector*, not at its buffer, so they stay valid when the vector grows.

### Index table

`m_ObjectLocationData` holds one `ObjectIndexesData` per object:

```cpp
struct ObjectIndexesData {
    GameObject* ObjectInstance;   // back-pointer, used for callbacks
    ObjectID collisionRect;       // index into m_CollisionRectangles, or UINT32_MAX
    ObjectID position;            // index into the position arrays
    ObjectID velocity;            // index into the velocity arrays
    ObjectID animationData;       // index into the animation arrays
};
```

`UINT32_MAX` means "this object does not have that component". This is what lets objects opt out of collisions or animation.

## 4. The frame (`Engine::ExecuteFrame`)

```
1. m_DeltaTime = GetFrameTime()
2. UpdatePositions      position += velocity * delta          (SIMD)
3. Gravity, moveAxis    SIMD, one axis at a time, sub-stepped for fast objects
4. ResolveVsStatic      per axis, each static object tested once (G1 fix)
5. CollectOverlaps      triggers, dynamic-vs-dynamic pushes, ContactEvents
6. Animate + draw       per draw layer: tiles, then sprites (SDL_RenderCopyEx)
```

Systems run in a fixed order because later systems depend on earlier results (collisions need the new positions).

## 5. SIMD (`xsimd`)

Kernels are templates over an architecture:

```cpp
struct UpdatePositionsKernel {
    template <typename Arch>
    void operator()(Arch, float* xv, float* yv, float* xp, float* yp, float delta, uint32_t count);
};
auto Dispatch = xsimd::dispatch(UpdatePositionsKernel{});
```

`xsimd::batch<float, Arch>` processes 4, 8 or 16 floats per instruction depending on the instruction set. A scalar loop handles the leftover elements. `xsimd::dispatch` selects among the instruction sets compiled into the binary; enable wider sets with compiler flags (`-mavx2`, `/arch:AVX2`).

## 6. Collision system

### Chunks

The world is divided into square chunks of **512 units** (`position >> 9`). Each frame, every object is placed into the chunk containing its position. Chunks are stored in a `CoordinateTree2D`:

- a vector of groups (one vector of items per chunk),
- a hash map from chunk coordinates to group index (`tsl::robin_map`).

Static chunk data is never fully recomputed every frame; instead, static objects that have their collision rectangles added/removed will mutate the existing static chunk data instead of rewriting it. Dynamic chunk data is recomputed every frame as dynamic object chunks can change.

Only objects in the same or adjacent chunks are tested against each other, which turns an O(n²) problem into roughly O(n × objects-per-neighborhood).

### Neighbor rule

To avoid testing each chunk pair twice, a chunk checks itself and four neighbors (half of the eight):

```
[ ][x][x]       x = chunks checked from the center chunk
[ ][C][x]       C = current chunk, whose own objects are also tested
[ ][ ][x]
```

(`{1,0}, {-1,1}, {0,1}, {1,1}`).

### Narrow phase and response

For two overlapping rects (position + offset, width, height):

```
overlapX = min(right1, right2) - max(left1, left2)
overlapY = min(bottom1, bottom2) - max(top1, top2)
```

The objects are separated along the axis of **least penetration**, each moving half the overlap, and then both collision callbacks run.

## 7. Animation and rendering

- `m_Animations[a][f]` is the `Texture` (an `SDL_Texture*` with width and height) for frame `f` of animation `a`.
- `m_AnimationNames` (robin_map) maps a name to its index `a`.
- `m_AnimationSizes[a]` caches the frame count.
- Per object only two numbers are stored: animation index and frame index.
- Objects with no animation (`UINT32_MAX`) or an invalid frame are skipped when drawing.
- Draw order equals object creation order (no layers yet).

## 8. Audio

Built on `miniaudio`:

- `ma_engine` is created in the `Engine` constructor.
- `LoadSound` decodes a file once into `ma_sound` slot 0, then copies it into the remaining slots (`ma_sound_init_copy`).
- `PlaySoundEffect` picks the next slot (round-robin), sets volume, seeks to 0 and starts it.

`miniaudio`'s implementation is compiled in `MiniaudioImpl.cpp`, separate from the other sources, because on Windows its implementation includes `<windows.h>`, whose macros (`min`, `max`, `CloseWindow`, ...) would clash with the rest of the engine.

## 9. Ownership and lifetime

| Thing | Owned by | Notes |
|---|---|---|
| Position/velocity/animation arrays | `Engine` | Handles in objects point at these vectors |
| `GameObject` instances | Your code | The engine stores raw pointers to them; don't copy or move them |
| Animation textures | `Engine` | Unloaded in `ClearAnimations()`/destructor |
| Sounds | `Engine` | Unloaded in `ClearSounds()`/destructor |
| Active engine pointer | `GameObject::EngineInstance` (static) | Set by the `Engine` constructor; one engine at a time |

## 10. Why not an ECS?

Blokk Lite is ECS-adjacent (separate component arrays, optional components via the index table) but keeps an object-style API for beginners. A full ECS may follow once the editor and scene format exist (see [Roadmap](Roadmap.md)).
