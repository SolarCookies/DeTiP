#pragma once

// diggablesurface, native: what the diggable surface's files share beyond its types: the grid's indexing, the float
// patterns every function repeats (the fsel clamps, the int conversions, a vertex's world coordinate, a field value as
// a vertex byte), the surface type of a vertex, and the few inlined helpers of other modules the brushes repeat.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/diggablesurface/diggablesurface_pending.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::diggablesurface {

namespace constant {

inline constexpr float kPerVertex = 0.0078125f;                              // 0x82161130, 1 / 128
inline constexpr float kVerticesAcross = 128.0f;                             // 0x82161134
inline constexpr float kVerticesPerSide = 129.0f;                            // 0x82161A74
inline constexpr float kOneOverGridVertices = std::bit_cast<float>(0x3BFE03F8u);  // 0x821611F8, 1 / 129
inline constexpr float kLowestHeight = -31.0f;                               // 0x82161740
inline constexpr float kHighestHeight = 41.0f;                               // 0x8216173C
inline constexpr float kByte = 255.0f;                                       // 0x82161110
inline constexpr float kBoxBottom = -20.0f;                                  // 0x82161780: the A* boxes' height range
inline constexpr float kBoxTop = 20.0f;                                      // 0x8215C718
inline constexpr float kWaterHeight = std::bit_cast<float>(0xC03CCCCDu);     // -2.95, 0x821611F0: water at or below
inline constexpr float kDeepWaterHeight = std::bit_cast<float>(0xC0FE6666u); // -7.95, 0x821611EC: deep at or below
inline constexpr float kMudThreshold = std::bit_cast<float>(0x3ECCCCCDu);    // 0.4, 0x820C9F6C: mud above

}  // namespace constant

namespace fpu = ml::fpu;

// A vertex's index in the fields: x * 129 + z, by 32 bit arithmetic as the original.
inline uint32_t Vertex(int32_t x, int32_t z) {
  return static_cast<uint32_t>(x) * static_cast<uint32_t>(kVertices) + static_cast<uint32_t>(z);
}

// A vertex's index in the hit vertices and the fin vertices: z * 129 + x.
inline uint32_t CrossVertex(int32_t x, int32_t z) {
  return static_cast<uint32_t>(z) * static_cast<uint32_t>(kVertices) + static_cast<uint32_t>(x);
}

// An int as a float the way the original converts it: through a double (extsw, fcfid, frsp).
inline float IntToFloat(int32_t value) {
  return static_cast<float>(value);
}

// An unsigned int as a float: clrldi, fcfid, frsp.
inline float UnsignedToFloat(uint32_t value) {
  return static_cast<float>(value);
}

// fctiwz of a float.
inline int32_t Int(float value) {
  return fpu::ConvertToInt32TowardZero(static_cast<double>(value));
}

// A height clamped to [-31, 41] by two selects (a NaN becomes -31), as the hit vertices, the fin vertices and the A*
// boxes keep it.
inline float ClampHeight(float height) {
  return std::min(std::max(constant::kLowestHeight, height), constant::kHighestHeight);
}

// A field value as a vertex byte: clamped to 0..1 by two selects (a NaN gives 0), times 255, the low byte of fctidz.
inline uint8_t FieldByte(float value) {
  const float clamped = std::min(std::max(0.0f, value), 1.0f);
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(clamped * constant::kByte));
}

// A vertex coordinate kept within 0 and 128 the way the original does it, through a float and two selects.
inline int32_t ClampVertex(int32_t value) {
  return Int(std::min(std::max(0.0f, static_cast<float>(value)), constant::kVerticesAcross));
}

// The world coordinate of a vertex coordinate: coordinate / 128 * width less half the width.
inline float VertexToWorld(int32_t coordinate, float width, float halfWidth) {
  return static_cast<float>(coordinate) * constant::kPerVertex * width - halfWidth;
}

// The scene a surface belongs to: its garden's.
inline app::appScene_s* SceneOf(const diggablesurfaceInst_s* surface) {
  return garden::gardenMainGetScene(surface->garden);
}

// The fin vertex (x, z) of locked fin data, null when the data is: the original then writes from guest address 0 on (a
// retail quirk when the buffer was locked already), which native code leaves out.
inline diggablesurfaceFinVertex_s* FinVertex(diggablesurfaceFinVertex_s* data, int32_t x, int32_t z) {
  return data != nullptr ? data + CrossVertex(x, z) : nullptr;
}

// The surface type of a vertex from its fields, in this order: water by height, then plants, long grass, snow, sand,
// grass on ground that is not dried, hard soil (dried ground), mud, soil. diggablesurfaceInstGetSurfaceTypeAtVertex is
// this; the radius query inlines it.
inline uint32_t SurfaceTypeAtVertex(const diggablesurfaceInst_s* surface, uint32_t vertex) {
  const diggableSurfaceField_s& field = surface->field;
  const float height = field.heightField[vertex];
  if (!(height > constant::kWaterHeight)) {
    return height > constant::kDeepWaterHeight ? kSurfaceShallowWater : kSurfaceDeepWater;
  }
  if (field.plantField[vertex] != 0) {
    return kSurfacePlants;
  }
  if (field.longGrassLengthField[vertex] > 0.0f) {
    return kSurfaceLongGrass;
  }
  if (field.snowField[vertex] > 0.0f) {
    return kSurfaceSnow;
  }
  if (field.sandField[vertex] > 0.0f) {
    return kSurfaceSand;
  }
  if (field.grassLengthField[vertex] > 0.0f && field.driedGroundField[vertex] == 0.0f) {
    return kSurfaceGrass;
  }
  if (field.driedGroundField[vertex] > 0.0f) {
    return kSurfaceHardSoil;
  }
  return field.mudField[vertex] > constant::kMudThreshold ? kSurfaceMud : kSurfaceSoil;
}

// liveSessionInstIsHosting, inlined: no session, a session not started, or this box hosts it.
inline bool IsHostingOrAlone(const live::liveSessionInst_s* session) {
  return session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0;
}

// The scene's frames this tick: its time scale times the frame's seconds, times 60; 0 while its time stands still (a
// NaN pause steps).
inline float SceneFramesThisTick(app::appScene_s* scene) {
  constexpr float kFramesPerSecond = 60.0f;  // 0x821611C0
  const scene::sceneTime_s* time = app::appSceneGetTime(scene);
  float seconds = 0.0f;
  if (!(scene::sceneTimeGetPause(time) > 0.0f)) {
    seconds = scene::sceneTimeGetScale(time) * app::appGetDeltaTick();
  }
  return seconds * kFramesPerSecond;
}

}  // namespace detip::native::diggablesurface
