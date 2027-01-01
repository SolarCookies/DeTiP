// pinataavatar_impact_ida, native: a hit taken by a pinata avatar. Retail 0x82512AC0, never decompiled in stage 1
// game/pinataavatar/pinataavatar_impact.cpp, so converted straight from the IDB.

#include "game/pinataavatar/pinataavatar_impact_ida.h"

#include <bit>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::pinataavatar {

namespace {

// The time the hit points show after a hit (0x8210A9F4).
constexpr float kSuccessionTime = std::bit_cast<float>(0x41200000u);  // 10

}  // namespace

// pinataavatarImpactInflictDamage(avatar, strength, a): the hit points left after a hit of the strength (never below
// 0), the succession timer restarted, and the hit points sent to the other boxes when a is set or some are left. While
// the word at 0x83DC25F0 is set the avatar has none left and nothing is sent; a hit of no strength changes nothing.
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a) {
  pinataavatarImpact_s& impact = entity::avatar_support::PinataAvatarOf(avatar)->impact;
  if (ui::uiTutorialGetReleased() != 0) {
    impact.hitPoints = 0;
    return impact.hitPoints;
  }
  if (static_cast<int32_t>(strength) <= 0) {
    return impact.hitPoints;
  }
  const int32_t left = static_cast<int32_t>(impact.hitPoints - strength);
  impact.hitPoints = static_cast<uint32_t>(left);
  impact.successionTimer = kSuccessionTime;
  if (left <= 0) {
    impact.hitPoints = 0;
  }
  if (a != 0 || static_cast<int32_t>(impact.hitPoints) > 0) {
    support::supportPinataImpactNetSyncSendHitPoints(avatar, impact.hitPoints);
  }
  return impact.hitPoints;
}
DETIP_NATIVE(sub_82512AC0, pinataavatarImpactInflictDamage);

}  // namespace detip::native::pinataavatar
