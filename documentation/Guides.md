# Guides

Task-focused walkthroughs. For exact signatures see the [API Reference](API.md).

## Contents
1. [The frame loop](#1-the-frame-loop)
2. [Creating objects](#2-creating-objects)
3. [Moving objects](#3-moving-objects)
4. [Animations](#4-animations)
5. [Sound](#5-sound)
6. [Collisions](#6-collisions)
7. [Custom objects with callbacks](#7-custom-objects-with-callbacks)
8. [Using SDL2 alongside Blokk Lite](#8-using-sdl2-alongside-blokk-lite)
9. [Error handling](#9-error-handling)

---

## 1. The frame loop

All engine work for one frame is one call:

```cpp
while (!WindowShouldClose()) {
    engine.ExecuteFrame();
}
```

`ExecuteFrame()` does, in order:

1. Reads input events and records key and mouse state.
2. Runs your `beforeUpdate(dt)` callback, if you passed one. This is where you set velocities from input.
3. Runs every object's update callback, advances animation timers, then runs physics: gravity, movement along one axis at a time, and collision resolution.
4. Clears the screen, draws the world (parallax, tiles, objects), then calls your `drawHud()` callback so text and UI appear on top.
5. Presents the frame, and frame-caps it if `targetFps` is set and vsync is off.

```cpp
while (engine.ExecuteFrame(
    [&] { engine.DrawText(font, "SCORE", 8, 8); },           // HUD, drawn on top
    [&](float dt) { /* read input, set velocities */ })) { } // runs before the update
```

## 2. Creating objects

An object is created from an `ObjectCreationData`:

```cpp
ObjectCreationData data{
    .position      = { 200.0f, 120.0f },  // top-left of the sprite, in pixels
    .velocity      = { 0.0f, 0.0f },      // pixels per second
    .frameNumber   = 0,
    .animationName = "Idle"               // "" for no animation
};
GameObject crate(data);
```

Fields must be written in this order when using designated initializers: `position`, `velocity`, `frameNumber`, `animationName`.

The `Engine` must already exist. The object's data is stored inside the engine; the `GameObject` is a lightweight handle to it.

## 3. Moving objects

```cpp
crate.SetVelocity({ 100.0f, -40.0f });   // pixels per second
crate.SetPosition({ 0.0f, 0.0f });       // teleport
vec2 p = crate.GetPosition();
vec2 v = crate.GetVelocity();
```

Movement is `position += velocity * delta` each frame, so speeds are frame-rate independent. Positions refer to the sprite's **top-left** corner.

## 4. Animations

An animation is a named list of image frames. Create one from files:

```cpp
engine.CreateAnimation({ "assets/run_0.png", "assets/run_1.png", "assets/run_2.png" }, "Run");
```

Or build it step by step:

```cpp
engine.CreateEmptyAnimation("Jump");
engine.AddAnimationFrame("Jump", "assets/jump_0.png");
engine.AddAnimationFrame("Jump", "assets/jump_1.png");
```

Assign it to an object:

```cpp
player.SetAnimation("Run");   // throws std::runtime_error if the name doesn't exist
player.SetFrameNumber(1);     // ignored if the frame doesn't exist
```

Rules:
- Create the `Engine` before calling these; they need a renderer.
- Creating an animation whose name already exists does nothing.
- If the object's current frame doesn't exist in the new animation, it resets to frame 0.
- Each frame is a separate image file (no sprite-sheet support yet).
- `ClearAnimations()` unloads everything; objects must be given a new animation afterwards.

## 5. Sound

```cpp
engine.LoadSound("assets/shoot.wav", "Shoot", 4);  // up to 4 overlapping plays
engine.PlaySoundEffect("Shoot", 80.0f);            // volume in percent
engine.StopSound("Shoot");                         // stops all instances
engine.ClearSounds();                              // unloads all (done automatically on shutdown)
```

How the pool works: the file is decoded once and copied into `maxConcurrentInstances` slots. Each `PlaySoundEffect` uses the next slot in rotation and restarts it, so rapid-fire sounds overlap instead of cutting off. If the pool is exhausted, the oldest instance is restarted.

`PlaySoundEffect` throws if the name was never loaded. `StopSound` ignores unknown names.

## 6. Collisions

Give an object a hitbox:

```cpp
Rect hitbox{ 4, 4, 24, 28 };   // x, y = OFFSET from the object's position; w, h = size
crate.SetCollisionRect(hitbox);
```

Calling `SetCollisionRect` again updates the existing hitbox.

Objects without a hitbox are ignored by collision. When two hitboxes overlap, the engine:

1. Finds the axis with the smaller overlap.
2. Pushes the two objects apart by half the overlap each along that axis.
3. Calls each object's collision callback with the other object.

Dynamic objects are pushed apart only when both have `SetPushable(true)` (the default). For solid walls and floors, use **static** objects, which never move.

## 7. Custom objects with callbacks

Subclass `GameObject` and register member functions:

```cpp
class Enemy : public GameObject<ObjectType::Dynamic> {
public:
    Enemy(ObjectCreationData& data) : GameObject<ObjectType::Dynamic>(data) {
        // Callbacks are lambdas, so they can call your own methods through "this"
        SetUpdateFunction([this](float dt) { Update(dt); });
        SetDynamicCollisionFunction([this](GameObject<ObjectType::Dynamic>& other) { OnHit(other); });
    }

    void Update(float dt) { /* patrol, animate, ... */ }
    void OnHit(GameObject<ObjectType::Dynamic>& other) { /* react to touching 'other' */ }
};
```

The `static_cast` is needed because the stored pointer type is a pointer to a `GameObject` member, and yours belongs to the derived class.

## 8. Using SDL2 alongside Blokk Lite

The engine owns the window and renderer by default, so the simplest code uses only Blokk Lite's own functions. When you need SDL directly (custom overlays, extra input), `#include <BlokkLite.hpp>` also gives you `SDL.h`:

- Window and renderer: `engine.GetWindow()`, `engine.GetRenderer()`
- Input beyond the engine's helpers: any `SDL_Event` through `SDL_PollEvent` is yours, but the engine already drains the queue each frame, so prefer `IsKeyDown`, `IsMouseDown` and `GetTouches()`.
- Drawing on top: `engine.DrawRect()`, `engine.DrawTextureScreen()`, `engine.DrawText()` (with a bitmap font from `LoadBitmapFont`), or the raw `SDL_RenderXxx` calls on `GetRenderer()` inside the `drawHud` callback.

Audio: Blokk Lite uses its own `miniaudio` device. Don't open a second audio device with SDL's audio API in the same program.

## 9. Error handling

Blokk Lite reports errors by throwing `std::runtime_error`, with messages starting `Blokk Error:` for engine-level failures.

| Situation | Behavior |
|---|---|
| Loading an animation frame fails | Throws; a half-created animation is cleaned up |
| Animation or texture function on a headless engine | Throws |
| `AddAnimationFrame` on an unknown animation | Throws |
| `SetAnimation` with an unknown name | Throws |
| `PlaySoundEffect` with an unknown name | Throws |
| `LoadSound` file can't be opened | Throws |
| Audio engine can't start | `Engine` constructor throws |
| `SetFrameNumber` with an invalid frame | Silently ignored |
| `StopSound` with an unknown name | Silently ignored |

Wrap startup in `try { ... } catch (const std::exception& e) { spdlog::error("{}", e.what()); }`.
