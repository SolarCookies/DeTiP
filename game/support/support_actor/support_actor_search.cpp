// support_actor_search, native: a free spot found for an actor on the far side of where it faces.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/ml/ml_angle.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"

namespace detip::native::support {

namespace {

constexpr float kSpread = 3.14159274f;     // 0x8216123C: the random turn either way
constexpr float kSectorStep = 0.3054326f;  // 0x82161A38: the turn between the sectors tried
constexpr float kNearDistance = 99.5f;     // 0x82161A3C
constexpr float kFarDistance = 100.5f;     // 0x82161A40

constexpr int32_t kSectors = 10;
constexpr uint32_t kSearchFlags = 28;
constexpr uint32_t kSearchD = 1;

}  // namespace

// supportActorSearchGetUnoccupiedPosInFront(avatar, out, angle): out set to a free spot about 100 units from the avatar,
// searched in sectors either side of the angle turned by a random amount up to pi, outside the actor's regions. Returns
// 1 when one was found.
uint32_t supportActorSearchGetUnoccupiedPosInFront(avatar::avatarInst_s* avatar, ml::mlVec* out, float angle) {
  const float yaw = ml::mlAngleAddRndRange(angle, kSpread);
  ml::mlVec position{};
  avatar::avatarPosGet(avatar, &position);
  const actor::actorInst_s* actor = actor::ActorOf(avatar);
  return supportAStarSearchForUnoccupiedWithSectorExpandEx(avatar->scene, &position, yaw, kSectorStep, kSectors, kNearDistance, kFarDistance, 0.0f, 0.0f, actor->_region.boundingRegion, actor->_region.setupExclusionRegion, out, kSearchD, kSearchFlags, actor::AsObj(avatar)->tag, nullptr, 0);
}
DETIP_NATIVE(sub_822865C0, supportActorSearchGetUnoccupiedPosInFront);

}  // namespace detip::native::support
