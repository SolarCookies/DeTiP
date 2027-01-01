#pragma once

// support_avatar, native: the functions of stage 1 game/support/support_avatar (clone, explode, fx, hide, opcode, trail,
// velocity and volume), by the source file they mirror. Each is marked with its guest symbol where it is defined. The
// path object input functions of the same folder are declared in support_core.h.
//
// Register leftovers the original's functions take and never read are left out of the native signatures. The
// structures (supportAvatarExplode_s, supportAvatarTrail_s) are laid out in support_core_types.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;

}  // namespace detip::native::db

namespace detip::native::fx {

struct effectBase;

}  // namespace detip::native::fx

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// support_avatar_clone.cpp
void supportAvatarCloneAll(avatar::avatarInst_s* dst, avatar::avatarInst_s* src, const uint8_t* modelAid);

// support_avatar_explode.cpp
void supportAvatarExplodeRelease(supportAvatarExplode_s* explode);
int32_t supportAvatarExplode_BitInfo_Serialise(serialise::serialiseStream_s* stream, supportAvatarExplode_BitInfo_s* bit);
int32_t supportAvatarExplode_Serialise(serialise::serialiseStream_s* stream, supportAvatarExplode_s* explode);
uint32_t supportAvatarExplodeTick(supportAvatarExplode_s* explode, uint32_t a);
void supportAvatarExplodeInit(supportAvatarExplode_s* explode, app::appScene_s* scene, avatar::avatarInst_s* owner, uint32_t pauseLifetime, float fadetime, float lifetime, float effectScale, float minSpeed, float maxSpeed);

// support_avatar_fx.cpp
avatar::avatarInst_s* supportAvatarFxExplode(avatar::avatarInst_s* avatar);
avatar::avatarInst_s* supportAvatarFxExplodeFrom(avatar::avatarInst_s* avatar, float speed, float spread, uint32_t a, uint32_t b, const ml::mlVec* from, uint32_t kind);
fx::effectBase* supportAvatarFxInsertCheapFadeOut(avatar::avatarInst_s* avatar, float time, uint32_t flags);

// support_avatar_hide.cpp
int32_t supportAvatarHideRemoveFromVisibleLists(avatar::avatarInst_s* avatar);

// support_avatar_opcode.cpp
int32_t meSetupRunTimeForAvatar(avatar::avatarInst_s* avatar, const uint8_t* aid, avatar::dbOpCodeRunTime_s* runTime);

// support_avatar_trail.cpp
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);
void supportAvatarGetMoveTurnRadius(avatar::avatarInst_s* avatar, float* radius);
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

// support_avatar_velocity.cpp
uint32_t supportAvatarVelocityIsTowardsAvatarXZ(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);

// support_avatar_volume.cpp
uint32_t supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, float margin);
uint32_t supportAvatarVolumeAreSolidIntersectingOtherAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);
uint32_t supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);

}  // namespace detip::native::support
