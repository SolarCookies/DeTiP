#pragma once

// light, native (stage 2): the structures of the light system (stage 1 game/light/light_types.h and the layouts the
// shadow buffer files name) on host data: the light workspace and its point lights, the global light source override,
// and the shadow buffers (the flat ones, the dual one and the cube ones of the point lights).
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h),
// so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The shadow buffer structures have no
// beta names; theirs are proposed, from the offsets the decompiled code reads.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::model {

struct modelInst_s;  // a drawn model (game/gl, stage 1's glModel_s)

}  // namespace detip::native::model

namespace detip::native::db {

struct dbTexture_s;  // a texture asset (stage 1 game/db)

}  // namespace detip::native::db

namespace detip::native::gpu {

struct D3DResource;  // a Direct3D resource of the GPU layer

}  // namespace detip::native::gpu

namespace detip::native::light {

// The type of a light that makes a pool in the night (the cursor's), drawn from its radius alone.
inline constexpr int32_t kLightTypePool = 3;

// Native only: the lights the mods' avatars carry (game/modding/avatars/light_component.cpp), without a pool and with one.
// They light the scene in the colour they're given, and their colour's w, which nothing of the game's reads, is their cone
// (render/deferred/light_cone.h). To the rest of the game they're of a type it does nothing for.
inline constexpr int32_t kLightTypeOfMod = 16;
inline constexpr int32_t kLightTypeOfModWithPool = 17;

inline bool IsLightOfMod(int32_t type) {
  return type == kLightTypeOfMod || type == kLightTypeOfModWithPool;
}

// lightMainPointLight_s: a point, spot or projector light. The retail build adds a word at the end.
struct lightMainPointLight_s {
  uint32_t enabled;
  int32_t type;                     // 1 a perspective spot, 2 an orthographic projector
  int32_t ref;                      // the light's id
  ml::mlVec pos;                    // in the model's joint space when it has one
  ml::mlVec4 col;
  float radius;
  int32_t jointIndex;               // below 0: not attached
  Ptr<model::modelInst_s> drawModel;
  ml::mlMtx44 basisMtx;             // placed on the joint (rows: x axis, y axis, z axis, translation)
  ml::mlVec dir;
  ml::mlVec up;
  float fov;
  Ptr<db::dbTexture_s> colourTexture;
  Ptr<db::dbTexture_s> noiseTexture;
  Ptr<float> keyframedIntensity;    // one intensity per time step
  float animationDurationSecs;
  float animationTimestepSecs;
  float attenuationDistance;
  uint32_t isMain;                  // one of the main lights (name proposed)
};

// The light types that draw a light shaft.
inline constexpr int32_t kLightTypeSpot = 1;
inline constexpr int32_t kLightTypeProjector = 2;

// lightMainWorkspace_s: the scene's lights (the guest's at 0x82C3C010), the beta PDB's fields in its order.
struct lightMainWorkspace_s {
  ml::mlVec4 ambientCol;
  ml::mlVec4 modelAmbientCol;
  ml::mlVec dirLightDir;            // lightMainDirectionalLight_s.dir
  ml::mlVec4 dirLightCol;           // lightMainDirectionalLight_s.col (stage 1's unknown_2C, read by lightParticleColour)
  Ptr<ds::dsList_s> pointLightList;  // of lightMainPointLight_s
  int32_t mainPointLightRef;
  ml::mlVec4 fogCol;                // +0x44: the scene scripts' Set_Fog_Parameters writes it (its w 0) and the opacity
  float fogOpacity;                 // +0x54
  float fogNearDist;                // +0x58: Set_FogNearFar_Parameters writes both distances
  float fogFarDist;                 // +0x5C
  float blueShiftScalar;
  int32_t cubeFogEnabled;
};

// The global light source the shadows are cast from (the guest's at 0x82C3BF94): set by a script override, and by the
// cube shadow buffers each time they are built; else made from the main directional light.
struct lightShadowGlobalLightSourceOverride_s {
  uint32_t active;
  ml::mlVec source;
};

// lightShadowData_s (beta PDB): one shadow caster of a frame's shadow buffer.
struct lightShadowData_s {
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<void> threadState;           // the avatar's thread state (avatarThreadState_s)
  Ptr<model::modelInst_s> shadowModel;
  ml::mlVec position;
  float radius;
  ml::mlMtx44 basis;
  uint32_t flags;                   // kShadowFlag bits
  float distSqrFromCam;
  float distSqrFromLight;
};

// lightShadowData_s flags, from the top bit down.
inline constexpr uint32_t kShadowFlagValid = 0x80000000u;
inline constexpr uint32_t kShadowFlagSweptVisibilityTest = 0x40000000u;
inline constexpr uint32_t kShadowFlagHighPriority = 0x20000000u;
inline constexpr uint32_t kShadowFlagAlwaysRenderFirst = 0x10000000u;
inline constexpr uint32_t kShadowFlagParentModelVisible = 0x08000000u;
inline constexpr uint32_t kShadowFlagAvatarDrawFunc = 0x04000000u;

// lightShadowShadowBuffer_s (name proposed): one frame's shadow buffer: its casters and its two matrices.
struct lightShadowShadowBuffer_s {
  lightShadowData_s shadows[256];
  uint8_t unknown_6800[256];
  int32_t shadowCount;
  int32_t lowPriorityShadowCount;  // at most 86
  ml::mlMtx44 view;
  ml::mlMtx44 projection;
};

inline constexpr uint32_t kShadowBufferCount = 2;

// lightShadowShadowBuffers_s (name proposed): the frames' shadow buffers and their physical block (the guest's
// g_shadowCasterLists at 0x82C3C2A0).
struct lightShadowShadowBuffers_s {
  lightShadowShadowBuffer_s buffers[kShadowBufferCount];
  uint8_t unknown_D310[8];
  Ptr<gpu::D3DResource> blockResourceA;  // g_sunShadowTex, the sun's shadow texture
  Ptr<gpu::D3DResource> blockResourceB;
  uint8_t unknown_D320[4];
  Ptr<void> blockAddress;
  uint32_t blockSize;
  uint32_t blockLocked;
};

// lightShadowShadowBufferDualSlot_s (name proposed): one slot's four matrices.
struct lightShadowShadowBufferDualSlot_s {
  ml::mlMtx44 innerView;
  ml::mlMtx44 outerView;
  ml::mlMtx44 innerProjection;
  ml::mlMtx44 outerProjection;
};

inline constexpr uint32_t kShadowBufferDualSlots = 2;

// lightShadowShadowBufferDual_s (name proposed): the dual shadow buffer (the guest's at 0x82C3C078).
struct lightShadowShadowBufferDual_s {
  float innerRadius;
  float outerRadius;
  uint8_t unknown_08[12];
  ml::mlVec focusPoint;
  lightShadowShadowBufferDualSlot_s slots[kShadowBufferDualSlots];
  uint32_t ignoreCamera;           // the inner buffer stays on the focus point
  uint32_t outerAheadOfCamera;     // the outer buffer is centred ahead of the camera once
};

// lightShadowCubeShadowModel_s (name proposed): one model a cube shadow buffer casts the shadow of.
struct lightShadowCubeShadowModel_s {
  uint32_t inUse;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<model::modelInst_s> model;
  ml::mlMtx44 matrix;
  float distance;
  ml::mlVec position;
  uint32_t flag;
};

// lightShadowCubeShadowBuffer_s (name proposed): a point light's cube shadow buffer (the guest's g_pointShadowCasterLists
// at 0x83D30268, two of them).
inline constexpr uint32_t kCubeShadowCasters = 256;
inline constexpr uint32_t kCubeShadowFaces = 6;

struct lightShadowCubeShadowBuffer_s {
  lightShadowCubeShadowModel_s models[kCubeShadowCasters];
  int32_t modelCount;
  ml::mlMtx44 view[kCubeShadowFaces];        // +, - X, Y and Z in turn
  ml::mlMtx44 projection[kCubeShadowFaces];
  ml::mlVec position;              // the light's
};

inline constexpr uint32_t kCubeShadowBufferCount = 2;

static_assert(sizeof(lightShadowGlobalLightSourceOverride_s) == 16 && sizeof(lightShadowShadowBufferDualSlot_s) == 256 && sizeof(lightShadowShadowBufferDual_s) == 552);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and the offsets the decompiled code reads.
static_assert(sizeof(lightMainPointLight_s) == 172 && offsetof(lightMainWorkspace_s, pointLightList) == 60);
static_assert(sizeof(lightShadowData_s) == 104 && sizeof(lightShadowShadowBuffer_s) == 27016 && offsetof(lightShadowShadowBuffer_s, shadowCount) == 26880);
static_assert(offsetof(lightShadowShadowBuffers_s, blockResourceA) == 0xD318 && offsetof(lightShadowShadowBuffers_s, blockAddress) == 0xD324 && offsetof(lightShadowShadowBuffers_s, blockLocked) == 0xD32C);
static_assert(sizeof(lightShadowCubeShadowModel_s) == 96 && sizeof(lightShadowCubeShadowBuffer_s) == 25360 && offsetof(lightShadowCubeShadowBuffer_s, modelCount) == 24576);
#endif

}  // namespace detip::native::light
