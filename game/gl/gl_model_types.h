#pragma once

// gl model, native: the structures of stage 1 game/gl/gl_model.cpp, gl_model/gl_model_blendshape.cpp and
// gl_model/gl_model_texoverride.cpp on host data: a drawable model instance (glModel_s, named model::modelInst_s as its
// callers name it), a texture override, the point lights of a model unit and the model workspace.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;  // a model pose: a header and a matrix per joint (game/anim/anim_types.h)

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbModel_s;    // a model asset (game/db/db_types.h)
struct dbTexture_s;  // a texture asset
struct dbLightVolume_s;   // a model's light (its unit 17's records)
struct dbLightVolumes_s;  // a model's unit 17

}  // namespace detip::native::db

namespace detip::native::ds {

struct dsList_s;

}  // namespace detip::native::ds

namespace detip::native::gpu {

struct D3DDevice;  // the device a thread's model draws go to

}  // namespace detip::native::gpu

namespace detip::native::model {

// glModel_s::<unnamed_tag>: one buffer of a model's double buffered pose.
struct glModelPose_s {
  Ptr<anim::animPose_s> standard;  // the pose animation writes
  Ptr<anim::animPose_s> override;  // used instead when set
};

// The scene point light references a model keeps (glModel_s +0x104, volumeLightList).
inline constexpr uint32_t kModelLightRefCount = 8;

// The switch state bytes of one camera.
inline constexpr uint32_t kModelSwitchBytes = 16;

// glModel_s: a drawable instance of a model (0x2E0 bytes on the guest, the beta's 0x350 laid out differently).
struct modelInst_s {
  uint8_t modelAid[8];                         // +0x000 assetId_s
  Ptr<db::dbModel_s> model;                    // +0x008
  Ptr<db::dbModel_s> modelExtras;              // +0x00C the model's extras unit (asset type 69), or null
  glModelPose_s pose[2];                       // +0x010 double buffered by the active scene's poseIndex
  int32_t volume[40];                          // +0x020 the masks, all -1 on a new model
  int32_t solidColourEnabled;                  // +0x0C0
  uint32_t solidColour;                        // +0x0C4 RGBA, red in the high byte, alpha in the low
  uint8_t unknown_C8[4];                       // +0x0C8
  Ptr<void> lightObj;                          // +0x0CC dbLight_s
  int32_t disableJointWeighting;               // +0x0D0
  uint8_t switchStateArray[1][kModelSwitchBytes];  // +0x0D4 two bits per switch, per camera
  uint8_t switchHitsStateArray[kModelSwitchBytes];  // +0x0E4
  ml::mlQuat textureBlend;                     // +0x0F4 mlV4
  int32_t volumeLightList[kModelLightRefCount];  // +0x104 the scene reference of each point light inserted
  int32_t volumeLightListSize;                 // +0x124
  int32_t mtxBufferOverride;                   // +0x128 set once the point lights are in the scene
  int32_t noMtxBuffer;                         // +0x12C the pose has no matrix buffer
  uint32_t visQuery;                           // +0x130 the renderer's occlusion query, 0xFFFFFFFF once released
  int32_t visQueryIsVisible;                   // +0x134
  int32_t visQueryTimer;                       // +0x138
  int32_t visQueryNumConsecutiveTestSuccesses;  // +0x13C
  int32_t useOpaqueDithering;                  // +0x140
  scenegraph::scenegraphInst_s sgInst;         // +0x144
  int32_t isPoseDirty;                         // +0x2DC
};

// The released visQuery.
inline constexpr uint32_t kVisQueryReleased = 0xFFFFFFFFu;

}  // namespace detip::native::model

namespace detip::native::gl {

// glModelTexOverride_s: a texture swapped into one texture mapping of a model, optionally animated (0x94 bytes on the
// guest, as the beta).
struct glModelTexOverride_s {
  Ptr<model::modelInst_s> draw;    // +0x00
  int32_t index;                   // +0x04 the texture mapping, -1 until the name resolves
  Ptr<db::dbTexture_s> texture;    // +0x08
  uint32_t animMode;               // +0x0C kTexOverrideAnim...
  float clock;                     // +0x10 seconds since the texture was set
  char name[128];                  // +0x14 the texture mapping's name
};

// glModelTexOverride_s.animMode: the texture's frames over the first second then its last frame, or the frame
// dbTextureGetFrameAtTime picks.
inline constexpr uint32_t kTexOverrideAnimOnce = 0;
inline constexpr uint32_t kTexOverrideAnimTimed = 1;

// A point light of a model unit (100 bytes on the guest; the record glModelInsertPointLightsIntoScene copies into a
// scene point light, lightMainPointLight_s), and the point lights of a model (its unit 17, dbModel_s runtime +0x28):
// the lights and the textures they refer to by index. They are the model loader's records (game/db/db_types.h).
using glModelPointLight_s = db::dbLightVolume_s;
using glModelPointLights_s = db::dbLightVolumes_s;

// An entry of the models waiting to be freed (8 bytes on the guest): the model and the frame it was killed on. (Also
// in game/avatar/avatar_pending.h, which should take it from here.)
struct glModelDumpEntry_s {
  Ptr<model::modelInst_s> model;
  uint32_t unknown_04;
};

// glModelWorkspace_s (the guest's 0x82C3BF60): the frame counter a killed model is stamped with and the dump list.
// The target device of each thread slot (+0x1C on) is a thread local here.
struct glModelWorkspace_s {
  uint32_t unknown_00;
  uint32_t counter;           // +0x04
  Ptr<ds::dsList_s> dumpList;  // +0x08 of glModelDumpEntry_s
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets.
static_assert(sizeof(model::glModelPose_s) == 8 && sizeof(model::modelInst_s) == 0x2E0 && offsetof(model::modelInst_s, sgInst) == 0x144 && offsetof(model::modelInst_s, visQuery) == 0x130);
static_assert(sizeof(glModelTexOverride_s) == 0x94 && sizeof(glModelDumpEntry_s) == 8);
#endif

}  // namespace detip::native::gl
