#include "Types.hpp"
#include "Engine.hpp"
#include "GameObject.hpp"
#include "Simd/Simd.hpp"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#ifdef __ANDROID__
#include <spdlog/sinks/android_sink.h>
#endif

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

uint64_t g_NextGeneration = 0;

// Only set up the logger once, even if several Engines are created one after another.
void InitLogging() {
	static bool done = false;
	if (done) return;
	done = true;
	try {
#ifdef __ANDROID__
		// Android: write to logcat (the app's working directory is read-only)
		std::vector<spdlog::sink_ptr> sinks{ std::make_shared<spdlog::sinks::android_sink_mt>("BlokkLite") };
#else
		auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
		auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("blokklite.log", true);
		std::vector<spdlog::sink_ptr> sinks{ console_sink, file_sink };
#endif
		auto logger = std::make_shared<spdlog::logger>("BlokkLogger", begin(sinks), end(sinks));
		spdlog::set_default_logger(logger);
		spdlog::set_level(spdlog::level::debug);
		spdlog::info("Logging initialized");
	}
	catch (const spdlog::spdlog_ex& ex) {
		std::fprintf(stderr, "Log initialization failed: %s\n", ex.what());
	}
}

} // namespace


// Everything that doesn't depend on a window: logging, SIMD, audio, and registering as the active engine
void Engine::InitCommon()
{
	InitLogging();
	spdlog::info("Initializing Blokk Engine...");
	spdlog::info("SIMD kernels in use: {} ({} floats per vector)", Simd::Active().name, Simd::Active().width);

	// Audio is optional: a machine without a sound device can still run the game.
	// A headless engine gets a silent audio engine (no device), so sounds still load and "play".
	{
		ma_engine_config audioConfig = ma_engine_config_init();
		if (m_Config.headless) {
			audioConfig.noDevice = MA_TRUE;
			audioConfig.channels = 2;
			audioConfig.sampleRate = 48000;
		}
		m_AudioOk = ma_engine_init(&audioConfig, &m_AudioEngine) == MA_SUCCESS;
		if (m_AudioOk) spdlog::info("Successfully initialized audio engine");
		else spdlog::error("ERROR: Failed to initialize audio engine! Sounds are disabled.");
	}

	m_Generation = ++g_NextGeneration;
	GameObject<ObjectType::Dynamic>::EngineInstance = this;
	GameObject<ObjectType::Static>::EngineInstance = this;
}


// Creates the SDL window and renderer
void Engine::InitPlatform()
{
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
		throw std::runtime_error(std::format("Blokk Error: SDL could not start: {}", SDL_GetError()));
	}
	m_VideoInitialized = true;

#ifdef __ANDROID__
	m_Config.fullscreen = true; // Android apps always run fullscreen
	m_Config.resizable = false;
#endif

	const int winW = m_Config.windowWidth > 0 ? m_Config.windowWidth : m_Config.width;
	const int winH = m_Config.windowHeight > 0 ? m_Config.windowHeight : m_Config.height;

	Uint32 windowFlags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
	if (m_Config.resizable) windowFlags |= SDL_WINDOW_RESIZABLE;
	if (m_Config.fullscreen) windowFlags |= SDL_WINDOW_FULLSCREEN;

	m_Window = SDL_CreateWindow(m_Config.title.c_str(), winW, winH, windowFlags);
	if (m_Window == nullptr) {
		const std::string err = std::format("Blokk Error: could not create the window: {}", SDL_GetError());
		SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
		m_VideoInitialized = false;
		throw std::runtime_error(err);
	}

	m_Renderer = SDL_CreateRenderer(m_Window, nullptr);
	if (m_Renderer == nullptr) {
		spdlog::warn("No hardware renderer available ({}), using the software renderer", SDL_GetError());
		m_Renderer = SDL_CreateRenderer(m_Window, "software");
	}
	if (m_Renderer == nullptr) {
		const std::string err = std::format("Blokk Error: could not create the renderer: {}", SDL_GetError());
		SDL_DestroyWindow(m_Window);
		m_Window = nullptr;
		SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
		m_VideoInitialized = false;
		throw std::runtime_error(err);
	}

	m_OwnsRenderer = true;
	SDL_SetRenderVSync(m_Renderer, m_Config.vsync ? 1 : 0);
	SDL_SetRenderLogicalPresentation(m_Renderer, m_ViewWidth, m_ViewHeight, SDL_LOGICAL_PRESENTATION_LETTERBOX);
	SDL_SetRenderDrawBlendMode(m_Renderer, SDL_BLENDMODE_BLEND);
	spdlog::info("Created {}x{} window ({}x{} view)", winW, winH, m_ViewWidth, m_ViewHeight);
}


Engine::Engine(const EngineConfig& config) : m_Config(config)
{
	m_ViewWidth = config.width;
	m_ViewHeight = config.height;
	InitCommon();
	try {
		if (!config.headless) InitPlatform();
	}
	catch (...) {
		if (m_AudioOk) ma_engine_uninit(&m_AudioEngine);
		GameObject<ObjectType::Dynamic>::EngineInstance = nullptr;
		GameObject<ObjectType::Static>::EngineInstance = nullptr;
		throw;
	}
	spdlog::info("Successfully initialized Blokk Engine");
}


Engine::Engine(SDL_Renderer* externalRenderer, int viewWidth, int viewHeight)
{
	m_Config.headless = false;
	m_Renderer = externalRenderer;
	m_OwnsRenderer = false;
	m_ViewWidth = viewWidth;
	m_ViewHeight = viewHeight;
	InitCommon();
	spdlog::info("Successfully initialized Blokk Engine (external renderer)");
}


Engine::~Engine()
{
	// Objects that outlive the engine must not touch it
	GameObject<ObjectType::Dynamic>::EngineInstance = nullptr;
	GameObject<ObjectType::Static>::EngineInstance = nullptr;

	ClearSounds();
	spdlog::info("Successfully cleared Blokk Engine sound assets");

	// GPU assets must go before the renderer does
	ClearAnimations();
	ClearTileLayers();
	ClearParallaxLayers();
	for (BitmapFont& font : m_Fonts) DestroyTexture(font.texture);
	m_Fonts.clear();

	if (m_AudioOk) {
		ma_engine_uninit(&m_AudioEngine);
		spdlog::info("Successfully uninitialized audio engine");
	}

	if (m_OwnsRenderer && m_Renderer) SDL_DestroyRenderer(m_Renderer);
	if (m_Window) SDL_DestroyWindow(m_Window);
	if (m_VideoInitialized) SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);

	spdlog::info("Successfully uninitialized engine");
}


// Objects --------------------------------------------------------------------------------------------------------

template <ObjectType T>
ObjectID Engine::AddObjectImpl(ObjectCreationData& cd, GameObject<T>* object)
{
	auto& data = DataOf<T>();
	auto& locations = LocationsOf<T>();
	auto& instances = InstancesOf<T>();
	auto& freeIds = FreeIDsOf<T>();
	uint32_t& count = CountOf<T>();

	ObjectID id;
	if (!freeIds.empty()) { 
		id = freeIds.back(); 
		freeIds.pop_back(); 
	}
	else {
		id = static_cast<ObjectID>(locations.size());
		locations.emplace_back();
		instances.push_back(nullptr);
		if constexpr (T == ObjectType::Static) m_StaticStamp.push_back(0);
	}

	const uint32_t slot = count++;
	data.ForEach([](auto& v) { v.emplace_back(); });

	data.XPositions[slot] = cd.position.x;
	data.YPositions[slot] = cd.position.y;
	data.AnimationNumbers[slot] = cd.animationName.empty() ? UINT32_MAX : GetAnimationIndex(cd.animationName);
	data.FrameNumbers[slot] = cd.frameNumber == UINT32_MAX ? 0 : cd.frameNumber;
	data.Flags[slot] = ObjVisible;
	data.DrawLayers[slot] = 3;
	data.SlotToID[slot] = id;

	if constexpr (T == ObjectType::Dynamic) {
		data.XVelocities[slot] = cd.velocity.x;
		data.YVelocities[slot] = cd.velocity.y;
		data.GravityScales[slot] = 1.0f;
		data.Masks[slot] = kAllLayers;
		data.Flags[slot] |= ObjPushable;
	}
	else {
		m_StaticDirty = true;
	}

	locations[id].idx = slot;
	instances[id] = object;
	return id;
}


void Engine::AddStaticObject(ObjectCreationData& creationData, GameObject<ObjectType::Static>* object) {
	object->ID = AddObjectImpl<ObjectType::Static>(creationData, object);
}
void Engine::AddDynamicObject(ObjectCreationData& creationData, GameObject<ObjectType::Dynamic>* object) {
	object->ID = AddObjectImpl<ObjectType::Dynamic>(creationData, object);
}


// Removes an object. Its slot is filled by moving the last object into it, so the arrays stay packed.
template <ObjectType T>
void Engine::RemoveNow(ObjectID id)
{
	auto& data = DataOf<T>();
	auto& locations = LocationsOf<T>();
	uint32_t& count = CountOf<T>();

	if (id >= locations.size() || locations[id].idx == UINT32_MAX) return;

	const uint32_t slot = locations[id].idx;

	// Object has collision rect
	if ((DataOf<T>().Flags[slot] & ObjHasRect) != 0) {
		if constexpr (T == ObjectType::Static) 
		{
			// Static objects need to get removed from chunks on deletion because static chunks aren't 
			// reconstructed every frame like dynamic chunk data
			RemoveStaticRectFromChunks(id);
		}
	}

	// Remove field from each array (swap & pop)
	const uint32_t last = count - 1;
	if (slot != last) {
		data.ForEach([&](auto& v) { std::swap(v[slot], v[last]); });
		locations[data.SlotToID[slot]].idx = slot; // the object that moved into 'slot'
	}
	data.ForEach([](auto& v) { v.pop_back(); });
	count--;

	locations[id].idx = UINT32_MAX;
	InstancesOf<T>()[id] = nullptr;
	FreeIDsOf<T>().push_back(id);
}


void Engine::RemoveObject(ObjectType type, ObjectID id)
{
	if (type == ObjectType::Static) { 
		if (id < m_StaticObjectInstances.size()) 
			m_StaticObjectInstances[id] = nullptr; 
	}

	else { // Dynamic
		if (id < m_DynamicObjectInstances.size()) 
			m_DynamicObjectInstances[id] = nullptr; 
	}

	if (m_InUpdate) { m_PendingRemovals.emplace_back(type, id); return; }
	if (type == ObjectType::Static) RemoveNow<ObjectType::Static>(id);
	else RemoveNow<ObjectType::Dynamic>(id);
}


void Engine::FlushRemovals()
{
	std::vector<std::pair<ObjectType, ObjectID>> pending;
	pending.swap(m_PendingRemovals); // callbacks may destroy objects while we flush, so take the list first
	for (const auto& [type, id] : pending) {
		if (type == ObjectType::Static) RemoveNow<ObjectType::Static>(id);
		else RemoveNow<ObjectType::Dynamic>(id);
	}
}


// If the rect is being set for the first time, the object will be added to static chunk data.
// This helps with performance because since static chunk data doesn't change every frame and only changes when
// an object's rect is added/removed.
// If the rect is being set, the object will be removed from it's current chunk and it's chunks will be
// re-calculated.
void Engine::SetStaticRect(ObjectID id, const Rect& rect)
{
	// Rect can't exist properly
	if (!(rect.w > 0 && rect.h > 0)) return;
	if (id >= m_StaticObjectLocations.size()) return;

	const uint32_t i = m_StaticObjectLocations[id].idx;
	if (i >= m_StaticObjectCount) return;

	// If the object's collision rect is being set for the first time
	bool HadRect = (m_StaticData.Flags[i] & ObjHasRect) != 0;

	// If the rect is being set (not first time)
	if (HadRect) 
	{
		// If it's the same rect, don't do anything
		if (rect.w == m_StaticData.RectW[i] &&
			rect.h == m_StaticData.RectH[i] &&
			rect.x == m_StaticData.RectX[i] &&
			rect.y == m_StaticData.RectY[i]) return;

		// Else remove it's collision rects from the chunks it's currently in 
		// so they can be recalculated
		RemoveStaticRectFromChunks(id);
	}

	// Set data in arrays
	m_StaticData.RectX[i] = rect.x; m_StaticData.RectY[i] = rect.y;
	m_StaticData.RectW[i] = rect.w; m_StaticData.RectH[i] = rect.h;

	if (!HadRect) {
		// Set the object's flag
		m_StaticData.Flags[i] |= ObjHasRect;
	}

	// Get data
	const float x0 = m_StaticData.XPositions[i] + m_StaticData.RectX[i];
	const float y0 = m_StaticData.YPositions[i] + m_StaticData.RectY[i];
	const float ox = x0 + m_StaticData.RectW[i];
	const float oy = y0 + m_StaticData.RectH[i];

	// Add object to every chunk it's collision rectangle collides with
	const int32_t cx0 = Chunk::Of(x0), cx1 = Chunk::Of(ox); // Top-Left corner's chunk
	const int32_t cy0 = Chunk::Of(y0), cy1 = Chunk::Of(oy); // Bottom-Right corner's chunk
	for (int32_t cy = cy0; cy <= cy1; ++cy) {
		for (int32_t cx = cx0; cx <= cx1; ++cx) {
			m_StaticGrid.Insert(cx, cy, id);
		}
	}
}

// Removes a static object's collision rectangle from a chunk
void Engine::RemoveStaticRectFromChunks(ObjectID id) {
	const uint32_t idx = LocationsOf<ObjectType::Static>()[id].idx;
	if (idx >= m_StaticObjectCount) return;

	const float x0 = m_StaticData.XPositions[idx] + m_StaticData.RectX[idx];
	const float y0 = m_StaticData.YPositions[idx] + m_StaticData.RectY[idx];
	const float ox = x0 + m_StaticData.RectW[idx];
	const float oy = y0 + m_StaticData.RectH[idx];

	// Remove object from every chunk it's collision rectangle used to collide with
	const int32_t cx0 = Chunk::Of(x0), cx1 = Chunk::Of(ox); // Top-Left corner's chunk
	const int32_t cy0 = Chunk::Of(y0), cy1 = Chunk::Of(oy); // Bottom-Right corner's chunk
	for (int32_t cy = cy0; cy <= cy1; ++cy) {
		for (int32_t cx = cx0; cx <= cx1; ++cx) {
			m_StaticGrid.Remove(cx, cy, id);
		}
	}
}

void Engine::SetDynamicRect(ObjectID id, const Rect& rect)
{
	const uint32_t i = m_DynamicObjectLocations[id].idx;
	m_DynamicData.RectX[i] = rect.x; m_DynamicData.RectY[i] = rect.y;
	m_DynamicData.RectW[i] = rect.w; m_DynamicData.RectH[i] = rect.h;
	if (rect.w > 0 && rect.h > 0) m_DynamicData.Flags[i] |= ObjHasRect;
	else m_DynamicData.Flags[i] &= static_cast<uint8_t>(~ObjHasRect);
}


GameObject<ObjectType::Dynamic>* Engine::GetDynamicObject(ObjectID id) const {
	return id < m_DynamicObjectInstances.size() ? m_DynamicObjectInstances[id] : nullptr;
}
GameObject<ObjectType::Static>* Engine::GetStaticObject(ObjectID id) const {
	return id < m_StaticObjectInstances.size() ? m_StaticObjectInstances[id] : nullptr;
}


void Engine::RunObjectUpdateFunctions()
{
	const float delta = static_cast<float>(m_DeltaTime);
	for (size_t i = 0; i < m_DynamicObjectInstances.size(); ++i) // index loop: callbacks may create objects
		if (auto* obj = m_DynamicObjectInstances[i]) obj->RunUpdateFunction(delta);
	for (size_t i = 0; i < m_StaticObjectInstances.size(); ++i)
		if (auto* obj = m_StaticObjectInstances[i]) obj->RunUpdateFunction(delta);
}
