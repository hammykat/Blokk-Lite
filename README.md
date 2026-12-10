<div align="center">

<img src="documentation/assests/favicon.png" width="120" alt="Blokk Lite logo">

# Blokk Lite

**A beginner-friendly 2D game engine in C++20.**
Small API. Data-oriented core. Built on raylib.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg?style=flat-square)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg?style=flat-square&logo=cplusplus)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/build-CMake-064F8C.svg?style=flat-square&logo=cmake)](https://cmake.org)
[![raylib](https://img.shields.io/badge/built%20on-raylib-black.svg?style=flat-square)](https://www.raylib.com)
[![Status](https://img.shields.io/badge/status-early%20development-orange.svg?style=flat-square)](documentation/KnownIssues.md)
[![Discord](https://img.shields.io/badge/chat-Discord-5865F2.svg?style=flat-square&logo=discord&logoColor=white)](https://discord.gg/3HRxs3PWu)

[![Stars](https://img.shields.io/github/stars/hammykat/Blokk-Lite?style=flat-square)](https://github.com/hammykat/Blokk-Lite/stargazers)
[![Issues](https://img.shields.io/github/issues/hammykat/Blokk-Lite?style=flat-square)](https://github.com/hammykat/Blokk-Lite/issues)
[![Last commit](https://img.shields.io/github/last-commit/hammykat/Blokk-Lite?style=flat-square)](https://github.com/hammykat/Blokk-Lite/commits/main)
[![PRs welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg?style=flat-square)](CONTRIBUTING.md)

[Getting Started](documentation/GettingStarted.md) ·
[Guides](documentation/Guides.md) ·
[API Reference](documentation/API.md) ·
[Architecture](documentation/Architecture.md) ·
[Roadmap](documentation/Roadmap.md) ·
[Discord](https://discord.gg/3HRxs3PWu)

</div>

---

> [!WARNING]
> **Blokk Lite is in early development (pre-release).** The API changes between commits and some systems are still being finished. See [Known Issues](documentation/KnownIssues.md) before building a game on it. Feedback and contributions are very welcome.

## Table of contents

- [About](#about)
- [Features](#features)
- [Quick start](#quick-start)
- [Building](#building)
- [Using Blokk Lite in your project](#using-blokk-lite-in-your-project)
- [How it works](#how-it-works)
- [Project structure](#project-structure)
- [Documentation](#documentation)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [Community](#community)
- [License](#license)
- [Acknowledgments](#acknowledgments)

## About

Blokk Lite is a 2D game engine for people who want to make games in C++ without learning a huge framework first. Each system exposes only a few functions (for example, sound is just `LoadSound`, `PlaySoundEffect`, `StopSound` and `ClearSounds`), while the engine underneath stores and processes data in a cache-friendly, SIMD-accelerated way.

**Design goals**

- **Simple to use:** an `Engine` that manages everything, and `GameObject` handles you subclass.
- **Fast by design:** Structure-of-Arrays storage, portable SIMD, and spatial chunking for collisions.
- **Transparent:** small, readable source you can learn from and change.
- **Pay for what you use:** objects without hitboxes or animations skip those systems.

## Features

| | Feature | Details |
|---|---|---|
| ⚡ | **Data-oriented core** | Positions and velocities are stored as separate float arrays (SoA) and updated with `xsimd` batches. |
| 🧱 | **Chunked collisions** | Axis-aligned box collisions with per-object callbacks, accelerated by a 2D chunk grid (`CoordinateTree2D`). |
| 🎞️ | **Named animations** | Create animations from image frames and switch them by name. |
| 🔊 | **Pooled audio** | Sound effects with overlapping instances, powered by `miniaudio`. |
| 🎮 | **raylib rendering** | Use raylib directly for the window, input, text and shapes. |
| 🧩 | **Tiny API** | A handful of functions per system. |
| 📦 | **CMake library** | `add_subdirectory` and link `BlokkLite`. |

## Quick start

```cpp
#include <BlokkLite.hpp>

// Subclass GameObject to attach behavior
class Player : public GameObject {
public:
    Player(ObjectCreationData& data) : GameObject(data) {
        SetUpdateFunction(static_cast<UpdateFunctionPtr>(&Player::Update));
        SetCollisionFunction(static_cast<CollisionFunctionPtr>(&Player::OnCollision));
    }

    void Update(float delta) {
        vec2 vel{ 0.0f, 0.0f };
        const float speed = 200.0f;                       // pixels per second
        if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) vel.x += speed;
        if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) vel.x -= speed;
        if (IsKeyDown(KEY_DOWN)  || IsKeyDown(KEY_S)) vel.y += speed;
        if (IsKeyDown(KEY_UP)    || IsKeyDown(KEY_W)) vel.y -= speed;
        SetVelocity(vel);
    }

    void OnCollision(GameObject& other) {
        // react to a collision
    }
};

int main() {
    InitWindow(800, 450, "Blokk Lite");   // 1. raylib window first
    SetTargetFPS(60);

    Engine engine{};                       // 2. then the engine

    // 3. assets
    engine.CreateAnimation({ "assets/idle_0.png", "assets/idle_1.png" }, "Idle");
    engine.LoadSound("assets/jump.wav", "Jump", 4);

    // 4. objects
    ObjectCreationData data{
        .position      = { 400.0f, 225.0f },
        .frameNumber   = 0,
        .animationName = "Idle"
    };
    Player player(data);

    Rect hitbox{ 0, 0, 32, 32 };           // offset x, y and size w, h
    player.SetCollisionRect(hitbox);

    // 5. game loop
    while (!WindowShouldClose()) {
        engine.ExecuteFrame();             // update, collide, draw
    }

    CloseWindow();
}
```

Key rules: create the window **before** loading animations, create the `Engine` **before** any `GameObject`, and don't copy or move engine objects. See the [Guides](documentation/Guides.md) for more.

## Building

### Requirements

| Requirement | Version |
|---|---|
| C++ compiler | C++20 with `<format>`: GCC 13+, Clang 17+, or MSVC 2019 16.10+ |
| CMake | 3.15+ |
| Git | any recent version |
| Graphics | OpenGL-capable GPU and driver |

On Linux, raylib needs its usual system packages (X11 or Wayland, OpenGL, audio). See the [raylib wiki](https://github.com/raysan5/raylib/wiki).

### Build steps

```bash
git clone --recurse-submodules https://github.com/hammykat/Blokk-Lite.git
cd Blokk-Lite

cmake -S . -B build
cmake --build build --config Release
```

Already cloned without submodules? Run `git submodule update --init --recursive`.

> **SIMD tip:** `xsimd` only uses instruction sets enabled at compile time. Add `-mavx2` (GCC/Clang) or `/arch:AVX2` (MSVC) to use AVX2.

## Using Blokk Lite in your project

```cmake
cmake_minimum_required(VERSION 3.15)
project(MyGame)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(external/Blokk-Lite)

add_executable(MyGame main.cpp)
target_link_libraries(MyGame PRIVATE BlokkLite)   # also brings in raylib and xsimd
```

Then `#include <BlokkLite.hpp>`. Full details in [Getting Started](documentation/GettingStarted.md).

## How it works

```
 Your game ──► GameObject handles ──► Engine (Structure-of-Arrays)
                                         │
                      ExecuteFrame()     ▼
   ┌────────────────┬─────────────────┬────────────────┬──────────────────┐
   │ Move objects   │ Assign chunks   │ Collisions     │ Animate + draw   │
   │ (SIMD)         │ (SIMD)          │ per chunk      │ (raylib)         │
   └────────────────┴─────────────────┴────────────────┴──────────────────┘
```

- Object data is stored **per field** (all X positions together, all Y positions together, and so on), which keeps memory access linear and SIMD-friendly.
- A `GameObject` stores no data itself, only handles pointing at its slot in the engine's arrays.
- The world is split into 512-unit chunks, and collisions are tested only between objects in the same or neighboring chunks.

Read the full write-up in [Architecture](documentation/Architecture.md).

## Project structure

```
Blokk-Lite/
├── include/BlokkLite.hpp     Public header (include this)
├── src/                      Engine implementation
│   ├── Engine.hpp            Engine class
│   ├── GameObject.hpp        GameObject class
│   ├── Types.hpp             vec2, Rect, Handle, ObjectCreationData
│   ├── coordinate_tree.hpp   Chunk storage (CoordinateTree2D)
│   ├── Systems.cpp           Movement, collisions, animation, rendering
│   ├── ObjectHandling.cpp    Adding objects and hitboxes
│   ├── Animation.cpp         Animation loading and storage
│   ├── Sound.cpp             Audio
│   └── MiniaudioImpl.cpp     miniaudio implementation
├── vendor/                   raylib, xsimd, miniaudio, tsl
├── documentation/            Guides, API reference, architecture, roadmap
│   └── assets/favicon.svg    Logo
├── CONTRIBUTING.md
└── LICENSE
```

## Documentation

| Page | What's inside |
|---|---|
| [Getting Started](documentation/GettingStarted.md) | Requirements, building, CMake integration, first program |
| [Guides](documentation/Guides.md) | Objects, animation, sound, collisions, callbacks, errors |
| [API Reference](documentation/API.md) | Every public class, function and type |
| [Architecture](documentation/Architecture.md) | Internals: data layout, SIMD, chunks, audio |
| [Known Issues](documentation/KnownIssues.md) | Current bugs and limitations |
| [Roadmap](documentation/Roadmap.md) | Planned versions |
| [Editor Design](documentation/EditorDesign.md) | Plan for a visual editor |

## Roadmap

- [x] Struct-of-arrays object storage with SIMD movement
- [x] Chunked collision structure
- [x] Named animations
- [x] Pooled sound effects
- [ ] **v0.1.0:** stable build, working examples, tests and CI
- [ ] **v0.2:** solid/static objects, collision layers, sprite sheets, rotation/scale/tint, camera
- [ ] **v0.3:** multithreaded systems, benchmarks
- [ ] **v0.4:** scene files, asset manager, tilemaps
- [ ] **v0.5:** visual editor
- [ ] **v1.0:** stable API and full documentation

Details in the [Roadmap](documentation/Roadmap.md).

## Contributing

Contributions are welcome and don't have to be code: testing on other platforms, documentation, examples, bug reports and ideas all help.

1. Fork the repo and create a branch (`feature/...` or `fix/...`).
2. Make one focused change and test it.
3. Open a pull request describing what changed, why, and how you tested it.

See [CONTRIBUTING.md](CONTRIBUTING.md) for the full workflow, and check [Known Issues](documentation/KnownIssues.md) for places to start.

## Community

- 💬 **Discord:** https://discord.gg/3HRxs3PWu
- 🐛 **Bugs and ideas:** [GitHub Issues](https://github.com/hammykat/Blokk-Lite/issues)

## License

Blokk Lite is released under the [MIT License](LICENSE).

## Acknowledgments

Blokk Lite is built on these excellent projects:

- [raylib](https://github.com/raysan5/raylib): window, input and rendering
- [xsimd](https://github.com/xtensor-stack/xsimd): portable SIMD
- [miniaudio](https://miniaud.io): audio
- [robin-map](https://github.com/Tessil/robin-map): fast hash maps
