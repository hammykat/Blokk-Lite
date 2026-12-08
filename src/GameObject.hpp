#pragma once

#include <vector>
#include <string>
#include <format>
#include <stdexcept>

#include "Types.hpp"
#include "Engine.hpp"

template <ObjectType Type>
concept RegisteredObjectTypes = Type == ObjectType::Dynamic || Type == ObjectType::Static;

template <ObjectType Type>
	requires RegisteredObjectTypes<Type>
class GameObject
{

using UpdateFunctionPtr = void(GameObject<Type>::*)(float delta);
using StaticCollisionFunctionPtr = void(GameObject<Type>::*)(GameObject<ObjectType::Static>& Object);
using DynamicCollisionFunctionPtr = void(GameObject<Type>::*)(GameObject<ObjectType::Dynamic>& Object);
using RectHandle = Handle<std::vector<Rect>>;

private:
	// The engine that currently owns all the objects. Set by the engine in its constructor
	inline static Engine* EngineInstance = nullptr; 

	ObjectID ID;
	RectHandle CollisionRect;

	UpdateFunctionPtr UpdateFunction = nullptr;
	StaticCollisionFunctionPtr StaticCollisionFunction = nullptr;
	DynamicCollisionFunctionPtr DynamicCollisionFunction = nullptr;

	ObjectData<Type>* Data;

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

		EngineInstance->AddObject(creationData, this);


		if constexpr (Type == ObjectType::Static) {
			Data = &EngineInstance->m_StaticData;
		}
		else if constexpr (Type == ObjectType::Dynamic) {
			Data = &EngineInstance->m_DynamicData;
		}
	}


	inline void SetVelocity(const vec2 _vel) {
		uint32_t idx = GetIdx();
		Data->XVelocities[idx] = _vel.x;
		Data->YVelocities[idx] = _vel.y;
	}

	[[nodiscard]] inline vec2 GetVelocity() {
		uint32_t idx = GetIdx();
		return vec2(Data->XVelocities[idx], Data->YVelocities[idx]);
	}
	[[nodiscard]] inline vector2<float&> GetVelocityRef() {
		uint32_t idx = GetIdx();
		return vector2<float&>(Data->XVelocities[idx], Data->YVelocities[idx]);
	}


	void SetPosition(const vec2 _pos) {
		uint32_t idx = GetIdx();
		Data->XPositions[idx] = _pos.x;
		Data->YPositions[idx] = _pos.y;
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

	void SetCollisionRect(const Rect& rect) {
		if (CollisionRect.IsValid()) {
			// Set the var
			CollisionRect.get() = rect;	
		}
		else {
			// Tell engine to register
			EngineInstance->RegisterCollisionRect(rect, this);
		}
	}

	// Animations -------------------------------------------------------------

	// Sets the frame of the current animation. Does nothing if the frame doesn't exist in the current animation
	// (or if the object has no animation yet)
	void SetFrameNumber(uint32_t num) {
		Data->FrameNumbers[GetIdx()] = num;
	}

	// Sets the animation by the name it was given in the Engine (see Engine::CreateAnimation)
	void SetAnimation(const std::string& name) 
	{
		// Look up the name in the Engine to get the animation's index
		const uint32_t animationIndex = EngineInstance->GetAnimationIndex(name);
		if (animationIndex == UINT32_MAX) {
			auto err_str = std::format("Animation '{}' does not exist in GameObject::SetAnimation()", name);
			throw std::runtime_error(err_str);
		}

		Data->AnimationNumbers[GetIdx()] = animationIndex;
		Data->FrameNumbers[GetIdx()] = FrameNumber;

		// If the current frame doesn't exist in the new animation, go back to the first one
		if (FrameNumber.get() >= EngineInstance->GetAnimationFrameCount(animationIndex))
			FrameNumber.get() = 0;
	}

	// Custom functions -------------------------------------------

	// Sets the custom update function for this game object
	void SetUpdateFunction(UpdateFunctionPtr func) {
		UpdateFunction = func;
	}

	// Sets the custom collision callback function for this game object
	void SetStaticCollisionFunction(StaticCollisionFunctionPtr func) {
		if constexpr (Type == ObjectType::Static) {
			throw std::runtime_error("Blokk Error: Static objects cannot have a static collision function as static objects can't collide with other static objects"););
		}
		StaticCollisionFunction = func;
	}

	void SetDynamicCollisionFunction(DynamicCollisionFunctionPtr func) {
		DynamicCollisionFunction = func;
	}

	void RunStaticCollisionFunction(GameObject<ObjectType::Static>* obj) {
		if (StaticCollisionFunction != nullptr) {
			(this->*StaticCollisionFunction)(*obj);
		}
	}

	void RunDynamicCollisionFunction(GameObject<ObjectType::Dynamic>* obj) {
		if (DynamicCollisionFunction != nullptr) {
			(this->*DynamicCollisionFunction)(*obj);
		}
	}

	void RunStaticCollisionFunction(GameObject<ObjectType::Static>& obj) {
		if (StaticCollisionFunction != nullptr) {
			(this->*StaticCollisionFunction)(obj);
		}
	}

	void RunUpdateFunction(float delta) {
		if (UpdateFunction != nullptr) {
			(this->*UpdateFunction)(delta);
		}
	}

	// Helpers ---------------------------------------------------

	[[nodiscard]] inline uint32_t GetIdx() {
		if constexpr (Type == ObjectType::Static)
			return EngineInstance->m_StaticObjectLocations[ID].idx;
		else if constexpr (Type == ObjectType::Dynamic) {
			return EngineInstance->m_DynamicObjectLocations[ID].idx;
		}
	}
	
	[[nodiscard]] inline ObjectType GetType() {
		return Type;
	}
};
