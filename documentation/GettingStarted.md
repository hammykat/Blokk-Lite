# Getting Started

This guide takes you from an empty folder to a running window in about ten minutes.

## 1. Requirements

| You need | Notes |
|---|---|
| A C++20 compiler | GCC 13+, Clang 17+ or MSVC 2022 (needs `<format>`) |
| CMake 3.21+ | |
| Git | to fetch the submodules |
| A display and audio device | the engine falls back to a software renderer and runs without sound if one is missing |

On Linux you need the usual SDL2 build prerequisites: a C++ toolchain, and development packages for X11 or Wayland, ALSA or PulseAudio. SDL2 itself is built from source as a submodule, so you don't install it system-wide.

## 2. Get the engine

```bash
git clone --recursive https://github.com/Aosmic-S/Blokk-Lite.git
cd Blokk-Lite
```

If you already cloned without `--recursive`:

```bash
git submodule update --init --recursive
```

## 3. Build and test the engine

```bash
cmake -S . -B build -DBLOKK_BUILD_TESTS=ON -DBLOKK_BUILD_EXAMPLES=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The tests run headless (SDL's dummy video and audio drivers are set for you). A green run means the engine works on your machine.

To play the example game:

```bash
./build/examples/mario/BlokkMario
```

Arrow keys or A/D to run, Space or W to jump, stomp the Grumps from above, and collect the coins to reach the flag.

## 4. Your first program

Create `main.cpp` in a new folder. This is `documentation/Template.cpp`, which compiles as written:

```cpp
#include <BlokkLite.hpp>

int main()
{
	EngineConfig config;
	config.title = "My Blokk Lite game";
	config.width = 800;   // world view size in pixels
	config.height = 450;

	Engine engine(config);       // window, renderer and audio are created here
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

Put two small PNG images named `player_0.png` and `player_1.png`, plus a `jump.wav`, in an `assets/` folder next to the executable.

Its `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.21)
project(MyGame LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)

add_subdirectory(path/to/Blokk-Lite)

add_executable(MyGame main.cpp)
target_link_libraries(MyGame PRIVATE BlokkLite)
```

Build and run it:

```bash
cmake -S . -B build && cmake --build build && ./build/MyGame
```

## 5. The rules that matter

1. **Create the `Engine` first.** `GameObject`s and animations need it to exist.
2. **Load animations and sounds after the `Engine` exists.** Textures need the renderer, so loading them in a headless engine throws.
3. **Keep the `Engine` alive while objects exist.** Destroy your `GameObject`s before the engine, or let them go out of scope in the same block.
4. **Don't copy or move engine objects.** `Engine` and `GameObject` are non-copyable.
5. **Put game logic in the `ExecuteFrame` callback.** It runs before physics each frame, so velocities you set take effect in the same frame.

## 6. Where to go next

- [Guides](Guides.md): step-by-step recipes (platformers, enemies, triggers, HUD text, touch controls).
- [API reference](API.md): every public function and type.
- [Architecture](Architecture.md): how the engine stores and updates objects.
- [Android](Android.md): building for phones and tablets.
- [Editor design](EditorDesign.md): the visual scene editor.
- [Known issues](KnownIssues.md): what is not done yet.

## Common errors

| Message | Cause | Fix |
|---|---|---|
| `Engine not created before creating GameObject` | A `GameObject` was built before the `Engine` | Move the `Engine` declaration above it |
| `Failed to load image: ...` | Wrong path, or the file isn't a supported image | Check the path relative to the executable's folder |
| `needs a renderer, but this Engine is headless` | Loading textures in a headless engine | Create a normal (non-headless) `Engine` |
| `Animation '...' does not exist` | `SetAnimation` with a name that was never created | Check the spelling in `CreateAnimation` |
| Build fails with `submodule ... not found` | Repo cloned without submodules | `git submodule update --init --recursive` |
