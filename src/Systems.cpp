#include "Engine.hpp"
#include "GameObject.hpp"
#include "Simd/Simd.hpp"
#include "Diagnostics.hpp"

#include <algorithm>
#include <cmath>

namespace {
	constexpr float kEps = 0.01f;
	constexpr float kMaxStep = 8.0f;
	constexpr int kMaxSubsteps = 8;
	constexpr int kMaxCellsPerAxis = 64;

	inline bool LayerAllowed(uint32_t mask, uint8_t layer) { return ((mask >> (layer & 31u)) & 1u) != 0; }
	struct Box { float x0, y0, x1, y1; };
	inline bool Overlaps(const Box& a, const Box& b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }
} // namespace


uint32_t Engine::NextStamp() const
{
	if (++m_Stamp == 0) {
		std::fill(m_StaticStamp.begin(), m_StaticStamp.end(), 0u);
		m_Stamp = 1;
	}
	return m_Stamp;
}


// ---- Frame --------------------------------------------------------------------------------------------------------

void Engine::Update(float dt)
{
	if (dt < 0.0f) dt = 0.0f;
	m_DeltaTime = dt;
	m_InUpdate = true;

#ifdef BLOKK_DIAGNOSTICS
		m_FrameDiagnostics.DeltaTime += dt;
#endif

	TimeFunction_RecCond(RunObjectUpdateFunctions(), 
		m_FrameDiagnostics.ObjectUpdateFunctionTime, +=
	);
	TimeFunction_RecCond(UpdateAnimations(dt), 
		m_FrameDiagnostics.AnimationUpdateTime, +=
	);
	RunPhysics(dt);

	m_InUpdate = false;
	TimeFunction_RecCond(
		FlushRemovals(),
		m_FrameDiagnostics.RemovalTime, +=
	);

	m_KeyPressed.fill(0);
	m_KeyReleased.fill(0);
	m_MousePressed = 0;
	m_MouseReleased = 0;
}


// ---- Static collision grid ----------------------------------------------------------------------------------------

// Static objects rarely change, and since objects already update the chunk grid on change,
// it doesn't really have too big of a purpose other than to garuntee and clean rebuild
void Engine::RebuildStaticGrid() const
{
	if (!m_StaticDirty || m_InPhysics) return;
	m_StaticDirty = false;
	m_StaticGrid.Clear();

	const ObjectData<ObjectType::Static>& Data = m_StaticData;
	for (uint32_t i = 0; i < m_StaticObjectCount; ++i) 
	{
		if (!(Data.Flags[i] & ObjHasRect)) continue;
		const float x0 = Data.XPositions[i] + Data.RectX[i], y0 = Data.YPositions[i] + Data.RectY[i];
		const float ox = x0 + Data.RectW[i], oy = y0 + Data.RectH[i]; // Offsetted position
		const int32_t cx0 = Chunk::Of(x0), cx1 = Chunk::Of(ox), cy0 = Chunk::Of(y0), cy1 = Chunk::Of(oy);
		const ObjectID id = Data.SlotToID[i];

		for (int32_t cy = cy0; cy <= cy1; ++cy)
			for (int32_t cx = cx0; cx <= cx1; ++cx) 
				m_StaticGrid.Insert(cx, cy, id);
	}
}


// ---- Physics ------------------------------------------------------------------------------------------------------

void Engine::RunPhysics(float dt)
{
	m_Contacts.clear();
	ObjectData<ObjectType::Dynamic>& D = m_DynamicData;
	const uint32_t n = m_DynamicObjectCount;
	std::fill(D.Contacts.begin(), D.Contacts.end(), static_cast<uint8_t>(0));
	if (n == 0 || dt <= 0.0f) return;

	m_InPhysics = true;

	float maxSpeed = 0.0f;
	for (uint32_t i = 0; i < n; ++i) maxSpeed = std::max(maxSpeed, std::max(std::abs(D.XVelocities[i]), std::abs(D.YVelocities[i])));
	const int steps = std::clamp(static_cast<int>(std::ceil(maxSpeed * dt / kMaxStep)), 1, kMaxSubsteps);
	const float stepDt = dt / static_cast<float>(steps);

	const Simd::KernelTable& k = Simd::Active();
	for (int s = 0; s < steps; ++s) {
		if (m_Gravity != 0.0f) {
			TimeFunction_RecCond(
				k.applyGravity(D.YVelocities.data(), D.GravityScales.data(), m_Gravity, stepDt, m_TerminalVelocity, n),
				m_FrameDiagnostics.GravityTime, +=
			);
		}

		// Move and resolve one axis at a time: this is what makes walking along a floor made of several blocks
		// smooth, and gives exact "touching floor / wall / ceiling" information.
		TimeFunction_RecCond(
			k.moveAxis(D.XPositions.data(), D.XVelocities.data(), stepDt, n),
			m_FrameDiagnostics.MoveAxisTime, +=
		);
		TimeFunction_RecCond(
			ResolveDynamicVsStatic(true, stepDt), 
			m_FrameDiagnostics.DynamicVsStatic, +=
		);

		TimeFunction_RecCond(
			k.moveAxis(D.YPositions.data(), D.YVelocities.data(), stepDt, n),
			m_FrameDiagnostics.MoveAxisTime, +=
		);
		TimeFunction_RecCond(
			ResolveDynamicVsStatic(false, stepDt),
			m_FrameDiagnostics.DynamicVsStatic, +=
		);
	}

	TimeFunction_RecCond(
		CollectOverlaps(),
		m_FrameDiagnostics.OverlapAndDynamic, +=
	);

	m_InPhysics = false;
}


// Pushes every solid dynamic object out of the solid static objects it overlaps, along one axis.
void Engine::ResolveDynamicVsStatic(bool xAxis, float stepDt)
{
	ObjectData<ObjectType::Dynamic>& D = m_DynamicData;
	const ObjectData<ObjectType::Static>& S = m_StaticData;
	const uint32_t n = m_DynamicObjectCount;

	for (uint32_t i = 0; i < n; ++i) {
		const uint8_t flags = D.Flags[i];
		if (!(flags & ObjHasRect) || (flags & ObjTrigger)) continue;
		const ObjectID id = D.SlotToID[i];
		if (m_DynamicObjectInstances[id] == nullptr) continue;

		const float w = D.RectW[i], h = D.RectH[i];
		const float rx = D.RectX[i], ry = D.RectY[i];
		const float px = D.XPositions[i] + rx, py = D.YPositions[i] + ry;
		const int32_t cx0 = Chunk::Of(px - kEps), cx1 = Chunk::Of(px + w + kEps);
		const int32_t cy0 = Chunk::Of(py - kEps), cy1 = Chunk::Of(py + h + kEps);
		if (cx1 - cx0 > kMaxCellsPerAxis || cy1 - cy0 > kMaxCellsPerAxis) continue;

		const uint32_t stamp = NextStamp(); // Each static object is tested at most once per axis, not once per neighbor
		for (int32_t cy = cy0; cy <= cy1; ++cy) {
			for (int32_t cx = cx0; cx <= cx1; ++cx) 
			{
				const std::vector<ObjectID>* cell = m_StaticGrid.Find(cx, cy);
				if (!cell) continue;
				for (const ObjectID sid : *cell) {
					if (m_StaticStamp[sid] == stamp) continue;
					m_StaticStamp[sid] = stamp;
					if (m_StaticObjectInstances[sid] == nullptr) continue;

					const uint32_t si = m_StaticObjectLocations[sid].idx;
					const uint8_t sf = S.Flags[si];
					if (!(sf & ObjHasRect) || (sf & ObjTrigger)) continue;
					if (!LayerAllowed(D.Masks[i], S.Layers[si])) continue;
					if (xAxis && (sf & ObjOneWay)) continue;

					const float ox = D.XPositions[i] + rx, oy = D.YPositions[i] + ry; // re-read: an earlier push may have moved it
					const float sx = S.XPositions[si] + S.RectX[si], sy = S.YPositions[si] + S.RectY[si];
					const float sw = S.RectW[si], sh = S.RectH[si];

					bool hit;
					if (xAxis) hit = ox + w > sx && ox < sx + sw && oy + h > sy + kEps && oy < sy + sh - kEps;
					else       hit = ox + w > sx + kEps && ox < sx + sw - kEps && oy + h > sy && oy < sy + sh;
					if (!hit) continue;

					float nx = 0.0f, ny = 0.0f;
					if (xAxis) {
						const float overlap = std::min(ox + w, sx + sw) - std::max(ox, sx);
						const bool fromLeft = (ox + w * 0.5f) < (sx + sw * 0.5f);
						D.XPositions[i] += fromLeft ? -overlap : overlap;
						float& vx = D.XVelocities[i]; // G5 fix: the object's own velocity index, not the loop counter
						if (fromLeft) { if (vx > 0.0f) vx = 0.0f; D.Contacts[i] |= ContactRight; nx = -1.0f; }
						else          { if (vx < 0.0f) vx = 0.0f; D.Contacts[i] |= ContactLeft;  nx = 1.0f; }
					}
					else {
						const bool fromAbove = (oy + h * 0.5f) < (sy + sh * 0.5f);
						if (sf & ObjOneWay) {
							const float vy = D.YVelocities[i];
							const float previousBottom = oy + h - vy * stepDt;
							if ((flags & ObjDropThrough) || vy < 0.0f || previousBottom > sy + 1.0f) continue;
						}
						const float overlap = std::min(oy + h, sy + sh) - std::max(oy, sy);
						D.YPositions[i] += fromAbove ? -overlap : overlap;
						float& vy = D.YVelocities[i];
						if (fromAbove) { if (vy > 0.0f) vy = 0.0f; D.Contacts[i] |= ContactDown; ny = -1.0f; }
						else           { if (vy < 0.0f) vy = 0.0f; D.Contacts[i] |= ContactUp;   ny = 1.0f; }
					}

					m_Contacts.push_back(ContactEvent{ id, ObjectType::Static, sid, true, nx, ny });
					GameObject<ObjectType::Dynamic>* dyn = m_DynamicObjectInstances[id];
					GameObject<ObjectType::Static>* stat = m_StaticObjectInstances[sid];
					if (dyn && stat) { dyn->RunStaticCollisionFunction(stat); stat->RunDynamicCollisionFunction(dyn); }
				}
			}
		}
	}
}


// Overlap events for triggers, and dynamic-vs-dynamic collisions.
void Engine::CollectOverlaps()
{
	ObjectData<ObjectType::Dynamic>& D = m_DynamicData;
	const ObjectData<ObjectType::Static>& S = m_StaticData;
	const uint32_t n = m_DynamicObjectCount;
	const Simd::KernelTable& k = Simd::Active();

	m_ScratchMinX.resize(n); m_ScratchMinY.resize(n); m_ScratchMaxX.resize(n); m_ScratchMaxY.resize(n);
	m_DynCellX0.resize(n); m_DynCellY0.resize(n); m_DynCellX1.resize(n); m_DynCellY1.resize(n);
	k.add(D.XPositions.data(), D.RectX.data(), m_ScratchMinX.data(), n);
	k.add(D.YPositions.data(), D.RectY.data(), m_ScratchMinY.data(), n);
	k.add(m_ScratchMinX.data(), D.RectW.data(), m_ScratchMaxX.data(), n);
	k.add(m_ScratchMinY.data(), D.RectH.data(), m_ScratchMaxY.data(), n);
	k.chunkCoords(m_ScratchMinX.data(), m_DynCellX0.data(), n);
	k.chunkCoords(m_ScratchMinY.data(), m_DynCellY0.data(), n);
	k.chunkCoords(m_ScratchMaxX.data(), m_DynCellX1.data(), n);
	k.chunkCoords(m_ScratchMaxY.data(), m_DynCellY1.data(), n);

	auto boxOf = [&](uint32_t i) { return Box{ m_ScratchMinX[i], m_ScratchMinY[i], m_ScratchMaxX[i], m_ScratchMaxY[i] }; };

	// -- dynamic vs static triggers
	for (uint32_t i = 0; i < n; ++i) {
		if (!(D.Flags[i] & ObjHasRect)) continue;
		const ObjectID id = D.SlotToID[i];
		if (m_DynamicObjectInstances[id] == nullptr) continue;
		if (m_DynCellX1[i] - m_DynCellX0[i] > kMaxCellsPerAxis || m_DynCellY1[i] - m_DynCellY0[i] > kMaxCellsPerAxis) continue;
		const Box a = boxOf(i);
		const bool aTrigger = (D.Flags[i] & ObjTrigger) != 0;

		const uint32_t stamp = NextStamp();
		for (int32_t cy = m_DynCellY0[i]; cy <= m_DynCellY1[i]; ++cy) {
			for (int32_t cx = m_DynCellX0[i]; cx <= m_DynCellX1[i]; ++cx) {
				const std::vector<uint32_t>* cell = m_StaticGrid.Find(cx, cy);
				if (!cell) continue;
				for (const ObjectID sid : *cell) {
					if (m_StaticStamp[sid] == stamp) continue;
					m_StaticStamp[sid] = stamp;
					if (m_StaticObjectInstances[sid] == nullptr) continue;
					const uint32_t si = m_StaticObjectLocations[sid].idx;
					const uint8_t sf = S.Flags[si];
					if (!(sf & ObjHasRect) || !((sf & ObjTrigger) || aTrigger)) continue; // solid pairs handled while moving
					if (sf & ObjOneWay) continue;
					if (!LayerAllowed(D.Masks[i], S.Layers[si])) continue;
					const float sx = S.XPositions[si] + S.RectX[si], sy = S.YPositions[si] + S.RectY[si];
					if (!Overlaps(a, Box{ sx, sy, sx + S.RectW[si], sy + S.RectH[si] })) continue;

					m_Contacts.push_back(ContactEvent{ id, ObjectType::Static, sid, false, 0.0f, 0.0f });
					GameObject<ObjectType::Dynamic>* dyn = m_DynamicObjectInstances[id];
					GameObject<ObjectType::Static>* stat = m_StaticObjectInstances[sid];
					if (dyn && stat) { dyn->RunStaticCollisionFunction(stat); stat->RunDynamicCollisionFunction(dyn); }
				}
			}
		}
	}

	// -- dynamic vs dynamic. Every object is put in each chunk it touches. A pair that shares several chunks is only
	// tested in one of them (the chunk at the larger of the two minimum corners), so nothing is handled twice.
	m_DynamicGrid.Clear();
	for (uint32_t i = 0; i < n; ++i) {
		if (!(D.Flags[i] & ObjHasRect) || D.Masks[i] == 0) continue;
		if (m_DynCellX1[i] - m_DynCellX0[i] > kMaxCellsPerAxis || m_DynCellY1[i] - m_DynCellY0[i] > kMaxCellsPerAxis) continue;
		for (int32_t cy = m_DynCellY0[i]; cy <= m_DynCellY1[i]; ++cy)
			for (int32_t cx = m_DynCellX0[i]; cx <= m_DynCellX1[i]; ++cx) m_DynamicGrid.Insert(cx, cy, D.SlotToID[i]);
	}

	m_DynamicGrid.ForEachCell([&](int32_t cx, int32_t cy, const std::vector<uint32_t>& ids) {
		for (size_t ai = 0; ai + 1 < ids.size(); ++ai) {
			for (size_t bi = ai + 1; bi < ids.size(); ++bi) {
				const ObjectID ida = ids[ai], idb = ids[bi];
				const uint32_t a = m_DynamicObjectLocations[ida].idx, b = m_DynamicObjectLocations[idb].idx;
				if (cx != std::max(m_DynCellX0[a], m_DynCellX0[b]) || cy != std::max(m_DynCellY0[a], m_DynCellY0[b])) continue;
				if (m_DynamicObjectInstances[ida] == nullptr || m_DynamicObjectInstances[idb] == nullptr) continue;
				if (!LayerAllowed(D.Masks[a], D.Layers[b]) || !LayerAllowed(D.Masks[b], D.Layers[a])) continue;

				Box ba = boxOf(a), bb = boxOf(b);
				if (!Overlaps(ba, bb)) continue;

				const bool trigger = ((D.Flags[a] | D.Flags[b]) & ObjTrigger) != 0;
				const bool push = !trigger && (D.Flags[a] & ObjPushable) && (D.Flags[b] & ObjPushable);
				float nx = 0.0f, ny = 0.0f;
				if (push) {
					const float overlapX = std::min(ba.x1, bb.x1) - std::max(ba.x0, bb.x0);
					const float overlapY = std::min(ba.y1, bb.y1) - std::max(ba.y0, bb.y0);
					if (overlapX < overlapY) {
						const float dir = (ba.x0 + ba.x1) < (bb.x0 + bb.x1) ? -1.0f : 1.0f;
						D.XPositions[a] += dir * overlapX * 0.5f;
						D.XPositions[b] -= dir * overlapX * 0.5f;
						nx = dir;
					}
					else {
						const float dir = (ba.y0 + ba.y1) < (bb.y0 + bb.y1) ? -1.0f : 1.0f;
						D.YPositions[a] += dir * overlapY * 0.5f;
						D.YPositions[b] -= dir * overlapY * 0.5f;
						ny = dir;
					}
				}

				m_Contacts.push_back(ContactEvent{ ida, ObjectType::Dynamic, idb, push, nx, ny });
				m_Contacts.push_back(ContactEvent{ idb, ObjectType::Dynamic, ida, push, -nx, -ny });
				GameObject<ObjectType::Dynamic>* oa = m_DynamicObjectInstances[ida];
				GameObject<ObjectType::Dynamic>* ob = m_DynamicObjectInstances[idb];
				if (oa && ob) { oa->RunDynamicCollisionFunction(ob); if (m_DynamicObjectInstances[ida] && m_DynamicObjectInstances[idb]) ob->RunDynamicCollisionFunction(oa); }
			}
		}
	});
}


// ---- Queries ------------------------------------------------------------------------------------------------------

bool Engine::OverlapsSolid(const Rect& r, uint32_t layerMask) const
{
	const ObjectData<ObjectType::Static>& S = m_StaticData;
	const Box a{ r.x, r.y, r.x + r.w, r.y + r.h };
	const uint32_t stamp = NextStamp();
	for (int32_t cy = Chunk::Of(a.y0); cy <= Chunk::Of(a.y1); ++cy) {
		for (int32_t cx = Chunk::Of(a.x0); cx <= Chunk::Of(a.x1); ++cx) {
			const std::vector<uint32_t>* cell = m_StaticGrid.Find(cx, cy);
			if (!cell) continue;
			for (const ObjectID sid : *cell) {
				if (m_StaticStamp[sid] == stamp) continue;
				m_StaticStamp[sid] = stamp;
				if (m_StaticObjectInstances[sid] == nullptr) continue;
				const uint32_t si = m_StaticObjectLocations[sid].idx;
				const uint8_t sf = S.Flags[si];
				if (!(sf & ObjHasRect) || (sf & (ObjTrigger | ObjOneWay))) continue;
				if (!LayerAllowed(layerMask, S.Layers[si])) continue;
				const float sx = S.XPositions[si] + S.RectX[si], sy = S.YPositions[si] + S.RectY[si];
				if (Overlaps(a, Box{ sx, sy, sx + S.RectW[si], sy + S.RectH[si] })) return true;
			}
		}
	}
	return false;
}

void Engine::QueryStatic(const Rect& r, uint32_t layerMask, std::vector<GameObject<ObjectType::Static>*>& out) const
{
	const ObjectData<ObjectType::Static>& S = m_StaticData;
	const Box a{ r.x, r.y, r.x + r.w, r.y + r.h };
	const uint32_t stamp = NextStamp();
	for (int32_t cy = Chunk::Of(a.y0); cy <= Chunk::Of(a.y1); ++cy) {
		for (int32_t cx = Chunk::Of(a.x0); cx <= Chunk::Of(a.x1); ++cx) {
			const std::vector<uint32_t>* cell = m_StaticGrid.Find(cx, cy);
			if (!cell) continue;
			for (const ObjectID sid : *cell) {
				if (m_StaticStamp[sid] == stamp) continue;
				m_StaticStamp[sid] = stamp;
				if (m_StaticObjectInstances[sid] == nullptr) continue;
				const uint32_t si = m_StaticObjectLocations[sid].idx;
				if (!(S.Flags[si] & ObjHasRect) || !LayerAllowed(layerMask, S.Layers[si])) continue;
				const float sx = S.XPositions[si] + S.RectX[si], sy = S.YPositions[si] + S.RectY[si];
				if (Overlaps(a, Box{ sx, sy, sx + S.RectW[si], sy + S.RectH[si] })) out.push_back(m_StaticObjectInstances[sid]);
			}
		}
	}
}

void Engine::QueryDynamic(const Rect& r, uint32_t layerMask, std::vector<GameObject<ObjectType::Dynamic>*>& out)
{
	const ObjectData<ObjectType::Dynamic>& D = m_DynamicData;
	const Box a{ r.x, r.y, r.x + r.w, r.y + r.h };
	for (uint32_t i = 0; i < m_DynamicObjectCount; ++i) {
		if (!(D.Flags[i] & ObjHasRect) || !LayerAllowed(layerMask, D.Layers[i])) continue;
		GameObject<ObjectType::Dynamic>* obj = m_DynamicObjectInstances[D.SlotToID[i]];
		if (!obj) continue;
		const float x = D.XPositions[i] + D.RectX[i], y = D.YPositions[i] + D.RectY[i];
		if (Overlaps(a, Box{ x, y, x + D.RectW[i], y + D.RectH[i] })) out.push_back(obj);
	}
}


// ---- Rendering of objects -----------------------------------------------------------------------------------------

// Draws every visible object that has an animation frame, plus tile layers, ordered by draw layer.
void Engine::RenderFrame()
{
	if (m_Renderer == nullptr) return;
	for (auto& bucket : m_DrawBuckets) bucket.clear();

	auto collect = [&](const ObjectDataCommon& d, uint32_t count, uint32_t typeBit) {
		for (uint32_t i = 0; i < count; ++i) {
			if (!(d.Flags[i] & ObjVisible)) continue;
			const uint32_t anim = d.AnimationNumbers[i];
			if (anim >= m_AnimationCount || d.FrameNumbers[i] >= m_AnimationSizes[anim]) continue;
			m_DrawBuckets[std::min<uint32_t>(d.DrawLayers[i], kDrawLayers - 1)].push_back(i | typeBit);
		}
	};
	collect(m_StaticData, m_StaticObjectCount, 0);
	collect(m_DynamicData, m_DynamicObjectCount, 0x80000000u);

	for (int layer = 0; layer < kDrawLayers; ++layer) {
		RenderTileLayers(layer);
		for (const uint32_t item : m_DrawBuckets[layer]) {
			const uint32_t i = item & 0x7FFFFFFFu;
			const ObjectDataCommon& d = (item & 0x80000000u) ? static_cast<const ObjectDataCommon&>(m_DynamicData)
			                                                  : static_cast<const ObjectDataCommon&>(m_StaticData);
			const Texture& tex = m_Animations[d.AnimationNumbers[i]][d.FrameNumbers[i]];
			DrawSprite(tex, d.XPositions[i], d.YPositions[i], (d.Flags[i] & ObjFlipX) != 0);
		}
	}
}

// Diagnostics --------------------------------------------------------------------------------------

#ifdef BLOKK_DIAGNOSTICS
void Engine::PrintDiagnostics() {
	if (m_FramesToRecordDiagnostics > 1) {
		CalculateDiagnosticsAverage();
	}
	const Diagnostics& d = m_FrameDiagnostics;
	
	spdlog::info(
		"\n\nDIAGNOSTICS ============================\n"
		"Diagnostics average over {} frames\n\n"

		"Object counts\n"
		"    Total: {}\n"
		"    Static: {}\n"
		"    Dynamic: {}\n\n"

		"Timings\n"
		"    Rendering: {:.3f} ms\n"
		"    Render present: {:.3f} ms\n"
		"    HUD Drawing: {:.3f} ms\n"
		"    Animation Updating: {:.3f} ms\n\n"

		"    Object update functions: {:.3f} ms\n"
		"    Object Removal Time: {:.3f} ms\n\n"

		"    Delta: {:.4f} secs\n"
		"    Gravity: {:.3f} ms\n"
		"    Move axis: {:.3f} ms\n"
		"    Overlaps and Dynamic v. Dynamic collisions: {:.3f} ms\n"
		"    Dynamic v. Static collisions: {:.3f} ms\n\n"

		"Total Time for all processes: {:.4f}\n"
		"Total Time for all processes excluding render present: {:.4f}\n",

		m_FramesToRecordDiagnostics,

		m_DynamicObjectCount + m_StaticObjectCount,
		m_StaticObjectCount, m_DynamicObjectCount,

		d.RenderTime, d.RenderPresent, d.HUDDrawTime, d.AnimationUpdateTime,
		d.ObjectUpdateFunctionTime, d.RemovalTime, d.DeltaTime,
		d.GravityTime, d.MoveAxisTime, d.OverlapAndDynamic, d.DynamicVsStatic,
		d.Total, d.Total - d.RenderPresent
	);
}

void Engine::RecordAndPrintDiagnostics(uint32_t numOfFrames) {
	if (numOfFrames == 0) return;
	RecordDiagnostics(numOfFrames);
	m_PrintDiagnostics = true;
}
void Engine::RecordDiagnostics(uint32_t numOfFrames) {
	if (numOfFrames == 0) return;
	m_RecordDiagnostics = true;

	// Reset all fields
	m_FrameDiagnostics = Diagnostics{};

	// Set tracking vars
	m_FramesLeftToRecordDiagnostics = numOfFrames;
	m_FramesToRecordDiagnostics = numOfFrames;
}
void Engine::CalculateDiagnosticsAverage() {
	Diagnostics& d = m_FrameDiagnostics;
	uint32_t f = m_FramesToRecordDiagnostics;
	d.AnimationUpdateTime /= f; d.MoveAxisTime /= f;
	d.DeltaTime /= f; d.ObjectUpdateFunctionTime /= f;
	d.DynamicVsStatic /= f; d.OverlapAndDynamic /= f;
	d.GravityTime /= f; d.RemovalTime /= f;
	d.HUDDrawTime /= f; d.RenderPresent /= f;
	d.RenderTime /= f; d.Total /= f;
}
#else 
void Engine::PrintDiagnostics() {
	spdlog::error("Diagnostics attempted to be printed but diagnostics isn't enabled!");
}
void Engine::RecordAndPrintDiagnostics(uint32_t) {
	spdlog::error("Diagnostics attempted to be recorded and printed but diagnostics isn't enabled!");
}
void Engine::RecordDiagnostics(uint32_t) {
	spdlog::error("Diagnostics attempted to be recorded but diagnostics isn't enabled!");
}
void Engine::CalculateDiagnosticsAverage() {}
#endif // BLOKK_DIAGNOSTICS
