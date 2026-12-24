#pragma once

#include <functional>
#include <utility>
#include <vector>
#include <string>
#include <format>
#include <stdexcept>

#include <spdlog/spdlog.h>

#include "Types.hpp"
#include "Engine.hpp"


template <ObjectType Type>
	requires RegisteredObjectTypes<Type>
class GameObject
{

// Callbacks are std::function, so a lambda capturing your own class ("this") works:
//   SetUpdateFunction([this](float dt) { Update(dt); });
using UpdateCallback = std::function<void(float delta)>;
using StaticCollisionCallback = std::function<void(GameObject<ObjectType::Static>& other)>;
using DynamicCollisionCallback = std::function<void(GameObject<ObjectType::Dynamic>& other)>;

private:
	// The engine that currently owns all the objects. Set by the engine in its constructor
	inline static Engine* EngineInstance = nullptr;

	ObjectID ID = UINT32_MAX;  // UINT32_MAX = destroyed
	uint64_t Generation = 0;   // which engine this object was created in
	void* UserData = nullptr;

	UpdateCallback m_UpdateFunction;
	StaticCollisionCallback m_StaticCollisionFunction;
	DynamicCollisionCallback m_DynamicCollisionFunction;

	ObjectData<Type>* Data = nullptr;

	[[nodiscard]] inline bool EngineIsMine() const {
		return EngineInstance != nullptr && EngineInstance->m_Generation == Generation && ID != UINT32_MAX;
	}

public:
	friend class Engine;

	// Delete Copy Constructor & Copy Assignment
	GameObject(const GameObject&) = delete;
	GameObject& operator=(const GameObject&) = delete;

	// Delete Move Constructor & Move Assignment
	GameObject(GameObject&&) = delete;
	GameObject& operator=(GameObject&&) = delete;


	GameObject(ObjectCreationData& creationData) {
		if (EngineInstance == nullptr) {
			throw std::runtime_error("Blokk Error: Engine not created before creating GameObject");
		}

		Generation = EngineInstance->m_Generation;
		if constexpr (Type == ObjectType::Static) {
			EngineInstance->AddStaticObject(creationData, this);
			Data = &EngineInstance->m_StaticData;
		}
		else if constexpr (Type == ObjectType::Dynamic) {
			EngineInstance->AddDynamicObject(creationData, this);
			Data = &EngineInstance->m_DynamicData;
		}
	}

	// Destroying a GameObject removes it from the engine (if the engine still exists).
	~GameObject() { Destroy(); }

	// Removes this object from the world. Safe to call from update and collision functions.
	void Destroy() {
		if (EngineIsMine()) EngineInstance->RemoveObject(Type, ID);
		ID = UINT32_MAX;
		Data = nullptr;
	}

	[[nodiscard]] bool IsAlive() const { return EngineIsMine(); }
	[[nodiscard]] ObjectID GetID() const { return ID; }

	// Free storage for your own use, e.g. a pointer back to your game's entity. The engine never touches it.
	void SetUserData(void* data) { UserData = data; }
	[[nodiscard]] void* GetUserData() const { return UserData; }


	// Velocity (dynamic objects) -----------------------------

	inline void SetVelocity(const vec2 _vel) requires (Type == ObjectType::Dynamic) {
		uint32_t idx = GetIdx();
		Data->XVelocities[idx] = _vel.x;
		Data->YVelocities[idx] = _vel.y;
	}

	[[nodiscard]] inline vec2 GetVelocity() requires (Type == ObjectType::Dynamic) {
		uint32_t idx = GetIdx();
		return vec2(Data->XVelocities[idx], Data->YVelocities[idx]);
	}
	[[nodiscard]] inline vector2<float&> GetVelocityRef() requires (Type == ObjectType::Dynamic) {
		uint32_t idx = GetIdx();
		return vector2<float&>(Data->XVelocities[idx], Data->YVelocities[idx]);
	}

	// 1 = normal gravity, 0 = floats, negative = falls upward
	void SetGravityScale(float scale) requires (Type == ObjectType::Dynamic) { Data->GravityScales[GetIdx()] = scale; }

	// Which sides touched something solid during the last update (ContactSide bits)
	[[nodiscard]] uint8_t GetContacts() requires (Type == ObjectType::Dynamic) { return Data->Contacts[GetIdx()]; }
	[[nodiscard]] bool IsOnGround() requires (Type == ObjectType::Dynamic) { return (GetContacts() & ContactDown) != 0; }
	[[nodiscard]] bool IsOnCeiling() requires (Type == ObjectType::Dynamic) { return (GetContacts() & ContactUp) != 0; }
	[[nodiscard]] bool IsTouchingWall() requires (Type == ObjectType::Dynamic) { return (GetContacts() & (ContactLeft | ContactRight)) != 0; }

	// Collision layer mask: bit n set = collides with objects on layer n (default: all layers)
	void SetCollisionMask(uint32_t mask) requires (Type == ObjectType::Dynamic) { Data->Masks[GetIdx()] = mask; }

	// Pushable dynamic objects are pushed apart when they overlap (default: on)
	void SetPushable(bool pushable) requires (Type == ObjectType::Dynamic) { SetFlag(ObjPushable, pushable); }

	// While true this object passes through one-way platforms (so it can drop down through them)
	void SetDropThrough(bool drop) requires (Type == ObjectType::Dynamic) { SetFlag(ObjDropThrough, drop); }


	// Position ---------------------------------------------

	void SetPosition(const vec2 _pos) {
		uint32_t idx = GetIdx();
		Data->XPositions[idx] = _pos.x;
		Data->YPositions[idx] = _pos.y;
		if constexpr (Type == ObjectType::Static) EngineInstance->m_StaticDirty = true;
	}

	[[nodiscard]] inline vec2 GetPosition() {
		uint32_t idx = GetIdx();
		return vec2(Data->XPositions[idx], Data->YPositions[idx]);
	}
	[[nodiscard]] inline vector2<float&> GetPositionRef() {
		uint32_t idx = GetIdx();
		return vector2<float&>(Data->XPositions[idx], Data->YPositions[idx]);
	}

	// Collisions -------------------------------------

	// Sets the hitbox: x, y = offset from the position, w, h = size
	void SetCollisionRect(const Rect& rect) {
		if constexpr (Type == ObjectType::Dynamic) EngineInstance->SetDynamicRect(ID, rect);
		else if constexpr (Type == ObjectType::Static) EngineInstance->SetStaticRect(ID, rect);
	}

	[[nodiscard]] bool HasCollisionRect() { return (Data->Flags[GetIdx()] & ObjHasRect) != 0; }

	// A trigger reports overlaps (see Engine::GetContactEvents) but never blocks anything
	void SetTrigger(bool trigger) { SetFlag(ObjTrigger, trigger); }

	// Static only: solid only when something lands on it from above
	void SetOneWay(bool oneWay) requires (Type == ObjectType::Static) { SetFlag(ObjOneWay, oneWay); }

	// Collision layer (0..31). Other objects choose which layers they collide with using their mask.
	void SetCollisionLayer(uint8_t layer) {
		Data->Layers[GetIdx()] = layer & 31;
		if constexpr (Type == ObjectType::Static) EngineInstance->m_StaticDirty = true;
	}

	// Drawing -----------------------------------------

	void SetVisible(bool visible) { SetFlag(ObjVisible, visible); }
	void SetFlipX(bool flip) { SetFlag(ObjFlipX, flip); }
	// 0 is drawn first (behind), kDrawLayers-1 last (in front)
	void SetDrawLayer(uint8_t layer) { Data->DrawLayers[GetIdx()] = layer < kDrawLayers ? layer : kDrawLayers - 1; }

	// Animations -------------------------------------------------------------

	// Sets the frame of the current animation. Does nothing if the frame doesn't exist in it (or there is no animation)
	void SetFrameNumber(uint32_t num) {
		const uint32_t idx = GetIdx();
		const uint32_t anim = Data->AnimationNumbers[idx];
		if (anim == UINT32_MAX || num >= EngineInstance->GetAnimationFrameCount(anim)) return;
		Data->FrameNumbers[idx] = num;
		Data->AnimTimers[idx] = 0.0f;
	}

	[[nodiscard]] uint32_t GetFrameNumber() { return Data->FrameNumbers[GetIdx()]; }

	// Sets the animation by the name it was given in the Engine (see Engine::CreateAnimation).
	// Setting the animation that is already playing does nothing, unless 'restart' is true.
	void SetAnimation(const std::string& name, bool restart = false)
	{
		const uint32_t animationIndex = EngineInstance->GetAnimationIndex(name);
		if (animationIndex == UINT32_MAX) {
			auto err_str = std::format("Animation '{}' does not exist in GameObject::SetAnimation()", name);
			throw std::runtime_error(err_str);
		}

		const uint32_t idx = GetIdx();
		if (Data->AnimationNumbers[idx] == animationIndex && !restart) return;

		Data->AnimationNumbers[idx] = animationIndex;
		Data->FrameNumbers[idx] = 0;
		Data->AnimTimers[idx] = 0.0f;
		Data->Flags[idx] &= static_cast<uint8_t>(~ObjAnimDone);
	}

	// True once a non-looping animation has reached its last frame
	[[nodiscard]] bool IsAnimationFinished() { return (Data->Flags[GetIdx()] & ObjAnimDone) != 0; }

	// Custom functions -------------------------------------------

	// Runs every frame, before physics. Pass nullptr (or nothing) to remove it.
	void SetUpdateFunction(UpdateCallback func) { m_UpdateFunction = std::move(func); }

	// Runs when this object hits a solid or trigger static object (dynamic objects only do something useful here)
	void SetStaticCollisionFunction(StaticCollisionCallback func) {
		if constexpr (Type == ObjectType::Static) {
			spdlog::error("Blokk Error: Static objects cannot have a static collision function as static objects can't collide with other static objects");
		}
		m_StaticCollisionFunction = std::move(func);
	}

	// Runs when this object overlaps another dynamic object
	void SetDynamicCollisionFunction(DynamicCollisionCallback func) { m_DynamicCollisionFunction = std::move(func); }

	void RunStaticCollisionFunction(GameObject<ObjectType::Static>* obj) {
		if (m_StaticCollisionFunction && obj) m_StaticCollisionFunction(*obj);
	}
	void RunStaticCollisionFunction(GameObject<ObjectType::Static>& obj) {
		if (m_StaticCollisionFunction) m_StaticCollisionFunction(obj);
	}
	void RunDynamicCollisionFunction(GameObject<ObjectType::Dynamic>* obj) {
		if (m_DynamicCollisionFunction && obj) m_DynamicCollisionFunction(*obj);
	}
	void RunUpdateFunction(float delta) {
		if (m_UpdateFunction) m_UpdateFunction(delta);
	}

	// Helpers ---------------------------------------------------

	[[nodiscard]] inline uint32_t GetIdx() {
		if constexpr (Type == ObjectType::Static) return EngineInstance->m_StaticObjectLocations[ID].idx;
		else return EngineInstance->m_DynamicObjectLocations[ID].idx;
	}

	[[nodiscard]] inline ObjectType GetType() { return Type; }

private:
	void SetFlag(ObjectFlag flag, bool on) {
		uint8_t& f = Data->Flags[GetIdx()];
		if (on) f |= flag; else f &= static_cast<uint8_t>(~flag);
	}
};
