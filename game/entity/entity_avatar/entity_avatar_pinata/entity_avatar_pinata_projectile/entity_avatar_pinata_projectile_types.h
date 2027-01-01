#pragma once

// entity_avatar_pinata_projectile, native (stage 2): the structures of what pinatas and props throw (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile.cpp). A projectile is 3856 bytes on the
// guest, its parameters 616 (the fence's meGetSize, 82338FB8, which the guest's table shares): a pinata avatar, then
// the projectile's own part (entityAvatarPinataProjectileInst_s, guest +0xEC0 on), found with ProjectileOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments,
// the names the projectile's _Serialise saves the fields under. Sizes and offsets are checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// entityAvatarPinataProjectileInst_s: the projectile's own fields, guest +0xEC0 to +0xF10.
struct entityAvatarPinataProjectileInst_s {
  ml::mlRot_s rotationSpeed;               // +0xEC0 the spin, radians a second
  ml::mlRot_s rotationGravityIndependent;  // +0xECC the spin so far
  ml::mlVec lastFloorContact;              // +0xED8
  uint32_t targetAlerted;                  // +0xEE4 the thrower's opponent was told it comes (message 466)
  uint32_t projectileDoesDamage;           // +0xEE8
  int32_t trail;                           // +0xEEC the trail emitter's slot handle, -1 for none; not saved
  uint32_t afterHitNatrualMovement;        // +0xEF0 it ricocheted and moves on its own
  uint32_t onFloorAtRest;                  // +0xEF4
  int32_t armed;                           // +0xEF8 kProjectileArmed*
  float timeTillFade;                      // +0xEFC
  uint32_t doingFadeOut;                   // +0xF00
  float gravity;                           // +0xF04
  uint32_t projectileHasHit;               // +0xF08
  uint32_t hasElectricityEffect;           // +0xF0C a charged throw: an electricity effect follows it
};

// entityAvatarPinataProjectileInst_s.armed: not yet clear of its thrower, hitting avatars, spent.
inline constexpr int32_t kProjectileArmedNot = 0;
inline constexpr int32_t kProjectileArmedLive = 1;
inline constexpr int32_t kProjectileArmedSpent = 2;

// stats::statsAvatarProjectile_s.explode: what a hit does to it besides a ricochet.
inline constexpr int32_t kProjectileExplodeFx = 1;
inline constexpr int32_t kProjectileExplodeAvatar = 2;

// Message 468, a projectile hit told to its thrower, which may take it (handled). Its point and normal are the
// sender's locals.
struct entityAvatarPinataProjectileMsgHit_s {
  obj::objMsg_s head;                // +0x00
  Ptr<avatar::avatarInst_s> avatar;  // +0x04 the avatar hit
  uint32_t handled;                  // +0x08 set by a thrower that took it
  Ptr<avatar::avatarInst_s> projectile;  // +0x0C
  Ptr<const ml::mlVec> point;        // +0x10
  Ptr<const ml::mlVec> normal;       // +0x14
};

// Message 466, the projectile on its way told to the thrower's opponent.
struct entityAvatarPinataProjectileMsgIncoming_s {
  obj::objMsg_s head;                    // +0x00
  Ptr<avatar::avatarInst_s> projectile;  // +0x04
};

// Message 160, a launcher gone: the avatar that launched the projectiles it removes.
struct entityAvatarPinataProjectileMsgLauncher_s {
  obj::objMsg_s head;                  // +0x00
  Ptr<avatar::avatarInst_s> launcher;  // +0x04
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataProjectileInst_s) == 3856 - 0xEC0);
static_assert(offsetof(entityAvatarPinataProjectileInst_s, targetAlerted) == 3812 - 0xEC0 && offsetof(entityAvatarPinataProjectileInst_s, trail) == 3820 - 0xEC0);
static_assert(offsetof(entityAvatarPinataProjectileInst_s, armed) == 3832 - 0xEC0 && offsetof(entityAvatarPinataProjectileInst_s, projectileHasHit) == 3848 - 0xEC0);
static_assert(sizeof(entityAvatarPinataProjectileMsgHit_s) == 24 && sizeof(entityAvatarPinataProjectileMsgIncoming_s) == 8);
#endif

// The projectile's own part of an avatar.
inline entityAvatarPinataProjectileInst_s* ProjectileOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataProjectileInst_s>(avatar);
}

// The projectile's stats (its juice's stats unit's data), null without a unit.
inline const stats::statsAvatarProjectile_s* ProjectileStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarProjectile_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
