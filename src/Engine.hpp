#pragma once

#include "SdlInclude.hpp"
#include "miniaudio.h"

#include <robin_map.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "SpatialGrid.hpp"
#include "Texture.hpp"
#include "Types.hpp"
#include "Diagnostics.hpp"

using ObjectID = uint32_t;

// Where an object's data currently lives. 'idx' changes when other objects are removed; the object ID never does.
struct ObjectLocation { uint32_t idx = UINT32_MAX; }; // UINT32_MAX = this ID is free

template <ObjectType Type>
	requires RegisteredObjectTypes<Type>
class GameObject;

// A finger on a touch screen, in view pixels
struct TouchPoint {
	Uint64 id = 0;
	float x = 0.0f, y = 0.0f;
};

// Structure-of-arrays storage. Slot i of every array belongs to the same object.
struct ObjectDataCommon {
	std::vector<float> XPositions, YPositions;
	std::vector<float> RectX, RectY, RectW, RectH; // collision rectangle, relative to the position
	std::vector<uint32_t> FrameNumbers, AnimationNumbers;
	std::vector<float> AnimTimers;  // seconds since the last animation frame change
	std::vector<uint8_t> Flags;     // ObjectFlag bits
	std::vector<uint8_t> Layers;    // collision layer (0..31)
	std::vector<uint8_t> DrawLayers;
	std::vector<ObjectID> SlotToID; // which object owns each slot

	template <class F>
	void ForEachCommon(F&& f) {
		f(XPositions); f(YPositions);
		f(RectX); f(RectY); f(RectW); f(RectH);
		f(FrameNumbers); f(AnimationNumbers); f(AnimTimers);
		f(Flags); f(Layers); f(DrawLayers); f(SlotToID);
	}
};

template <ObjectType ObjectType_>
struct ObjectData {};

template <>
struct ObjectData<ObjectType::Static> : ObjectDataCommon {
	template <class F> void ForEach(F&& f) { ForEachCommon(f); }
};

template <>
struct ObjectData<ObjectType::Dynamic> : ObjectDataCommon {
	std::vector<float> XVelocities, YVelocities;
	std::vector<float> GravityScales;
	std::vector<uint32_t> Masks;   // bit n = collides with objects on layer n
	std::vector<uint8_t> Contacts; // ContactSide bits from the last update

	template <class F>
	void ForEach(F&& f) {
		ForEachCommon(f);
		f(XVelocities); f(YVelocities); f(GravityScales); f(Masks); f(Contacts);
	}
};

// How the Engine creates its window.
struct EngineConfig {
	std::string title = "Blokk Lite";
	int width = 800;             // logical size: the size of the world view in pixels
	int height = 450;
	int windowWidth = 0;         // real window size in pixels (0 = same as width/height)
	int windowHeight = 0;
	bool resizable = true;       // the picture is scaled with letterboxing when the window is resized
	bool vsync = true;
	bool fullscreen = false;     // borderless fullscreen at the desktop resolution. Always true on Android.
	bool smoothTextures = false; // bilinear filtering; false keeps pixel art sharp
	bool headless = false;       // no window or renderer at all: simulation only (tests, servers)
	uint32_t targetFps = 0;      // frame cap used when vsync is off (0 = uncapped)
	float fixedDeltaTime = 0.0f; // > 0: every ExecuteFrame() advances exactly this many seconds, ignoring real time
	                             // (deterministic runs for tests, replays and screenshots)
};

class Engine
{
private:
	friend class GameObject<ObjectType::Static>;
	friend class GameObject<ObjectType::Dynamic>;

	// Diagnostics --------------------------------------------

#ifdef BLOKK_DIAGNOSTICS
	struct Diagnostics {
		double RenderTime{}, HUDDrawTime{},
			GravityTime{}, AnimationUpdateTime{}, ObjectUpdateFunctionTime{},
			DynamicVsStatic{}, DeltaTime{}, OverlapAndDynamic{},
			MoveAxisTime{}, RemovalTime{}, Total{}, RenderPresent{};
	};

	Diagnostics m_FrameDiagnostics;
#endif

	bool m_RecordDiagnostics = false;
	bool m_PrintDiagnostics = false;
	uint32_t m_FramesToRecordDiagnostics = 0;
	uint32_t m_FramesLeftToRecordDiagnostics = 0;
	void CalculateDiagnosticsAverage();

	// Platform -----------------------------------------------
	SDL_Window* m_Window = nullptr;
	SDL_Renderer* m_Renderer = nullptr;
	bool m_OwnsRenderer = false; // false when the renderer was given to us (editor)
	bool m_VideoInitialized = false;
	EngineConfig m_Config;
	int m_ViewWidth = 800;
	int m_ViewHeight = 450;
	bool m_QuitRequested = false;
	std::chrono::steady_clock::time_point m_LastTime{};
	bool m_HasLastTime = false;
	double m_DeltaTime = 0.0;
	float m_Fps = 0.0f;

	// Input
	std::array<uint8_t, SDL_SCANCODE_COUNT> m_KeyDown{};
	std::array<uint8_t, SDL_SCANCODE_COUNT> m_KeyPressed{};
	std::array<uint8_t, SDL_SCANCODE_COUNT> m_KeyReleased{};
	float m_MouseX = 0.0f, m_MouseY = 0.0f;
	uint32_t m_MouseDown = 0, m_MousePressed = 0, m_MouseReleased = 0;
	std::vector<TouchPoint> m_Touches;

	// Sound: each sound is decoded once and played through a pool of instances so it can overlap itself
	struct SoundPool {
		void* pcm = nullptr;
		ma_uint64 frames = 0;
		std::vector<std::unique_ptr<ma_audio_buffer>> buffers; // one read cursor per instance
		std::vector<std::unique_ptr<ma_sound>> instances;
		uint32_t next = 0;
	};
	bool m_AudioOk = false;
	ma_engine m_AudioEngine;
	tsl::robin_map<std::string, uint32_t> m_SoundNames;
	std::vector<SoundPool> m_Sounds;

	// Animations: m_Animations[AnimationIndex][FrameIndex]. m_AnimationNames turns a name into an AnimationIndex.
	tsl::robin_map<std::string, uint32_t> m_AnimationNames;
	std::vector<std::vector<Texture>> m_Animations;
	std::vector<uint32_t> m_AnimationSizes;
	std::vector<float> m_AnimationFPS;
	std::vector<uint8_t> m_AnimationLoop;
	uint32_t m_AnimationCount = 0;

	// Tile layers and parallax backgrounds
	struct TileLayerData {
		Texture tileset;
		int tileW = 0, tileH = 0, columns = 0;
		int cols = 0, rows = 0;
		float originX = 0, originY = 0;
		uint8_t drawLayer = 1;
		bool visible = true;
		std::vector<int16_t> tiles;
	};
	struct ParallaxData {
		Texture texture;
		float scrollX = 0, scrollY = 0;
		float offsetX = 0, offsetY = 0;
		bool repeatX = true;
	};
	std::vector<TileLayerData> m_TileLayers;
	std::vector<ParallaxData> m_Parallax;

	// Bitmap fonts (a grid of glyphs in one image)
	struct BitmapFont {
		Texture texture;
		int glyphW = 0, glyphH = 0, columns = 0, firstChar = 32;
	};
	std::vector<BitmapFont> m_Fonts;

	// Camera
	float m_CameraX = 0.0f, m_CameraY = 0.0f;
	float m_CameraZoom = 1.0f;
	SDL_Color m_ClearColor{ 20, 22, 26, 255 };

	// World settings
	float m_Gravity = 0.0f;
	float m_TerminalVelocity = 2000.0f;

	// Object data
	ObjectData<ObjectType::Static> m_StaticData{};
	ObjectData<ObjectType::Dynamic> m_DynamicData{};
	std::vector<ObjectLocation> m_DynamicObjectLocations;
	std::vector<ObjectLocation> m_StaticObjectLocations;
	std::vector<GameObject<ObjectType::Dynamic>*> m_DynamicObjectInstances; // nullptr = removed
	std::vector<GameObject<ObjectType::Static>*> m_StaticObjectInstances;
	std::vector<ObjectID> m_DynamicFreeIDs;
	std::vector<ObjectID> m_StaticFreeIDs;
	uint32_t m_DynamicObjectCount = 0;
	uint32_t m_StaticObjectCount = 0;
	uint64_t m_Generation = 0; // identifies this Engine, so a GameObject can tell its engine is gone

	// Collisions
	mutable SpatialGrid m_StaticGrid; // rebuilt only when a static object changes
	mutable bool m_StaticDirty = true;
	bool m_InPhysics = false; // the static grid must not rebuild mid-physics
	mutable std::vector<uint32_t> m_StaticStamp; // per static ID: last query that visited it (de-duplication)
	mutable uint32_t m_Stamp = 0;
	SpatialGrid m_DynamicGrid; // rebuilt every update
	std::vector<int32_t> m_DynCellX0, m_DynCellY0, m_DynCellX1, m_DynCellY1;
	std::vector<float> m_ScratchMinX, m_ScratchMinY, m_ScratchMaxX, m_ScratchMaxY;
	std::vector<ContactEvent> m_Contacts;

	// Removal is deferred while Update() runs so callbacks may destroy objects safely.
	bool m_InUpdate = false;
	std::vector<std::pair<ObjectType, ObjectID>> m_PendingRemovals;

	// Drawing scratch: object slots grouped by draw layer (slot | 0x80000000 for dynamic)
	std::array<std::vector<uint32_t>, kDrawLayers> m_DrawBuckets;

	template <ObjectType T> auto& DataOf() { if constexpr (T == ObjectType::Static) return m_StaticData; else return m_DynamicData; }
	template <ObjectType T> auto& LocationsOf() { if constexpr (T == ObjectType::Static) return m_StaticObjectLocations; else return m_DynamicObjectLocations; }
	template <ObjectType T> auto& InstancesOf() { if constexpr (T == ObjectType::Static) return m_StaticObjectInstances; else return m_DynamicObjectInstances; }
	template <ObjectType T> auto& FreeIDsOf() { if constexpr (T == ObjectType::Static) return m_StaticFreeIDs; else return m_DynamicFreeIDs; }
	template <ObjectType T> uint32_t& CountOf() { if constexpr (T == ObjectType::Static) return m_StaticObjectCount; else return m_DynamicObjectCount; }

	// Simulation -------------------------------------------
	void RunObjectUpdateFunctions();
	void RunPhysics(float dt);
	void ResolveDynamicVsStatic(bool xAxis, float stepDt);
	void CollectOverlaps();
	void RebuildStaticGrid() const;
	void FlushRemovals();
	void UpdateAnimations(float dt);
	template <class D> void TickAnimations(D& data, uint32_t count, float dt);
	uint32_t NextStamp() const;

	// Rendering --------------------------------------------
	void RenderFrame();
	void RenderParallax();
	void RenderTileLayers(int drawLayer);
	void DrawSprite(const Texture& tex, float worldX, float worldY, bool flipX);
	[[nodiscard]] bool IsOnScreen(float worldX, float worldY, float w, float h) const;
	[[nodiscard]] SDL_FRect ToScreen(float worldX, float worldY, float w, float h) const;

	// Objects ----------------------------------------------
	template <ObjectType T> ObjectID AddObjectImpl(ObjectCreationData& creationData, GameObject<T>* object);
	template <ObjectType T> void RemoveNow(ObjectID id);
	void AddStaticObject(ObjectCreationData& creationData, GameObject<ObjectType::Static>* object);
	void AddDynamicObject(ObjectCreationData& creationData, GameObject<ObjectType::Dynamic>* object);
	void RemoveObject(ObjectType type, ObjectID id);
	void SetStaticRect(ObjectID id, const Rect& rect);
	void RemoveStaticRectFromChunks(ObjectID id);
	void SetDynamicRect(ObjectID id, const Rect& rect);

	void InitPlatform();
	void InitCommon();

public:
	// Creates the engine, and (unless config.headless) its window and renderer. Throws std::runtime_error on failure.
	explicit Engine(const EngineConfig& config = EngineConfig{});

	// Uses a renderer that already exists (for tools such as the editor). Creates no window, does not pump events
	// and does not present; call Update() and RenderTo()/Render() yourself.
	Engine(SDL_Renderer* externalRenderer, int viewWidth, int viewHeight);

	~Engine();
	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;
	Engine(Engine&&) = delete;
	Engine& operator=(Engine&&) = delete;

	// Frame -------------------------------------------------

	// One whole frame: read events, your optional 'beforeUpdate', Update(), clear, Render(), your optional HUD drawing,
	// present. Returns false once the window was closed.
	//   while (engine.ExecuteFrame()) { }
	//   while (engine.ExecuteFrame(
	//       [&] { engine.DrawText(font, "SCORE", 8, 8); },          // HUD, drawn on top of the world
	//       [&](float dt) { /* read input, set velocities */ })) { } // runs right before Update(dt)
	// Collision events from the previous Update() are still available inside 'beforeUpdate'.
	bool ExecuteFrame(const std::function<void()>& drawHud = nullptr, const std::function<void(float)>& beforeUpdate = nullptr);

	// Reads window and input events. Returns false when the user asked to quit. ExecuteFrame() calls this for you.
	bool ProcessEvents();

	// Moves the simulation forward by 'delta' seconds: update callbacks, gravity, movement, collisions, animation.
	void Update(float delta);

	// Draws the whole world (backgrounds, tiles, objects) into the current render target. Does not clear or present.
	void Render();

	// Draws the whole world into 'target' (an SDL texture made with SDL_TEXTUREACCESS_TARGET), clearing it first.
	void RenderTo(SDL_Texture* target);

	// Diagnostics --------------------------------------------------------
	// Defined in 'Systems.cpp'

	// Records the diagnostics for this frame, then prints at the end.
	void PrintDiagnostics(); // Prints the recorded diagnostics
	void RecordAndPrintDiagnostics(uint32_t numOfFrames = 1);
	void RecordDiagnostics(uint32_t numOfFrames = 1);
	

	[[nodiscard]] float GetDeltaTime() const { return static_cast<float>(m_DeltaTime); }
	[[nodiscard]] float GetFPS() const { return m_Fps; }
	[[nodiscard]] SDL_Renderer* GetRenderer() const { return m_Renderer; }
	[[nodiscard]] SDL_Window* GetWindow() const { return m_Window; }
	void SetWindowTitle(const std::string& title);

	// World settings ---------------------------------------

	void SetGravity(float pixelsPerSecondSquared) { m_Gravity = pixelsPerSecondSquared; }
	[[nodiscard]] float GetGravity() const { return m_Gravity; }
	void SetTerminalVelocity(float pixelsPerSecond) { m_TerminalVelocity = pixelsPerSecond; }
	void SetClearColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) { m_ClearColor = SDL_Color{ r, g, b, a }; }

	// Camera -----------------------------------------------

	void SetViewSize(int width, int height) { m_ViewWidth = width; m_ViewHeight = height; }
	[[nodiscard]] int GetViewWidth() const { return m_ViewWidth; }
	[[nodiscard]] int GetViewHeight() const { return m_ViewHeight; }
	void SetCameraPosition(vec2 worldPosition) { m_CameraX = worldPosition.x; m_CameraY = worldPosition.y; }
	[[nodiscard]] vec2 GetCameraPosition() const { return vec2(m_CameraX, m_CameraY); }
	void SetCameraZoom(float zoom) { m_CameraZoom = zoom > 0.01f ? zoom : 0.01f; }
	[[nodiscard]] float GetCameraZoom() const { return m_CameraZoom; }
	[[nodiscard]] vec2 WorldToScreen(vec2 world) const;
	[[nodiscard]] vec2 ScreenToWorld(vec2 screen) const;

	// Input ------------------------------------------------

	[[nodiscard]] bool IsKeyDown(SDL_Scancode key) const { return m_KeyDown[key] != 0; }
	[[nodiscard]] bool IsKeyPressed(SDL_Scancode key) const { return m_KeyPressed[key] != 0; }
	[[nodiscard]] bool IsKeyReleased(SDL_Scancode key) const { return m_KeyReleased[key] != 0; }
	[[nodiscard]] vec2 GetMousePosition() const { return vec2(m_MouseX, m_MouseY); } // in view pixels
	[[nodiscard]] bool IsMouseDown(int button) const { return (m_MouseDown & SDL_BUTTON_MASK(button)) != 0; }
	[[nodiscard]] bool IsMousePressed(int button) const { return (m_MousePressed & SDL_BUTTON_MASK(button)) != 0; }
	[[nodiscard]] bool IsMouseReleased(int button) const { return (m_MouseReleased & SDL_BUTTON_MASK(button)) != 0; }
	void SetKeyState(SDL_Scancode key, bool down); // for tools that own the event loop and forward input to the game
	[[nodiscard]] const std::vector<TouchPoint>& GetTouches() const { return m_Touches; }

	// Collisions: queries and events -----------------------

	[[nodiscard]] bool OverlapsSolid(const Rect& worldRect, uint32_t layerMask = kAllLayers) const;
	void QueryDynamic(const Rect& worldRect, uint32_t layerMask, std::vector<GameObject<ObjectType::Dynamic>*>& out);
	void QueryStatic(const Rect& worldRect, uint32_t layerMask, std::vector<GameObject<ObjectType::Static>*>& out) const;
	[[nodiscard]] const std::vector<ContactEvent>& GetContactEvents() const { return m_Contacts; }
	[[nodiscard]] GameObject<ObjectType::Dynamic>* GetDynamicObject(ObjectID id) const;
	[[nodiscard]] GameObject<ObjectType::Static>* GetStaticObject(ObjectID id) const;
	[[nodiscard]] uint32_t GetDynamicObjectCount() const { return m_DynamicObjectCount; }
	[[nodiscard]] uint32_t GetStaticObjectCount() const { return m_StaticObjectCount; }

	// Sounds ----------------------------------------

	void LoadSound(const std::filesystem::path& path, const std::string& name, uint32_t maxConcurrentInstances = 1);
	void PlaySoundEffect(const std::string& name, float volume = 100.0f);
	void StopSound(const std::string& name);
	void ClearSounds();

	// Animations --------------------------------------

	void CreateAnimation(const std::vector<std::filesystem::path>& paths, const std::string& name, float fps = 12.0f, bool loop = true);
	void CreateEmptyAnimation(const std::string& name, float fps = 12.0f, bool loop = true);
	void AddAnimationFrame(const std::string& name, const std::filesystem::path& path);
	void SetAnimationFPS(const std::string& name, float fps);
	void SetAnimationLoop(const std::string& name, bool loop);
	void ClearAnimations();
	[[nodiscard]] uint32_t GetAnimationIndex(const std::string& name) const;
	[[nodiscard]] uint32_t GetAnimationFrameCount(uint32_t animationIndex) const;
	[[nodiscard]] const std::vector<std::vector<Texture>>& GetAnimations() const { return m_Animations; }

	// Tile layers and backgrounds ----------------------

	uint32_t AddTileLayer(const std::filesystem::path& tilesetImage, int tileW, int tileH, int cols, int rows,
	                      std::vector<int16_t> tiles, vec2 origin = { 0, 0 }, uint8_t drawLayer = 1);
	void SetTile(uint32_t layer, int x, int y, int16_t tile);
	void SetTileLayerVisible(uint32_t layer, bool visible);
	void ClearTileLayers();
	uint32_t AddParallaxLayer(const std::filesystem::path& image, vec2 scroll, vec2 offset = { 0, 0 }, bool repeatX = true);
	void ClearParallaxLayers();

	// Screen-space drawing (HUDs). Call from the callback passed to ExecuteFrame().

	void DrawRect(float x, float y, float w, float h, SDL_Color color, bool filled = true);
	void DrawTextureScreen(const Texture& texture, float x, float y, float scale = 1.0f);
	uint32_t LoadBitmapFont(const std::filesystem::path& image, int glyphW, int glyphH, int firstChar = 32);
	void DrawText(uint32_t font, const std::string& text, float x, float y, float scale = 1.0f, SDL_Color tint = SDL_Color{ 255, 255, 255, 255 });
	[[nodiscard]] float MeasureText(uint32_t font, const std::string& text, float scale = 1.0f) const;
};
