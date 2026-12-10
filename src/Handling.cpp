#include "Types.hpp"
#include "Engine.hpp"
#include "GameObject.hpp"

#include <xsimd/xsimd.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>

#include <vector>
#include <memory>
#include <iterator>
#include <cstdio>
#include <utility>


void InitLogging() {
	try {
		// Create a combined logger that writes to both console and a file named "blokklite.log"
		auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
		auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("../Debug/BlokkLog/blokklite.log", true);

		std::vector<spdlog::sink_ptr> sinks{ console_sink, file_sink };
		auto logger = std::make_shared<spdlog::logger>("BlokkLogger", begin(sinks), end(sinks));

		spdlog::set_default_logger(logger);
		spdlog::set_level(spdlog::level::debug); // Set global log level

		spdlog::info("Logging initialized. Writing to console and logs/blokklite.log");
	}
	catch (const spdlog::spdlog_ex& ex) {
		std::fprintf(stderr, "Log initialization failed: %s\n", ex.what());
	}
}



// Constructor (initializes the AudioEngine)
Engine::Engine()
{
	spdlog::info("SIMD type detected: {}", xsimd::best_arch().name());
	spdlog::info("Initializing Blokk Engine...");

	// Initialize spdlog properly
	InitLogging();
	spdlog::info("Successfully initialized Blokk logging");


	// Initialize the miniaudio engine with default settings
	if (ma_engine_init(nullptr, &m_AudioEngine) != MA_SUCCESS) {
		spdlog::error("ERROR: Failed to initialize audio engine!");
	}
	spdlog::info("Successfully initialized audio engine");

	// Set this engine instance as the active one for handles/objects
	GameObject<ObjectType::Dynamic>::EngineInstance = this;
	GameObject<ObjectType::Static>::EngineInstance = this;

	spdlog::info("Set GameObject engine instance");
	spdlog::info("Successfully initialized Blokk Engine");
}

// Destructor (Uninitializes the AudioEngine, cleans up all the sounds)
Engine::~Engine()
{
	// Clean up all loaded sound assets 
	ClearSounds();
	spdlog::info("Successfully cleared Blokk Engine sound assets");

	// Unload all animation textures (must happen before the window closes)
	ClearAnimations();

	// Uninitialize the engine itself
	ma_engine_uninit(&m_AudioEngine);
	spdlog::info("Successfully uninitialized audio engine");

	spdlog::info("Successfully uninitialized engine");
}



void Engine::AddStaticObject(ObjectCreationData& creationData, GameObject<ObjectType::Static>* object) {
	uint32_t idx = m_StaticObjectCount;
	object->ID = idx;

	m_StaticObjectInstances.push_back(object);
	m_StaticObjectLocations.push_back({ UINT32_MAX, idx, idx, ObjectType::Static });

	float x = creationData.position.x;
	float y = creationData.position.y;
	m_StaticData.XPositions.push_back(x);
	m_StaticData.YPositions.push_back(y);
	m_StaticData.FrameNumbers.push_back(0);

	if (creationData.animationName.empty()) {
		m_StaticData.AnimationNumbers.push_back(UINT32_MAX);
	}
	else {
		m_StaticData.AnimationNumbers.push_back(
			GetAnimationIndex(creationData.animationName));
	}

	m_StaticObjectCount++;
	m_ObjectCount++;
}


void Engine::AddDynamicObject(ObjectCreationData& creationData, GameObject<ObjectType::Dynamic>* object) {
	uint32_t idx = m_DynamicObjectCount;
	object->ID = idx;
	m_DynamicObjectLocations.push_back({UINT32_MAX, idx, idx, ObjectType::Static});

	float x = creationData.position.x;
	float y = creationData.position.y;
	m_DynamicData.XPositions.push_back(x);
	m_DynamicData.YPositions.push_back(y);
	m_DynamicData.FrameNumbers.push_back(creationData.frameNumber);
	
	if (creationData.animationName.empty()) {
		m_DynamicData.AnimationNumbers.push_back(UINT32_MAX);
	}
	else {
		m_DynamicData.AnimationNumbers.push_back(
			GetAnimationIndex(creationData.animationName));
	}

	m_DynamicObjectCount++;
	m_ObjectCount++;
}


void Engine::RegisterStaticCollisionRect(const Rect& rect, GameObject<ObjectType::Static>* object) 
{
	ObjectLocation& location = m_StaticObjectLocations[object->ID];
	if (location.collisionRectIdx != UINT32_MAX) {
		// Replace rect in data
		m_CollisionRectangles[location.collisionRectIdx] = rect;
	}
	else {
		// Add rect to data
		m_CollisionRectangles.push_back(rect);
		location.collisionRectIdx = static_cast<uint32_t>(m_CollisionRectangles.size() - 1);

		// Add object to chunk data
		vec2 pos = object->GetPosition();
		ivec2 coord = { static_cast<int32_t>(pos.x) >> 9, static_cast<int32_t>(pos.y) >> 9 };
		if (m_StaticChunkData.Contains(coord)) {
			m_StaticChunkData.AddItem(coord, &m_StaticObjectLocations[object->ID]);
		}
		else {
			m_StaticChunkData.CreateNewGroup(coord, { &m_StaticObjectLocations[object->ID] });
		}
	}
}


void Engine::RegisterDynamicCollisionRect(const Rect& rect, GameObject<ObjectType::Dynamic>* object)
{
	ObjectLocation& location = m_DynamicObjectLocations[object->ID];
	if (location.collisionRectIdx != UINT32_MAX) {
		m_CollisionRectangles[location.collisionRectIdx] = rect;
	}
	else {
		location.collisionRectIdx = m_CollisionRectangles.size() - 1;
		m_CollisionRectangles.push_back(rect);
	}
}


void Engine::RemoveDynamicObject(ObjectID ID) {
	uint32_t idx = m_DynamicObjectLocations[ID].idx;
	uint32_t lastIdx = m_DynamicObjectCount - 1;
	SwapDynamicObjects(idx, lastIdx);

	m_DynamicData.XPositions.resize(lastIdx);
	m_DynamicData.YPositions.resize(lastIdx);
	m_DynamicData.XVelocities.resize(lastIdx);
	m_DynamicData.YVelocities.resize(lastIdx);
	m_DynamicData.FrameNumbers.resize(lastIdx);
	m_DynamicData.AnimationNumbers.resize(lastIdx);
	m_DynamicObjectLocations.resize(lastIdx);
	
	m_DynamicObjectCount--;
	m_ObjectCount--;
}


void Engine::RemoveStaticObject(ObjectID ID) {
	uint32_t idx = m_StaticObjectLocations[ID].idx;
	uint32_t lastIdx = m_StaticObjectCount - 1;
	SwapStaticObjects(idx, lastIdx);

	m_StaticData.XPositions.resize(lastIdx);
	m_StaticData.YPositions.resize(lastIdx);
	m_StaticData.FrameNumbers.resize(lastIdx);
	m_StaticData.AnimationNumbers.resize(lastIdx);
	m_StaticObjectLocations.resize(lastIdx);

	m_StaticObjectCount--;
	m_ObjectCount--;
}


void Engine::SwapDynamicObjects(const uint32_t idx1, const uint32_t idx2) {
	std::swap(m_DynamicData.XPositions[idx1], m_DynamicData.XPositions[idx2]); // x position
	std::swap(m_DynamicData.YPositions[idx1], m_DynamicData.YPositions[idx2]); // y position
	std::swap(m_DynamicData.XVelocities[idx1], m_DynamicData.XVelocities[idx2]); // x velocity
	std::swap(m_DynamicData.YVelocities[idx1], m_DynamicData.YVelocities[idx2]); // y velocity
	std::swap(m_DynamicData.FrameNumbers[idx1], m_DynamicData.FrameNumbers[idx2]); // frame number
	std::swap(m_DynamicData.AnimationNumbers[idx1], m_DynamicData.AnimationNumbers[idx2]); // animation number
	std::swap(m_DynamicObjectLocations[idx1], m_DynamicObjectLocations[idx2]); 
}


void Engine::SwapStaticObjects(const uint32_t idx1, const uint32_t idx2) {
	std::swap(m_StaticData.XPositions[idx1], m_StaticData.XPositions[idx2]); // x position
	std::swap(m_StaticData.YPositions[idx1], m_StaticData.YPositions[idx2]); // y position
	std::swap(m_StaticData.FrameNumbers[idx1], m_StaticData.FrameNumbers[idx2]); // frame number
	std::swap(m_StaticData.AnimationNumbers[idx1], m_StaticData.AnimationNumbers[idx2]); // animation number
	std::swap(m_StaticObjectLocations[idx1], m_StaticObjectLocations[idx2]);
}

