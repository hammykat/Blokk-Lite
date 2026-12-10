#pragma once

#include "miniaudio.h"
#include "raylib.h"

#include <robin_map.h>

#include <unordered_map>
#include <string>
#include <vector>
#include <filesystem>
#include <functional>
#include <memory>

#include "Types.hpp"
#include "coordinate_tree.hpp"

using ObjectID = uint32_t;

struct ObjectLocation {
    ObjectID collisionRectIdx;
    ObjectID instanceIdx;
    ObjectID idx;
    ObjectType type;
};


template <ObjectType Type>
    requires RegisteredObjectTypes<Type>
class GameObject;


template<ObjectType objType>
[[nodiscard]] inline GameObject<objType>& GetObjectInstance(ObjectLocation& _data);

template <ObjectType ObjectType_>
struct ObjectData {};

template<>
struct ObjectData<ObjectType::Dynamic> {
    std::vector<float> XPositions;
    std::vector<float> YPositions;

    std::vector<float> XVelocities;
    std::vector<float> YVelocities;

    std::vector<uint32_t> FrameNumbers;
    std::vector<uint32_t> AnimationNumbers;
};
template<>
struct ObjectData<ObjectType::Static> {
    std::vector<float> XPositions;
    std::vector<float> YPositions;

    std::vector<uint32_t> FrameNumbers;
    std::vector<uint32_t> AnimationNumbers;
};



class Engine
{

private:
    friend class GameObject<ObjectType::Static>;
    friend class GameObject<ObjectType::Dynamic>;

    // Collisions
    const uint32_t CollisionChunkSize = 1024;
    std::vector<Rect> m_CollisionRectangles;

    // Sound
    ma_engine m_AudioEngine;
    tsl::robin_map<std::string, uint32_t> m_SoundNames;
    std::vector<std::vector<ma_sound>> m_Sounds;
    tsl::robin_map<uint32_t, uint32_t> m_SoundPoolSizes;
    tsl::robin_map<uint32_t, uint32_t> m_CurrentInstanceIndex;

    // Animations
    // An animation is a list of frames (raylib textures). m_Animations[AnimationIndex][FrameIndex]
    // m_AnimationNames turns the name of an animation into its AnimationIndex
    tsl::robin_map<std::string, uint32_t> m_AnimationNames;
    std::vector<std::vector<Texture2D>> m_Animations; // Frames for each animation
    std::vector<uint32_t> m_AnimationSizes; // The number of frames in each animation
    uint32_t m_AnimationCount = 0; // How many animations have been created

    // Object data
    ObjectData<ObjectType::Static> m_StaticData{};
    ObjectData<ObjectType::Dynamic> m_DynamicData{};

    // Collisions
	CoordinateTree2D<ObjectLocation*> m_DynamicChunkData;
	CoordinateTree2D<ObjectLocation*> m_StaticChunkData;

    // Index data
    std::vector<ObjectLocation> m_DynamicObjectLocations;
    std::vector<ObjectLocation> m_StaticObjectLocations;
    std::vector<GameObject<ObjectType::Dynamic>*> m_DynamicObjectInstances;
    std::vector<GameObject<ObjectType::Static>*> m_StaticObjectInstances;
    uint32_t m_ObjectCount = 0;
    uint32_t m_DynamicObjectCount = 0;
    uint32_t m_StaticObjectCount = 0;
    double m_DeltaTime = 0.0f;

    void RunCollisions();
    void RenderFrame();

    // Helpers
    template<ObjectType objType>
    GameObject<objType>& GetObjectInstance(ObjectLocation& _data);

	// Handling objects ----------------------------------------

    void RunObjectUpdateFunctions();

    void RegisterStaticCollisionRect(const Rect& rect, GameObject<ObjectType::Static>* object);
    void RegisterDynamicCollisionRect(const Rect& rect, GameObject<ObjectType::Dynamic>* object);

	void AddStaticObject(ObjectCreationData& creationData, GameObject<ObjectType::Static>* object);
	void AddDynamicObject(ObjectCreationData& creationData, GameObject<ObjectType::Dynamic>* object);

    void RemoveStaticObject(ObjectID ID);
    void RemoveDynamicObject(ObjectID ID);

    void SwapStaticObjects(const uint32_t idx1, const uint32_t idx2);
    void SwapDynamicObjects(const uint32_t idx1, const uint32_t idx2);

public:
    Engine();
    ~Engine();

    // Delete Copy Constructor & Copy Assignment
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // Delete Move Constructor & Move Assignment
    Engine(Engine&&) = delete;
    Engine& operator=(Engine&&) = delete;

    void ExecuteFrame() 
    {
        m_DeltaTime = GetFrameTime();
        RunObjectUpdateFunctions();

        // Run collisions, update positions
        RunCollisions();

        // Render all objects
        BeginDrawing();
            RenderFrame();
        EndDrawing();
    }


    // Sounds ----------------------------------------

    void LoadSound(const std::filesystem::path& path, const std::string& name, uint32_t maxConcurrentInstances = 1);
    void PlaySoundEffect(const std::string& name, float volume = 100.0f);
    void StopSound(const std::string& name);
    void ClearSounds();

    // Animations --------------------------------------

    // Textures can only be loaded after raylib's InitWindow(), because they live on the GPU.

    // Creates an animation called 'name' and loads every file in 'paths' as a frame, in order
    void CreateAnimation(const std::vector<std::filesystem::path>& paths, const std::string& name);

    // Creates an animation called 'name' with no frames. Use AddAnimationFrame() to fill it
    void CreateEmptyAnimation(const std::string& name);

    // Loads the file at 'path' and adds it as the last frame of the animation called 'name'
    void AddAnimationFrame(const std::string& name, const std::filesystem::path& path);

    // Unloads every animation. Objects that were using an animation must be given a new one afterwards
    void ClearAnimations();

    // Returns the index of the animation called 'name', or UINT32_MAX if there is none
    [[nodiscard]] uint32_t GetAnimationIndex(const std::string& name) const;

    // Returns how many frames an animation has, or 0 if there is no animation at that index
    [[nodiscard]] uint32_t GetAnimationFrameCount(uint32_t animationIndex) const;

    [[nodiscard]] const std::vector<std::vector<Texture2D>>& GetAnimations() const { return m_Animations; }
};
