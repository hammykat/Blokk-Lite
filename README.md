<div align="center">

<img src="documentation/assets/favicon.svg" width="120" alt="Blokk Lite logo">

# Blokk Lite

**A beginner-friendly 2D game engine in C++20.**
Small API. Data-oriented core. Built on SDL3.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg?style=flat-square)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg?style=flat-square&logo=cplusplus)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/build-CMake-064F8C.svg?style=flat-square&logo=cmake)](https://cmake.org)
[![SDL3](https://img.shields.io/badge/built%20on-SDL3-black.svg?style=flat-square)](https://www.libsdl.org)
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
| ⚡ | **Data-oriented core** | Positions, velocities and flags are stored as separate arrays (SoA). Physics kernels use SIMD, chosen at runtime (SSE2 to AVX-512, NEON on ARM64). |
| 🧱 | **Spatial-grid collisions** | Axis-aligned boxes, one-way platforms, triggers, collision layers and masks, pushable bodies. Callbacks plus a `GetContactEvents()` list. |
| 🎞️ | **Named animations** | Frames loaded with stb_image; each animation has its own frames-per-second and loop flag. |
| 🔊 | **Pooled audio** | Sound effects with overlapping instances, powered by `miniaudio`. |
| 🖼️ | **Renderer built in** | Sprites, tile layers, parallax backgrounds and bitmap-font text on an SDL3 renderer. |
| 🎮 | **Input** | Keyboard, mouse and touch (`GetTouches()`), including Android. |
| 📱 | **Android / ARM64** | See [Android build guide](documentation/Android.md). |
| 🧩 | **Small API** | A handful of functions per system. |
| 📦 | **CMake library** | `add_subdirectory` and link `BlokkLite`. |

## Quick start

This is `documentation/Template.cpp`, which compiles as written:

```cpp
#include <BlokkLite.hpp>

int main()
{
	EngineConfig config;
	config.title = "My Blokk Lite game";
	config.width = 800;   // world view size in pixels; the window scales it with letterboxing
	config.height = 450;

	Engine engine(config);       // creates the window, renderer and audio engine
	engine.SetGravity(1500.0f);  // pixels per second squared

	engine.CreateAnimation({ "assets/player_0.png", "assets/player_1.png" }, "Player", 6.0f);
	engine.LoadSound("assets/jump.wav", "Jump", 4);

	// A floor: static objects never move
	ObjectCreationData floorData{ .position = { 0, 400 } };
	GameObject<ObjectType::Static> floor(floorData);
	floor.SetCollisionRect(Rect{ 0, 0, 800, 50 });

	// The player: dynamic objects are moved by the engine and collide with static ones
	ObjectCreationData playerData{ .position = { 100, 100 }, .animationName = "Player" };
	GameObject<ObjectType::Dynamic> player(playerData);
	player.SetCollisionRect(Rect{ 0, 0, 32, 32 });

	// ExecuteFrame() reads input, runs this function, updates the world and draws it
	while (engine.ExecuteFrame(nullptr, [&](float /*dt*/) {
		vec2 velocity = player.GetVelocity();
		velocity.x = 0.0f;
		if (engine.IsKeyDown(SDL_SCANCODE_RIGHT)) velocity.x += 220.0f;
		if (engine.IsKeyDown(SDL_SCANCODE_LEFT))  velocity.x -= 220.0f;
		if (engine.IsKeyPressed(SDL_SCANCODE_SPACE) && player.IsOnGround()) {
			velocity.y = -550.0f;
			engine.PlaySoundEffect("Jump");
		}
		player.SetVelocity(velocity);
	})) {
	}
	return 0;
}
```

Key rules: create the `Engine` **before** any `GameObject` or animation, keep `GameObject`s from outliving the engine, and don't copy or move them. See [Getting Started](documentation/GettingStarted.md) and [Guides](documentation/Guides.md).

## Building

### Requirements

| Requirement | Version |
|---|---|
| C++ compiler | C++20 with `<format>`: GCC 13+, Clang 17+, MSVC 2022 |
| CMake | 3.21+ |
| Git | any recent version |
| Graphics | any GPU driver supported by SDL3 (software renderer as fallback) |

### Build steps

```bash
git clone --recursive https://github.com/Aosmic-S/Blokk-Lite.git
cd Blokk-Lite
cmake -S . -B build -DBLOKK_BUILD_TESTS=ON -DBLOKK_BUILD_EXAMPLES=ON
cmake --build build
ctest --test-dir build
```

The first configure downloads SDL3, spdlog and Dear ImGui into `vendor/` (internet needed once).

### CMake options

| Option | Default | Effect |
|---|---|---|
| `BLOKK_BUILD_TESTS` | OFF | Build the test suite (`ctest`) |
| `BLOKK_BUILD_EXAMPLES` | OFF | Build `examples/mario` |
| `BLOKK_BUILD_EDITOR` | OFF | Build the Dear ImGui scene editor (desktop only) |
| `BLOKK_SIMD_TARGETS` | per CPU | Instruction sets to compile the physics kernels for |

### Using Blokk Lite in your own project

```cmake
cmake_minimum_required(VERSION 3.21)
project(MyGame LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)

add_subdirectory(external/Blokk-Lite)

add_executable(MyGame main.cpp)
target_compile_features(... PRIVATE cxx_std_20) 
target_link_libraries(MyGame PRIVATE BlokkLite)   # also brings in SDL3, spdlog and xsimd
```

## How it works

```
 Your game ──► GameObject handles ──► Engine (Structure-of-Arrays)
                                          │
                       ExecuteFrame()     ▼
   ┌────────────────┬──────────────────┬───────────────┬────────────────────┐
   │ Game callback  │ Gravity + move   │ Collisions    │ Animate + draw     │
   │ (your input)   │ (SIMD, 1 axis    │ (spatial grid │ (SDL3 renderer)    │
   │                │  at a time)      │  512 px chunks)│                   │
   └────────────────┴──────────────────┴───────────────┴────────────────────┘
```

- Object data is stored **per field** (all X positions together, and so on), which is cache-friendly and SIMD-friendly.
- A `GameObject` stores no data itself, only a handle to its slot in the engine.
- Collisions only test objects in the same or neighbouring 512-unit chunks.

Read the full write-up in [Architecture](documentation/Architecture.md).

## Project structure

```
Blokk-Lite/
├── include/BlokkLite.hpp      Public header (include this)
├── src/                       Engine implementation
│   ├── Engine.hpp             Engine class (frame loop, input, camera, sound, animations)
│   ├── GameObject.hpp         GameObject<Static|Dynamic> class
│   ├── Types.hpp              vec2, Rect, ObjectCreationData, flags, ContactEvent
│   ├── Handling.cpp           Construction, window/renderer setup, object lifecycle
│   ├── Systems.cpp            Physics, collisions, queries, object drawing
│   ├── Rendering.cpp          Textures, animations, tiles, parallax, HUD text
│   ├── Platform.cpp           Events, input state, ExecuteFrame()
│   ├── Sound.cpp              Sound loading and playback (miniaudio)
│   ├── SpatialGrid.hpp        Chunk grid used by collisions
│   ├── Texture.hpp            GPU texture handle
│   ├── Simd/                  Per-instruction-set kernels + runtime dispatch
│   └── Math/                  Vector and matrix helpers
├── common/                    Engine-independent scene model, JSON, serialization (used by editor and tests)
├── editor/                    BlokkEditor: Dear ImGui scene editor (BLOKK_BUILD_EDITOR)
├── examples/mario/            Example platformer, assets and screenshots
├── tests/                     Engine test suite (ctest)
├── documentation/             Getting started, guides, API, architecture, Android, roadmap
└── vendor/                    SDL3, xsimd, spdlog, stb, miniaudio, tsl (submodules / bundled)
```

## License

Blokk Lite is released under the [MIT License](LICENSE).

## Acknowledgments

Blokk Lite is built on these excellent projects:

- [SDL3](https://www.libsdl.org): window, input, audio device and 2D rendering
- [stb_image](https://github.com/nothings/stb): image loading
- [xsimd](https://github.com/xtensor-stack/xsimd): portable SIMD
- [spdlog](https://github.com/gabime/spdlog): logging
- [miniaudio](https://miniaud.io): audio decoding and mixing
- [robin-map](https://github.com/Tessil/robin-map): fast hash maps
- [Dear ImGui](https://github.com/ocornut/imgui): the editor

## Example game: BlokkMario

A Mario-style platformer built only on the public API (`examples/mario`). Stomp the Grumps, collect coins, reach the flag.

| Start | Running | Pits and platforms |
|---|---|---|
| ![Start](examples/mario/screenshots/01_start.png) | ![Running](examples/mario/screenshots/02_running.png) | ![Pits](examples/mario/screenshots/03_pits.png) |

| Stairs to the flag | Level complete |
|---|---|
| ![Stairs](examples/mario/screenshots/04_stairs.png) | ![Level complete](examples/mario/screenshots/05_level_complete.png) |

Build and run:

```
cmake -S . -B build -DBLOKK_BUILD_EXAMPLES=ON
cmake --build build --target BlokkMario
./build/examples/mario/BlokkMario
```

Autoplay bot (finishes the level):

```
./build/examples/mario/BlokkMario --autoplay --frames 9000
```
