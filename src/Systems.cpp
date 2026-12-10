#define NOMINMAX

#include "Types.hpp"
#include "Engine.hpp"

#include "GameObject.hpp"

#include <xsimd/xsimd.hpp>
#include <algorithm>

#include <spdlog/spdlog.h>

// Helpers ----------------------------------------

template<ObjectType objType>
[[nodiscard]] inline GameObject<objType>& Engine::GetObjectInstance(ObjectLocation& _data) {
    if constexpr (objType == ObjectType::Dynamic) {
        return *(m_DynamicObjectInstances[_data.instanceIdx]);
    }
    else if constexpr (objType == ObjectType::Static) {
        return *(m_StaticObjectInstances[_data.instanceIdx]);
    }
    else {
        static_assert(false, "Unregistered object type in GetObjectInstance()");
    }
}

// Systems --------------------------------------------------------------------

void Engine::RunObjectUpdateFunctions() {
    for (auto* obj : m_DynamicObjectInstances) {
        obj->RunUpdateFunction(m_DeltaTime);
    }

    for (auto* obj : m_StaticObjectInstances) {
        obj->RunUpdateFunction(m_DeltaTime);
    }
}

struct UpdatePositionsKernel 
{
	template <typename Arch>
    void operator()(Arch arch, float* XVelocities, float* YVelocities, float* XPositions, float* YPositions, float delta, uint32_t count)
    {
        using Batch = xsimd::batch<float, Arch>;
        constexpr uint32_t inc = Batch::size;
        uint32_t i = 0;

        for (; i + inc <= count; i += inc) {
            Batch XPos = Batch::load_unaligned(XPositions + i);
            Batch YPos = Batch::load_unaligned(YPositions + i);

            Batch XVel = Batch::load_unaligned(XVelocities + i);
            Batch YVel = Batch::load_unaligned(YVelocities + i);

            Batch DeltaTime = Batch(delta);

            XPos += XVel * DeltaTime;
            YPos += YVel * DeltaTime;

            XPos.store_unaligned(XPositions + i);
            YPos.store_unaligned(YPositions + i);
        }

        // Scalar remainder
        for (; i < count; ++i) {
            XPositions[i] += XVelocities[i] * delta;
            YPositions[i] += YVelocities[i] * delta;
        }
	}
};


void UpdateFrameNumbers(uint32_t* FrameNumbers, uint32_t* AnimationNumbers, uint32_t* AnimationSizes, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint32_t AnimationSize = AnimationSizes[AnimationNumbers[i]];
        if (AnimationSize == 0) continue;
        FrameNumbers[i] = (FrameNumbers[i] + 1) % AnimationSizes[AnimationNumbers[i]];
    }
}


// Draws a bunch of objects with raylib.
// Object i is drawn using the animation data AnimData[i] at the position (XPositions[i], YPositions[i]).
// 'Animations' is the Engine's list of animations (see Engine::GetAnimations()).
// Objects without an animation (or with a frame that doesn't exist) are skipped.
// This doesn't call BeginDrawing() or EndDrawing(), the caller does that.
void RenderObjects(
    const std::vector<std::vector<Texture2D>>& Animations,
    const uint32_t* AnimationNumbers,
    const uint32_t* FrameNumbers,
    const float* XPositions,
    const float* YPositions,
    uint32_t count
) {
    const uint32_t animationCount = static_cast<uint32_t>(Animations.size());

    for (uint32_t i = 0; i < count; i++) {
        const uint32_t animationNumber = AnimationNumbers[i];
        const uint32_t frameNumber = FrameNumbers[i];

        // No animation set (UINT32_MAX) or an animation that doesn't exist
        if (animationNumber >= animationCount)
            continue;

        const std::vector<Texture2D>& frames = Animations[animationNumber];

        // No frame set (UINT32_MAX) or a frame that doesn't exist
        if (frameNumber >= frames.size())
            continue;

        DrawTextureV(frames[frameNumber], Vector2{ XPositions[i], YPositions[i] }, WHITE);
    }
}


void RunDynamicIntraChunkCollisions(
    std::vector<float>& XPositions,
    std::vector<float>& YPositions,
    std::vector<float>& XVelocities,
    std::vector<float>& YVelocities,
    std::vector<Rect>& CollisionRects,
    std::vector<ObjectLocation*>& CurrentIndexData,
    std::vector<ObjectLocation*>& NeighborIndexData,
    std::vector<GameObject<ObjectType::Dynamic>*>& ObjectInstances
) {

    uint32_t currentCount = CurrentIndexData.size();
    uint32_t neighborCount = NeighborIndexData.size();
    GameObject<ObjectType::Dynamic>* obj = nullptr; // Object instance
    uint32_t idx;

    // The object checking collisions with
    GameObject<ObjectType::Dynamic>* obj2 = nullptr;

    for (uint32_t i = 0; i < currentCount; i++)
    {
        ObjectLocation& data = *CurrentIndexData[i];

        // No collision set
        idx = data.collisionRectIdx;
        if (idx == UINT32_MAX) continue;
        Rect& rect = CollisionRects[idx];

        idx = data.idx;
        float& x = XPositions[idx]; float& y = YPositions[idx];
        float ox = x + rect.x; float oy = y + rect.y; // Ofsetted position
        float w = rect.w; float h = rect.h;

        idx = data.instanceIdx;
        obj = ObjectInstances[idx];

        for (uint32_t u = 0; u < neighborCount; u++) {
            ObjectLocation& otherData = *NeighborIndexData[u];

            // No collision set
            idx = otherData.collisionRectIdx;
            if (idx == UINT32_MAX)
                continue;
            Rect& rect2 = CollisionRects[idx];

            idx = otherData.idx;
            float& x2 = XPositions[idx];
            float& y2 = YPositions[idx];
            float ox2 = x2 + rect2.x; float oy2 = y2 + rect2.y;
            float w2 = rect2.w; float h2 = rect2.h;
            obj2 = &GetObjectInstance<ObjectType::Dynamic>(otherData);

            if (
                ox + w > ox2 &&
                ox < ox2 + w2 &&
                oy + h > oy2 &&
                oy < oy2 + h2
             ) {
                // Handle a collision!

                // Calculate penetration depths on both axes
                float overlapX = std::min(ox + w, ox2 + w2) - std::max(ox, ox2);
                float overlapY = std::min(oy + h, oy2 + h2) - std::max(oy, oy2);

                // Resolve along the axis of least penetration
                if (overlapX < overlapY) {
                    // Separate horizontally
                    float halfOverlap = overlapX * 0.5f;
                    if (ox < ox2) {
                        x -= halfOverlap;
                        x2 += halfOverlap;
                    }
                    else {
                        x += halfOverlap;
                        x2 -= halfOverlap;
                    }
                }
                else {
                    // Separate vertically
                    float halfOverlap = overlapY * 0.5f;
                    if (oy < oy2) {
                        y -= halfOverlap;
                        y2 += halfOverlap;
                    }
                    else {
                        y += halfOverlap;
                        y2 -= halfOverlap;
                    }
                }

                obj->RunDynamicCollisionFunction(obj2);
                obj2->RunDynamicCollisionFunction(obj);
            }
        }
    }
}


void RunDynamicObjectCollisions(
    std::vector<float>& XPositions,
    std::vector<float>& YPositions,
    std::vector<float>& XVelocities,
    std::vector<float>& YVelocities,
    std::vector<Rect>& CollisionRects,
    std::vector<ObjectLocation*>& IndexData,
    std::vector<GameObject<ObjectType::Dynamic>*>& ObjectInstances
) {
    uint32_t currentCount = IndexData.size();
    GameObject<ObjectType::Dynamic>* obj = nullptr; // Object instance
    uint32_t idx; 

    // The object checking collisions with
    GameObject<ObjectType::Dynamic>* obj2 = nullptr; 
    
    for (uint32_t i = 0; i < currentCount; i++) 
    {
        ObjectLocation& data = *IndexData[i];

        // No collision set
        idx = data.collisionRectIdx;
        if (idx == UINT32_MAX) continue;
        Rect& rect = CollisionRects[idx];

        idx = data.idx;
        float& x = XPositions[idx]; float& y = YPositions[idx];
        float ox = x + rect.x; float oy = y + rect.y; // Ofsetted position
        float w = rect.w; float h = rect.h;

        idx = data.instanceIdx;
        obj = ObjectInstances[idx];

        for (uint32_t u = i + 1; u < currentCount; u++) {
            ObjectLocation& otherData = *IndexData[u];

            // No collision set
			idx = otherData.collisionRectIdx;
            if (idx == UINT32_MAX)
                continue;
            Rect& rect2 = CollisionRects[idx];

			idx = otherData.idx;
            float& x2 = XPositions[idx];
            float& y2 = YPositions[idx];
            float ox2 = x2 + rect2.x; float oy2 = y2 + rect2.y;
            float w2 = rect2.w; float h2 = rect2.h;
            obj2 = &GetObjectInstance<ObjectType::Dynamic>(otherData);

            if (
                ox + w > ox2 &&
                ox < ox2 + w2 &&
                oy + h > oy2 &&
                oy < oy2 + h2
            ) {
                // Handle a collision!

                // Calculate penetration depths on both axes
                float overlapX = std::min(ox + w, ox2 + w2) - std::max(ox, ox2);
                float overlapY = std::min(oy + h, oy2 + h2) - std::max(oy, oy2);

                // Resolve along the axis of least penetration
                if (overlapX < overlapY) {
                    // Separate horizontally
                    float halfOverlap = overlapX * 0.5f;
                    if (ox < ox2) {
                        x -= halfOverlap;
                        x2 += halfOverlap;
                    }
                    else {
                        x += halfOverlap;
                        x2 -= halfOverlap;
                    }
                }
                else {
                    // Separate vertically
                    float halfOverlap = overlapY * 0.5f;
                    if (oy < oy2) {
                        y -= halfOverlap;
                        y2 += halfOverlap;
                    }
                    else {
                        y += halfOverlap;
                        y2 -= halfOverlap;
                    }
                }

                obj->RunDynamicCollisionFunction(obj2);
                obj2->RunDynamicCollisionFunction(obj);
            }
        }
    }
}


void RunDynamicVsStaticObjectCollisions(
	std::vector<float>& StaticXPositions, std::vector<float>& StaticYPositions, // Static positions
    std::vector<float>& DynamicXPositions, std::vector<float>& DynamicYPositions, // Dynamic positions
	std::vector<float>& XVelocities, std::vector<float>& YVelocities, // Dynamic velocities
	std::vector<Rect>& CollisionRects, // Collision rects
	std::vector<ObjectLocation*>& DynamicIndexData, std::vector<ObjectLocation*>& StaticIndexData, // Index data
	std::vector<GameObject<ObjectType::Dynamic>*>& DynamicObjectInstances, std::vector<GameObject<ObjectType::Static>*>& StaticObjectInstances // Object instances
) {
    uint32_t staticCount = StaticIndexData.size();
	uint32_t dynamicCount = DynamicIndexData.size();
    GameObject<ObjectType::Dynamic>* obj = nullptr; // Object instance
    uint32_t idx; 

    // The object checking collisions with
    GameObject<ObjectType::Static>* obj2 = nullptr; 
    
    // Loop over dynamic objects
    for (uint32_t i = 0; i < dynamicCount; i++) 
    {
        ObjectLocation& data = *DynamicIndexData[i];

        // No collision set
        idx = data.collisionRectIdx;
        if (idx == UINT32_MAX) continue;
        Rect& rect = CollisionRects[idx];

        idx = data.idx;
        float& x = DynamicXPositions[idx]; float& y = DynamicYPositions[idx];
        float ox = x + rect.x; float oy = y + rect.y; // Ofsetted position
        float w = rect.w; float h = rect.h;

        idx = data.instanceIdx;
        obj = DynamicObjectInstances[idx];

        // Loop over static objects
        for (uint32_t u = 0; u < staticCount; u++) {
            ObjectLocation& otherData = *StaticIndexData[u];

            // No collision set
			idx = otherData.collisionRectIdx;
            if (idx == UINT32_MAX)
                continue;
            Rect& rect2 = CollisionRects[idx];

			idx = otherData.idx;
            float x2 = StaticXPositions[idx];
            float y2 = StaticYPositions[idx];
            float ox2 = x2 + rect2.x; float oy2 = y2 + rect2.y;
            float w2 = rect2.w; float h2 = rect2.h;

            idx = otherData.instanceIdx;
            obj2 = StaticObjectInstances[idx];

            if (
                ox + w > ox2 &&
                ox < ox2 + w2 &&
                oy + h > oy2 &&
                oy < oy2 + h2
            ) {
                // Handle a collision!

                // Calculate penetration depths on both axes
                float overlapX = std::min(ox + w, ox2 + w2) - std::max(ox, ox2);
                float overlapY = std::min(oy + h, oy2 + h2) - std::max(oy, oy2);

                // Resolve along the axis of least penetration
                if (overlapX < overlapY) {
                    // Separate horizontally
                    if (ox < ox2) {
                        x -= overlapX;
                    }
                    else {
                        x += overlapX;
                    }
                }
                else {
                    // Separate vertically
                    if (oy < oy2) {
                        y -= overlapY;
                    }
                    else {
                        y += overlapY;
                    }
                }

                obj->RunStaticCollisionFunction(obj2);
                obj2->RunDynamicCollisionFunction(obj);
            }
        }
    }
}


// Updates the chunks of objects in the world and arranges them for collision checks
// Hardcoded to chunk sizes of 512, uses SIMD
struct UpdateCollisionChunksKernel
{
    template <typename Arch>
    void operator()(Arch arch,
        float* XPositions, float* YPositions,
        CoordinateTree2D<ObjectLocation*>& chunkContainer,
        std::vector<ObjectLocation>& IndexesData,
        uint32_t count
    ) {
        std::vector<int32_t> chunkXResults(count);
        std::vector<int32_t> chunkYResults(count);

        using FloatBatch = xsimd::batch<float, Arch>;
        using IntBatch = xsimd::batch<int, Arch>;

        constexpr uint32_t inc = FloatBatch::size;
        uint32_t i = 0;

        for (; i + inc <= count; i += inc) {
            FloatBatch XPos = FloatBatch::load_unaligned(XPositions + i);
            FloatBatch YPos = FloatBatch::load_unaligned(YPositions + i);

            IntBatch IntXPos = xsimd::to_int(XPos);
            IntBatch IntYPos = xsimd::to_int(YPos);
            
            IntBatch ChunkX = IntXPos >> 9;
            IntBatch ChunkY = IntYPos >> 9;
            
            ChunkX.store_unaligned(chunkXResults.data() + i);
            ChunkY.store_unaligned(chunkYResults.data() + i);
        }

        // Scalar remainder
        for (; i < count; ++i) {
            chunkXResults[i] = static_cast<int32_t>(XPositions[i]) >> 9;
            chunkYResults[i] = static_cast<int32_t>(YPositions[i]) >> 9;
        }

        for (uint32_t i = 0; i < count; i++) {
            const ivec2 coord = { chunkXResults[i], chunkYResults[i] };
            
            if (!chunkContainer.Contains(coord))
                chunkContainer.CreateNewGroup(coord);

            chunkContainer.AddItem(coord, &IndexesData[i]);
        }
    }
};

namespace {
    auto UpdatePositionsDispatcher = xsimd::dispatch(UpdatePositionsKernel{});
    auto UpdateCollisionChunksDispatcher = xsimd::dispatch(UpdateCollisionChunksKernel{});
}

void Engine::RenderFrame() 
{
    if (m_DynamicObjectCount > 0) {
        // Increment dynamic objects frame numbers
        UpdateFrameNumbers(
            m_DynamicData.FrameNumbers.data(),
            m_DynamicData.AnimationNumbers.data(),
            m_AnimationSizes.data(),
            m_DynamicObjectCount
        );

        // Render all dynamic objects
        RenderObjects(
            m_Animations,
            m_DynamicData.AnimationNumbers.data(),
            m_DynamicData.FrameNumbers.data(),
            m_DynamicData.XPositions.data(),
            m_DynamicData.YPositions.data(),
            m_DynamicData.AnimationNumbers.size()
        );
    }

    if (m_StaticObjectCount > 0) {
        // Increment static objects frame numbers
        UpdateFrameNumbers(
            m_StaticData.FrameNumbers.data(),
            m_StaticData.AnimationNumbers.data(),
            m_AnimationSizes.data(),
            m_StaticObjectCount
        );
        
        // Render all static objects
        RenderObjects(
            m_Animations,
            m_StaticData.AnimationNumbers.data(),
            m_StaticData.FrameNumbers.data(),
            m_StaticData.XPositions.data(),
            m_StaticData.YPositions.data(),
            m_StaticData.AnimationNumbers.size()
        );
    }
}


// Chunks it checks collisions with
// [ ][x][x]
// [ ][x][x]
// [ ][ ][x]
const std::vector<vec2> ChunksToRunCollisionsMap = {
    {1, 0},
    {-1, 1},
    {0, 1},
    {1, 1}
};

inline void GetChunksToRunCollisions(const vec2& tcoord, std::vector<vec2>& outCoords) {
    outCoords.clear();
    outCoords.reserve(ChunksToRunCollisionsMap.size());

    for (const vec2& offset : ChunksToRunCollisionsMap) {
        outCoords.push_back({ tcoord.x + offset.x, tcoord.y + offset.y });
    }
}

void Engine::RunCollisions() 
{
    // Update positions based on velocities
    UpdatePositionsDispatcher(
        m_DynamicData.XVelocities.data(),
        m_DynamicData.YVelocities.data(),
        m_DynamicData.XPositions.data(),
        m_DynamicData.YPositions.data(),
        m_DeltaTime,
        m_DynamicObjectCount
    );

    // Update object chunks
    m_DynamicChunkData.Clear(); 
    UpdateCollisionChunksDispatcher(
        m_DynamicData.XPositions.data(),
        m_DynamicData.YPositions.data(),
        m_DynamicChunkData,
        m_DynamicObjectLocations, 
        m_DynamicObjectCount
    );
    
    std::vector<vec2> currentCoordsToCheck;

    // Run collisions for each chunk
    auto& GroupMap = m_DynamicChunkData.GetGroupMap();
    for (const auto& [chunkCoord, idx] : GroupMap) {
        GetChunksToRunCollisions(chunkCoord, currentCoordsToCheck);

        std::vector<ObjectLocation*>& currentData = m_DynamicChunkData.GetGroup(idx);
        uint32_t firstSize = currentData.size();

        // Collisions inside chunk dynamic objects
        RunDynamicObjectCollisions(
            m_DynamicData.XPositions, m_DynamicData.YPositions,
            m_DynamicData.XVelocities, m_DynamicData.YVelocities,
            m_CollisionRectangles,
            currentData,
			m_DynamicObjectInstances
        );

        // Collisions inside chunk dynamic vs. static objects
        if (m_StaticChunkData.Contains(static_cast<ivec2>(chunkCoord))) {
            std::vector<ObjectLocation*>& currentStaticData = m_StaticChunkData.GetGroup(chunkCoord);
            RunDynamicVsStaticObjectCollisions(
                m_StaticData.XPositions, m_StaticData.YPositions,
                m_DynamicData.XPositions, m_DynamicData.YPositions,
                m_DynamicData.XVelocities, m_DynamicData.YVelocities,
                m_CollisionRectangles,
                currentData, currentStaticData,
                m_DynamicObjectInstances,
                m_StaticObjectInstances
            );
        }

        // Collisions with neighboring DYNAMIC object chunks
        for (const vec2 coord : currentCoordsToCheck) {
            if (!m_DynamicChunkData.Contains(static_cast<ivec2>(coord))) continue;

            auto& data = m_DynamicChunkData.GetGroup(static_cast<ivec2>(coord));

            RunDynamicIntraChunkCollisions(
                m_DynamicData.XPositions, m_DynamicData.YPositions,
                m_DynamicData.XVelocities, m_DynamicData.YVelocities,
                m_CollisionRectangles,
                currentData, data,
                m_DynamicObjectInstances
            );
        }

        // Collisions with neighboring STATIC object chunks
        for (const vec2 coord : currentCoordsToCheck) {
            if (!m_StaticChunkData.Contains(static_cast<ivec2>(coord))) continue;

            auto& data = m_StaticChunkData.GetGroup(static_cast<ivec2>(coord));
            currentData.resize(firstSize);

            RunDynamicVsStaticObjectCollisions(
                m_StaticData.XPositions, m_StaticData.YPositions,
                m_DynamicData.XPositions, m_DynamicData.YPositions,
                m_DynamicData.XVelocities, m_DynamicData.YVelocities,
                m_CollisionRectangles,
                currentData, data,
                m_DynamicObjectInstances,
                m_StaticObjectInstances
            );
        }
    }
}


