#pragma once

// entity_avatar_misc_animdelete, native (stage 2): an avatar that plays its animation once and removes itself at its
// end, fading out over a set time when it has one (stage 1 game/entity/entity_avatar/entity_avatar_misc). It is an
// avatar (avatarInst_s) followed by its own part, guest +0x960 (entityAvatarMiscAnimDelete_meGetSize, 8220D7D0, reports
// 2408 bytes and 472 of parameters).

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entityAvatarMiscAnimDeleteInst_s: the class's own part, guest +0x960 to +0x968.
struct entityAvatarMiscAnimDeleteInst_s {
  float fadeTime;          // +0x960 the fade out's length, 0 for none
  uint8_t unknown_964[4];  // +0x964
};

// entityAvatarMiscAnimDeleteParams_s: the class's own parameters, guest +0x1C8 to +0x1D8.
struct entityAvatarMiscAnimDeleteParams_s {
  float cycle;             // +0x1C8 where the animation starts
  float rate;              // +0x1CC its cycle time; below zero it plays backwards
  float fadeTime;          // +0x1D0
  uint8_t unknown_1D4[4];  // +0x1D4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarMiscAnimDeleteInst_s) == 2408 - 0x960 && sizeof(entityAvatarMiscAnimDeleteParams_s) == 472 - 0x1C8);
#endif

// The class's part of an avatar and of its parameters.
inline entityAvatarMiscAnimDeleteInst_s* AnimDeleteOf(avatar::avatarInst_s* avatar) {
  return avatar_support::AvatarPartOf<entityAvatarMiscAnimDeleteInst_s>(avatar);
}

inline const entityAvatarMiscAnimDeleteParams_s* AnimDeleteParamsOf(const obj::objParams_s* params) {
  return avatar_support::AvatarParamsPartOf<entityAvatarMiscAnimDeleteParams_s>(params);
}

// entity_avatar_misc_animdelete.cpp
void entityAvatarMiscAnimDelete_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarMiscAnimDeleteClassFuncGet();
uint32_t entityAvatarMiscAnimDelete_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarMiscAnimDelete_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarMiscAnimDelete_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
int32_t entityAvatarMiscAnimDeleteInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);

void entityAvatarMiscAnimDeleteInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
