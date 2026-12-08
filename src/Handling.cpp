#include "Engine.hpp"
#include "GameObject.hpp"

#include <xsimd/xsimd.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>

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
	spdlog::info("SIMD type detected: {}", xsimd::best_architecture().name());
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



template <ObjectType ObjectType_>
void Engine::AddObjectFn(ObjectCreationData& creationData, GameObject<ObjectType_>* object) 
{
	// Index in data
	uint32_t idx = data.XPositions.size() - 1;
	
	// Set object ID
	if constexpr (ObjectType_ == ObjectType::Dynamic) {
		object->ID = m_DynamicObjectLocations.size();
	}
	else if constexpr (ObjectType_ == ObjectType::Static) {
		object->ID = m_StaticObjectLocations.size();
	}

	ObjectData* data;
	if constexpr (ObjectType_ == ObjectType::Dynamic) {
		data = &m_DynamicData;
		m_DynamicObjectLocations.push_back({ object, idx, creationData.type });

		// Velocity
		auto& vel = creationData.velocity;
		data->XVelocities.push_back(vel.x);
		data->YVelocities.push_back(vel.y);
	}
	else if constexpr (ObjectType_ == ObjectType::Static) {
		data = &m_StaticData;
		m_StaticObjectLocations.push_back({ object, idx, creationData.type });
	}

	// Position
	auto& pos = creationData->position;
	data->XPositions.push_back(pos.x);
	data->YPositions.push_back(pos.y);

	// Animation data
	data->AnimationNumbers.push_back(GetAnimationIndex(creationData.animationName));
	data->FrameNumbers.push_back(creationData.frameNumber);

	// Counter
	m_ObjectCount++;
}


// Removes an object (the index passed is it's index in the location data)
// Uses swap and remove for O(1) speeds
template <ObjectType ObjectType_>
void Engine::RemoveObjectFn(ObjectID _id) {
	ObjectLocation<ObjectType_>* location = nullptr;
	ObjectData<ObjectType_>* data = nullptr;
	if constexpr (ObjectType_ == ObjectType::Dynamic) {
		location = &m_DynamicObjectLocations[idx];
		data = &m_DynamicData;
	}
	else if constexpr (ObjectType_ == ObjectType::Static) {
		location = &m_StaticObjectLocations[idx];
		data = &m_StaticData;
	}

	// Swap the object's data with the last index in the vectors
	uint32_t lastIdx = data->XPositions.size() - 1;
	if (idx != lastIdx) {
		std::swap(data->XPositions[idx], data->XPositions[lastIdx]); // X position
		std::swap(data->YPositions[idx], data->YPositions[lastIdx]); // Y position

		if constexpr (ObjectType_ == ObjectType::Dynamic) {
			std::swap(data->XVelocities[idx], data->XVelocities[lastIdx]); // X velocity
			std::swap(data->YVelocities[idx], data->YVelocities[lastIdx]); // Y velocity
		}

		std::swap(data->FrameNumbers[idx], data->FrameNumbers[lastIdx]); // Frame number
		std::swap(data->AnimationNumbers[idx], data->AnimationNumbers[lastIdx]); // Animation number
	}

	// Resize all vectors to remove the last index
	uint32_t newSize = lastIdx;
	data.XPositions.resize(newSize);
	data.YPositions.resize(newSize);
	if (location.type == ObjectType::Dynamic) {
		data.XVelocities.resize(newSize);
		data.YVelocities.resize(newSize);
	}
	data.FrameNumbers.resize(newSize);
	data.AnimationNumbers.resize(newSize);
}



void Engine::RegisterCollisionRect(Rect& rect, GameObject* object) 
{
	uint32_t idx = m_CollisionRectangles.size();
	object->EngineIndexesData.get().collisionRect = idx;
	object->CollisionRect.Set(m_CollisionRectangles, idx);
	m_CollisionRectangles.push_back(rect);
}

