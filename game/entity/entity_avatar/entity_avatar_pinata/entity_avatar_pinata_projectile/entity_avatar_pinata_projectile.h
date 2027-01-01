#pragma once

// entity_avatar_pinata_projectile, native: what pinatas and props throw, its functions with native versions. Each is
// marked with its guest symbol where it is defined. A projectile is an avatar::avatarInst_s; its own part is
// ProjectileOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile/entity_avatar_pinata_projectile_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

struct fxNextGenEmitter_s;

}  // namespace detip::native::fx

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_projectile.cpp
obj::objFunc_s* entityAvatarPinataProjectileClassFuncGet();
void entityAvatarPinataProjectile_meGetSize(obj::objSizeInfo_s* sizeInfo);  // native only: the guest's table shares the fence's
uint32_t entityAvatarPinataProjectile_meInstConstruct(avatar::avatarInst_s* projectile);
void entityAvatarPinataProjectile_meSetEmitterParams(fx::fxNextGenEmitter_s* emitter, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t mode);
void entityAvatarPinataProjectile_meExplodeProjectileFx(avatar::avatarInst_s* projectile);
void entityAvatarPinataProjectile_meExplodeProjectileAvatar(avatar::avatarInst_s* projectile);
void entityStatePinataFight_meSetEmitterParams(fx::fxNextGenEmitter_s* emitter, const ml::mlVec* pos, const ml::mlVec* dir);
uint32_t entityAvatarPinataProjectile_meInstMessage(avatar::avatarInst_s* projectile, obj::objMsg_s* msg);
int32_t entityAvatarPinataProjectileInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* projectile);
uint32_t entityAvatarPinataProjectile_meCheckFloorHits(scene::sceneObjHitWorkspace_s* hits, avatar::avatarInst_s* projectile, ml::mlVec* velocity);
void entityAvatarPinataProjectile_meDoHits(avatar::avatarInst_s* projectile, ml::mlVec* velocity);
void entityAvatarPinataProjectile_meInstTick(avatar::avatarInst_s* projectile);

void entityAvatarPinataProjectileInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
