# API Reference

The public header is `#include <BlokkLite.hpp>`. It brings in `Engine`, `GameObject`, the types, and SDL2 (`SDL.h`).
Units: pixels, pixels per second for velocities, seconds for time. The world's Y axis points **down**.

## Types

| Type | Definition |
|---|---|
| `vec2` | `{ float x, y; }` with `+`, `-`, `*` (by a scalar), `==`, `!=` |
| `Rect` | `{ float x, y, w, h; }` (used for hitboxes, relative to the object position) |
| `ObjectType` | `Static` or `Dynamic` |
| `ObjectCreationData` | `{ vec2 position; vec2 velocity; uint32_t frameNumber; std::string animationName; }` (all optional) |
| `EngineConfig` | Window and loop settings, see below |
| `ContactEvent` | `{ idA, typeB, idB, bool solid, float nx, ny }`: `A` is always dynamic; `solid` false means a trigger overlap |
| `ContactSide` | Bit flags from `GetContacts()`: `ContactLeft`, `ContactRight`, `ContactUp`, `ContactDown` |
| `ObjectFlag` | Internal bit flags (visible, flip, trigger, one-way, pushable, drop-through, animation done) |
| `kAllLayers`, `kDrawLayers` | `0xFFFFFFFF` (every collision layer); `8` (draw order buckets 0..7) |

### EngineConfig

| Field | Default | Meaning |
|---|---|---|
| `title` | `"Blokk Lite"` | Window title |
| `width`, `height` | 800, 450 | World view size in pixels |
| `windowWidth`, `windowHeight` | 0 | Window size (0 = same as the view) |
| `resizable` | true | Allow window resizing (letterboxed) |
| `vsync` | true | Vertical sync |
| `fullscreen` | false | Borderless fullscreen (always on on Android) |
| `smoothTextures` | false | Bilinear filtering instead of nearest-neighbour |
| `headless` | false | No window, renderer or events. Animations, textures and tiles throw. |
| `targetFps` | 0 | Frame cap when vsync is off (0 = uncapped) |
| `fixedDeltaTime` | 0 | If > 0, every frame advances exactly this many seconds (deterministic runs) |

## Engine

### Lifetime and frame

| Member | Description |
|---|---|
| `Engine(const EngineConfig& = {})` | Creates the window, renderer and audio engine. Throws `std::runtime_error` if SDL can't start. |
| `Engine(SDL_Renderer* renderer, int viewWidth, int viewHeight)` | Uses an existing renderer (for tools such as the editor). Creates no window and reads no events. |
| `bool ExecuteFrame(std::function<void()> drawHud = nullptr, std::function<void(float)> beforeUpdate = nullptr)` | One whole frame: events, `beforeUpdate(dt)`, `Update(dt)`, clear, world, `drawHud()`, present. Returns `false` once the window is closed. |
| `bool ProcessEvents()` | Reads events and input state. `ExecuteFrame` calls it for you. |
| `void Update(float dt)` | Advances the simulation by `dt` seconds: update callbacks, animations, physics and collisions. Draws nothing. |
| `void Render()` | Draws the world into the current render target. Doesn't clear or present. |
| `void RenderTo(SDL_Texture* target)` | Clears `target` and draws the world into it. |
| `float GetDeltaTime() const` / `float GetFPS() const` | Last frame's time and smoothed frames per second |
| `SDL_Window* GetWindow() const` / `SDL_Renderer* GetRenderer() const` | The SDL objects (null when headless) |
| `void SetWindowTitle(const std::string&)` | Changes the window title |

### World and camera

| Member | Description |
|---|---|
| `void SetGravity(float px_per_s2)` / `float GetGravity() const` | Downward acceleration of dynamic objects (default 0) |
| `void SetTerminalVelocity(float px_per_s)` | Maximum falling speed |
| `void SetClearColor(uint8_t r, g, b, a = 255)` | Background color |
| `void SetViewSize(int w, int h)` / `GetViewWidth()` / `GetViewHeight()` | View size in pixels |
| `void SetCameraPosition(vec2 world)` / `vec2 GetCameraPosition() const` | The world point shown at the center of the view (default (0,0)) |
| `void SetCameraZoom(float z)` / `float GetCameraZoom() const` | Zoom factor (1 = 1:1) |
| `vec2 WorldToScreen(vec2) const` / `vec2 ScreenToWorld(vec2) const` | Converts between world and view pixels |

### Input

| Member | Description |
|---|---|
| `bool IsKeyDown(SDL_Scancode)` | Held this frame |
| `bool IsKeyPressed(SDL_Scancode)` | Went down this frame |
| `bool IsKeyReleased(SDL_Scancode)` | Went up this frame |
| `vec2 GetMousePosition() const` | Mouse position in view pixels |
| `bool IsMouseDown(int button)` / `IsMousePressed` / `IsMouseReleased` | `SDL_BUTTON_LEFT`, `_MIDDLE`, `_RIGHT` |
| `void SetKeyState(SDL_Scancode, bool down)` | Inject a key state (bots, replays, tools) |
| `const std::vector<TouchPoint>& GetTouches() const` | Fingers on a touch screen, in view pixels (`TouchPoint { int64_t id; float x, y; }`) |

Pressed and released states last for one `Update()`.

### Queries and events

| Member | Description |
|---|---|
| `bool OverlapsSolid(const Rect& world, uint32_t layerMask = kAllLayers) const` | True if the rectangle touches a solid static object. Triggers and one-way platforms don't count. |
| `void QueryStatic(const Rect&, uint32_t mask, std::vector<GameObject<ObjectType::Static>*>& out) const` | Static objects (solid or trigger) overlapping the rectangle |
| `void QueryDynamic(const Rect&, uint32_t mask, std::vector<GameObject<ObjectType::Dynamic>*>& out)` | Dynamic objects overlapping the rectangle |
| `const std::vector<ContactEvent>& GetContactEvents() const` | Everything that touched during the last `Update()` |
| `GameObject<ObjectType::Static>* GetStaticObject(ObjectID)` / `GameObject<ObjectType::Dynamic>* GetDynamicObject(ObjectID)` | Look up a live object by ID (null if it was destroyed) |
| `uint32_t GetStaticObjectCount() const` / `GetDynamicObjectCount() const` | Live objects of each kind |

### Sound

| Member | Description |
|---|---|
| `void LoadSound(const std::filesystem::path& file, const std::string& name, uint32_t maxConcurrentInstances = 1)` | Decodes a WAV, MP3, FLAC or OGG file. Does nothing if `name` exists. Needs an audio device (or is silent when headless). |
| `void PlaySoundEffect(const std::string& name, float volume = 100.0f)` | Plays the next free instance (0 to 100 volume). Logs an error for unknown names. |
| `void StopSound(const std::string& name)` | Stops every instance |
| `void ClearSounds()` | Unloads all sounds (also called by the destructor) |

### Animations

Animations need a renderer, so create the `Engine` first.

| Member | Description |
|---|---|
| `void CreateAnimation(const std::vector<std::filesystem::path>& frames, const std::string& name, float fps = 12, bool loop = true)` | Loads every file as a frame, in order. Does nothing if `name` exists. Throws (and leaves nothing behind) if a file fails. |
| `void CreateEmptyAnimation(const std::string& name, float fps = 12, bool loop = true)` | Creates an animation with no frames |
| `void AddAnimationFrame(const std::string& name, const std::filesystem::path& file)` | Appends a frame. Throws if the animation doesn't exist. |
| `void SetAnimationFPS(const std::string&, float fps)` / `SetAnimationLoop(const std::string&, bool)` | Change playback |
| `void ClearAnimations()` | Unloads every animation (also called by the destructor) |
| `uint32_t GetAnimationIndex(const std::string& name) const` | Index, or `UINT32_MAX` |
| `uint32_t GetAnimationFrameCount(uint32_t index) const` | Frames in an animation, or 0 |

Animations advance by their own frames-per-second, driven by simulation time.

### Tiles, backgrounds and text

| Member | Description |
|---|---|
| `uint32_t AddTileLayer(const std::filesystem::path& tileset, int tileW, int tileH, int cols, int rows, std::vector<int16_t> tiles, vec2 origin = {0,0}, uint8_t drawLayer = 1)` | Draws a grid of tiles cut from a tileset image (`-1` = empty). Visual only: no collision. Returns the layer index. |
| `void SetTile(uint32_t layer, int x, int y, int16_t tile)` / `SetTileLayerVisible(uint32_t, bool)` / `ClearTileLayers()` | Edit and manage tile layers |
| `uint32_t AddParallaxLayer(const std::filesystem::path& image, vec2 scroll, vec2 offset = {0,0}, bool repeatX = true)` | Background image. `scroll` 0 = fixed on screen, 1 = moves with the world. Draw it seamlessly by making the image tile horizontally. |
| `void ClearParallaxLayers()` | Removes all backgrounds |
| `void DrawRect(float x, float y, float w, float h, SDL_Color c, bool filled = true)` | Screen-space rectangle (call from `drawHud`) |
| `void DrawTextureScreen(const Texture&, float x, float y, float scale = 1)` | Screen-space image |
| `uint32_t LoadBitmapFont(const std::filesystem::path& image, int glyphW, int glyphH, int firstChar = 32)` | Loads a grid of glyphs (left to right, then top to bottom, starting at `firstChar`) |
| `void DrawText(uint32_t font, const std::string&, float x, float y, float scale = 1, SDL_Color tint = white)` | Screen-space text (call from `drawHud`) |
| `float MeasureText(uint32_t font, const std::string&, float scale = 1) const` | Width in pixels |

## GameObject<Type>

`Type` is `ObjectType::Static` or `ObjectType::Dynamic`. Static objects never move. Dynamic objects are moved by gravity and velocity, and collide with static objects.

### Lifetime

| Member | Description |
|---|---|
| `GameObject(ObjectCreationData& data)` | Creates the object in the current engine. Throws if no engine exists. |
| `~GameObject()` / `void Destroy()` | Removes the object. Safe inside callbacks. |
| `bool IsAlive() const` / `ObjectID GetID() const` | State and engine ID |
| `void SetUserData(void*)` / `void* GetUserData() const` | Free storage for your own pointer |

Copying and moving are deleted.

### Transform and motion

| Member | Description |
|---|---|
| `void SetPosition(vec2)` / `vec2 GetPosition()` | Top-left of the object, in world pixels |
| `void SetVelocity(vec2)` / `vec2 GetVelocity()` | Dynamic objects only |
| `void SetGravityScale(float)` | Dynamic only: 1 = normal gravity, 0 = floats, negative = falls upward |
| `uint8_t GetContacts()` / `IsOnGround()` / `IsOnCeiling()` / `IsTouchingWall()` | Dynamic only: what touched something solid during the last update |
| `void SetPushable(bool)` | Dynamic only. Overlapping pushable objects are pushed apart (default true). |
| `void SetDropThrough(bool)` | Dynamic only: pass through one-way platforms |

### Collisions

| Member | Description |
|---|---|
| `void SetCollisionRect(Rect)` | Hitbox: offset `x, y` from the position, size `w, h`. `{0,0,0,0}` removes it. |
| `bool HasCollisionRect()` | Whether a hitbox is set |
| `void SetTrigger(bool)` | Reports overlaps but never blocks |
| `void SetOneWay(bool)` | Static only: solid only when landing from above |
| `void SetCollisionLayer(uint8_t layer)` | Layer 0..31 |
| `void SetCollisionMask(uint32_t mask)` | Dynamic only: layers this object collides with (bit n = layer n) |

### Drawing

| Member | Description |
|---|---|
| `void SetVisible(bool)` | Hide or show |
| `void SetFlipX(bool)` | Mirror the sprite horizontally |
| `void SetDrawLayer(uint8_t)` | 0 is drawn first (behind), 7 last (in front) |

### Animation

| Member | Description |
|---|---|
| `void SetAnimation(const std::string& name, bool restart = false)` | Switch by name. Does nothing if it's already playing (unless `restart`). Throws if the name doesn't exist. |
| `void SetFrameNumber(uint32_t)` | Jump to a frame of the current animation (ignored if it doesn't exist) |
| `uint32_t GetFrameNumber()` | Current frame |
| `bool IsAnimationFinished()` | True once a non-looping animation reached its last frame |

### Callbacks

Callbacks are `std::function`, so lambdas capturing `this` work.

| Member | Description |
|---|---|
| `void SetUpdateFunction(std::function<void(float dt)>)` | Runs every update, before physics. Pass `nullptr` to clear. |
| `void SetDynamicCollisionFunction(std::function<void(GameObject<ObjectType::Dynamic>&)>)` | Runs when this object overlaps another dynamic object |
| `void SetStaticCollisionFunction(std::function<void(GameObject<ObjectType::Static>&)>)` | Runs when this dynamic object hits a static object (solid or trigger) |

```cpp
class Enemy : public GameObject<ObjectType::Dynamic> {
public:
    Enemy(ObjectCreationData& d) : GameObject<ObjectType::Dynamic>(d) {
        SetUpdateFunction([this](float dt) { Update(dt); });
    }
    void Update(float dt) { /* ... */ }
};
```

### Diagnostics

| Member | Description
|---|---|
| `void RecordDiagnostics(uint32_t numOfFrames = 1)` | Records the diagnostics for the desired number of frames; then averages it when printing
| `void PrintDiagnostics()` | Prints the recorded diagnostics (Run `RecordDiagnostics()` first to not get only 0s)
| `void RecordAndPrintDiagnostics(uint32_t numOfFrames = 1)` | Records the diagnostics like `RecordDiagnostics()` does, then prints it once it's done

## Conventions

| Topic | Convention |
|---|---|
| Units | Pixels; velocities in pixels per second; time in seconds |
| Origin | Top-left of the world; Y increases downward |
| Object position | Top-left of the sprite |
| Hitbox | `Rect` offset and size relative to the position |
| Threads | Everything runs on the main thread |
| Errors | Throws `std::runtime_error` for engine misuse and load failures; logs `spdlog` errors for missing sounds and unknown names |
