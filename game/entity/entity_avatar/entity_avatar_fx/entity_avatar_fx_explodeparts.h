#pragma once

// entity_avatar_fx_explodeparts, native (stage 2): an avatar that is the exploding copy of another one, a clone of its
// model whose parts fly apart (stage 1 game/entity/entity_avatar/entity_avatar_fx). It is an avatar (avatarInst_s)
// followed by its own part, guest +0x960 (entityAvatarFxExplodeParts_meGetSize, 8220D2E8, reports 2464 bytes and 496
// of parameters).

#include <bit>
#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/support/support_core_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entityAvatarFxExplodePartsInst_s: the class's own part, guest +0x960 to +0x9A0.
struct entityAvatarFxExplodePartsInst_s {
  support::supportAvatarExplode_s explode;  // +0x960
  int32_t calloutId;                        // +0x998 the callout played on the begin message
  uint8_t unknown_99C[4];                   // +0x99C
};

// entityAvatarFxExplodePartsParams_s: what an explosion is made from, the avatar's parameters and the class's own
// (guest +0x1C8 to +0x1F0). The support code fills the speed, spread, count, gravity and spin itself.
struct entityAvatarFxExplodePartsParams_s {
  avatar::avatarParams_s avatar;           // +0x000
  Ptr<avatar::avatarInst_s> source;        // +0x1C8 what explodes
  int32_t calloutId;                       // +0x1CC
  float speed;                             // +0x1D0 the explode init's second float
  float spread;                            // +0x1D4 its first float
  uint32_t count;                          // +0x1D8
  float gravity;                           // +0x1DC its fourth float
  float spin;                              // +0x1E0 its fifth float
  float life;                              // +0x1E4 its third float
  alignas(8) uint8_t cloneModelAid[avatar::kAidSize];  // +0x1E8 a model to clone into, empty for a copy of the source's
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarFxExplodePartsInst_s) == 2464 - 0x960 && offsetof(entityAvatarFxExplodePartsInst_s, calloutId) == 2456 - 0x960);
static_assert(sizeof(entityAvatarFxExplodePartsParams_s) == 496 && offsetof(entityAvatarFxExplodePartsParams_s, source) == 456 && offsetof(entityAvatarFxExplodePartsParams_s, cloneModelAid) == 488);
#endif

// The class's part of an avatar.
inline entityAvatarFxExplodePartsInst_s* ExplodePartsOf(avatar::avatarInst_s* avatar) {
  return avatar_support::AvatarPartOf<entityAvatarFxExplodePartsInst_s>(avatar);
}

// The burst most callers make of an avatar (crates, actors, eggs, impacts, traps): callout 21, speed 0.7, spread 1, no
// count, gravity 0.2 and spin 0.3 (0x8204E438, 0x8215C734, 0x820C92DC, 0x8210AA10), at the avatar's model scale.
inline constexpr int32_t kExplodeBurstCallout = 21;
inline constexpr float kExplodeBurstSpeed = std::bit_cast<float>(0x3F333333u);
inline constexpr float kExplodeBurstSpread = 1.0f;
inline constexpr float kExplodeBurstGravity = std::bit_cast<float>(0x3E4CCCCDu);
inline constexpr float kExplodeBurstSpin = std::bit_cast<float>(0x3E99999Au);

inline void ExplodePartsSetBurst(entityAvatarFxExplodePartsParams_s* params, float scale) {
  params->count = 0;
  params->speed = kExplodeBurstSpeed;
  params->calloutId = kExplodeBurstCallout;
  params->spread = kExplodeBurstSpread;
  params->gravity = kExplodeBurstGravity;
  params->spin = kExplodeBurstSpin;
  params->avatar.modelScale = scale;
}

// entity_avatar_fx_explodeparts.cpp
void entityAvatarFxExplodeParts_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarFxExplodePartsClassFuncGet();
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);

// The params' size and fields by the guest offsets older pending headers name them by: GetKind the callout (+460),
// GetSpeed the speed (+464), GetUnit the spread (+468), GetWord472 the count, GetSpin the gravity (+476), GetSpread the
// spin (+480) and GetScale the model scale (+212). New code writes the fields.
uint32_t entityAvatarFxExplodePartsParamsSize();
uint32_t* entityAvatarFxExplodePartsParamsGetKind(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpeed(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetUnit(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetWord472(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpin(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpread(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetScale(entityAvatarFxExplodePartsParams_s* params);

uint32_t entityAvatarFxExplodeParts_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarFxExplodeParts_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarFxExplodeParts_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarFxExplodeParts_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
int32_t entityAvatarFxExplodePartsInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);

void entityAvatarFxExplodePartsInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
