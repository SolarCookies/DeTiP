// support_pinata_actor_state_movement, native: how fast a pinata moves and animates for an urgency: the movement anim
// and its rate from the body's anim speeds, the urgency a hired helper's speed modifier makes, and the radius it flies
// at.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_scalar.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr uint32_t kGaitWalk = 2;
constexpr uint32_t kGaitRun = 3;

// The volume a flying avatar's radius comes from: any volume of its model (mask -1), the switch tested.
constexpr uint32_t kFlyVolumeMask = 0xFFFFFFFFu;

// The movement stats' walk and run speeds for a move mode (1 walk, 2 swim, 3 climb, 4 fly), 0 for any other mode.
float WalkSpeed(const stats::statsActorCommon_s* stats, uint32_t mode) {
  switch (mode) {
    case 1:
      return stats->movement.runTime.speeds.walk.defaultWalk;
    case 2:
      return stats->movement.runTime.speeds.swim.defaultWalk;
    case 3:
      return stats->movement.runTime.speeds.climb.defaultWalk;
    case 4:
      return stats->movement.db.fly.walkSpeed;
    default:
      return 0.0f;
  }
}

float RunSpeed(const stats::statsActorCommon_s* stats, uint32_t mode) {
  switch (mode) {
    case 1:
      return stats->movement.runTime.speeds.walk.defaultRun;
    case 2:
      return stats->movement.runTime.speeds.swim.defaultRun;
    case 3:
      return stats->movement.runTime.speeds.climb.defaultWalk;
    case 4:
      return stats->movement.db.fly.chaseSpeed;
    default:
      return 0.0f;
  }
}

// A helper's speed range kind: 4 while it hovers, 3 while it climbs, else 2 under water and 1 on land.
uint32_t HelperKind(entity::entityBodyPinataInst_s* body) {
  if (Flag(body, kFlagHovers) != 0) {
    return 4;
  }
  if (Flag(body, kFlagClimbing) != 0) {
    return 3;
  }
  return body->pinataBody.actorBody._hit.water.isUnderWater != 0 ? 2u : 1u;
}

// The body's current walk (or run) anim speed range of a helper kind: walking and running on land, swimming, climbing,
// or 1 and 1.
void HelperRange(const entity::entityBodyPinataInst_s* body, uint32_t kind, bool run, float& low, float& high) {
  const stats::statsActorMovementAnimSpeeds_s& speeds = body->currentSpeeds;
  switch (kind) {
    case 1:
      low = run ? speeds.walk.runAnimSpeedMin : speeds.walk.walkAnimSpeedMin;
      high = run ? speeds.walk.runAnimSpeedMax : speeds.walk.walkAnimSpeedMax;
      break;
    case 2:
      low = run ? speeds.swim.runAnimSpeedMin : speeds.swim.walkAnimSpeedMin;
      high = run ? speeds.swim.runAnimSpeedMax : speeds.swim.walkAnimSpeedMax;
      break;
    case 3:
      low = speeds.climb.walkAnimSpeedMin;
      high = speeds.climb.walkAnimSpeedMax;
      break;
    default:
      low = 1.0f;
      high = 1.0f;
      break;
  }
}

// How far the value lies outside [low, high] once mapped back: 0 inside (or NaN), else |map(mapped) - value|.
float OutsideBy(float value, float mapped, float low, float high, float toLow, float toHigh) {
  if (!(value < low) && !(value > high)) {
    return 0.0f;
  }
  const float back = ml::mlMap(mapped, toLow, toHigh, low, high);
  return std::fabs(back - value);
}

}  // namespace

// supportPinataActorStateMovementGetAnimationFromUrgency(body, actor, mode, fallbackGait, choose, gait, rate, speed,
// urgency, value): the movement gait (2 walk, 3 run) for an urgency, written to *gait, the anim rate for value mapped
// across the gait's speed range to *rate, and the speed to *speed. Up to urgency 1 the body walks; past it the run range
// applies, with the gait chosen by value against the walk range's top (when choose is set) or the fallback, always run
// with the body's always run flag.
void supportPinataActorStateMovementGetAnimationFromUrgency(actor::actorBodyInst_s* body, avatar::avatarInst_s* actor, uint32_t mode, uint32_t fallbackGait, uint32_t choose, uint32_t* gait, float* rate, float* speed, float urgency, float value) {
  entity::entityBodyPinataInst_s* pinataBody = PinataBody(body);
  const stats::statsActorCommon_s* stats = OwnStats(actor);
  const uint32_t flag = Flag(pinataBody, kFlagMovement);
  const uint32_t alwaysRun = Flag(pinataBody, kFlagAlwaysRun);
  const float modifier = entity::entityBodyPinataGetSpeedModifier(pinataBody);
  const float effective = supportPinataActorStateMovementGetUrgencyBasedOnModifier(body, urgency, modifier);
  const float scale = AvatarScale(actor);
  float low = 0.0f;
  float high = 0.0f;
  entity::entityBodyPinataGetMovementAnimSpeeds(pinataBody, mode, static_cast<int32_t>(kGaitWalk), flag, &low, &high);
  const float walkScale = WalkSpeed(stats, mode) * scale;
  float fromLow = walkScale * low;
  float fromHigh = walkScale * high;
  float toLow = low;
  float toHigh = high;
  uint32_t chosen = kGaitWalk;
  float mapped = 0.0f;
  if (!(effective > 1.0f)) {
    mapped = ml::mlMap(value, fromLow, fromHigh, toLow, toHigh);
    const float walkRate = toLow + (toHigh - toLow) * effective;
    *speed = walkRate * walkScale;
  } else {
    // The run range is read with its minimum into high and its maximum into low, as the original passes them.
    entity::entityBodyPinataGetMovementAnimSpeeds(pinataBody, mode, static_cast<int32_t>(kGaitRun), flag, &high, &low);
    const float runLowRate = high;
    const float over = effective - 1.0f;
    const float runHighRate = low;
    const float runScale = RunSpeed(stats, mode) * scale;
    const float runFromLow = runScale * runLowRate;
    const float runRate = runLowRate + (runHighRate - runLowRate) * over;
    if (choose != 0) {
      const float walkTop = std::max(runFromLow, fromHigh);
      chosen = value < walkTop ? kGaitWalk : kGaitRun;
      if (alwaysRun != 0) {
        chosen = kGaitRun;
      }
    } else {
      chosen = fallbackGait;
    }
    if (chosen == kGaitRun) {
      fromLow = runFromLow;
      const float runFromHigh = runScale * runHighRate;
      fromHigh = runFromHigh;
      toLow = runLowRate;
      toHigh = runRate;
    } else {
      chosen = kGaitWalk;
    }
    mapped = ml::mlMap(value, fromLow, fromHigh, toLow, toHigh);
    *speed = runScale * runRate;
  }
  *gait = chosen;
  *rate = mapped;
}
DETIP_NATIVE(sub_82553058, supportPinataActorStateMovementGetAnimationFromUrgency);

// supportPinataActorStateMovementGetFlyRadius(avatar): the radius the avatar flies at: its model's first volume radius
// scaled (absolute) or 0, brought halfway to its first volume unit's scaled radius when that is smaller (fsel: a NaN
// keeps the halfway value).
float supportPinataActorStateMovementGetFlyRadius(avatar::avatarInst_s* avatar) {
  float radius = 0.0f;
  const db::dbModel_s* model = avatar->_model.model;
  const db::dbExtent_s* flight = model != nullptr ? db::dbModelGetExtent(model) : nullptr;
  if (flight != nullptr) {
    radius = std::fabs(AvatarScale(avatar) * flight->boundingSphereRadius);
  }
  const avatar::avatarVolumeUnit_s* unit = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kFlyVolumeMask, 0, 1, 1);
  if (unit == nullptr) {
    return radius;
  }
  const float unitRadius = AvatarScale(avatar) * reinterpret_cast<const avatar::avatarVolumeUnitSphere_s*>(unit)->radius;
  const float halfway = (unitRadius + radius) * 0.5f;
  return std::max(halfway, unitRadius);
}
DETIP_NATIVE(sub_825532B8, supportPinataActorStateMovementGetFlyRadius);

// supportPinataActorStateMovementGetUrgencyBasedOnModifier(body, urgency, modifier): a hired helper's urgency under a
// speed modifier: the urgency mapped onto the helper's walk or run speed range (by the kind of helper), scaled by
// 1 + modifier and mapped back, preferring the range the result falls in (the walk one on a tie when the urgency was
// up to 1). Others, and a zero modifier, keep the urgency.
float supportPinataActorStateMovementGetUrgencyBasedOnModifier(actor::actorBodyInst_s* body, float urgency, float modifier) {
  avatar::avatarInst_s* actor = body->actor;
  if (modifier == 0.0f) {
    return urgency;
  }
  if (supportPinataTagIsHiredHelp(actor->_pinata.tag) == 0) {
    return urgency;
  }
  entity::entityBodyPinataInst_s* pinataBody = PinataBody(body);
  const stats::statsActorCommon_s* stats = OwnStats(actor);
  const float scale = AvatarScale(actor);
  const bool walking = !(urgency > 1.0f);
  const float walkSpeed = stats->movement.runTime.speeds.walk.defaultWalk * scale;
  float low = 0.0f;
  float high = 0.0f;
  HelperRange(pinataBody, HelperKind(pinataBody), false, low, high);
  const float walkLow = low * walkSpeed;
  const float walkHigh = high * walkSpeed;
  const float runSpeed = stats->movement.runTime.speeds.walk.defaultRun * scale;
  HelperRange(pinataBody, HelperKind(pinataBody), true, low, high);
  const float runLow = low * runSpeed;
  const float runHigh = high * runSpeed;
  const float speed = walking ? ml::mlMap(urgency, 0.0f, 1.0f, walkLow, walkHigh) : ml::mlMap(urgency, 1.0f, 2.0f, runLow, runHigh);
  const float scaled = (modifier + 1.0f) * speed;
  const float asWalk = ml::mlMap(scaled, walkLow, walkHigh, 0.0f, 1.0f);
  const float walkMiss = OutsideBy(scaled, asWalk, walkLow, walkHigh, 0.0f, 1.0f);
  const float asRun = ml::mlMap(scaled, runLow, runHigh, 1.0f, 2.0f);
  const float runMiss = OutsideBy(scaled, asRun, runLow, runHigh, 1.0f, 2.0f);
  if (walkMiss == runMiss) {
    return walking ? asWalk : asRun;
  }
  return walkMiss < runMiss ? asWalk : asRun;
}
DETIP_NATIVE(sub_82553370, supportPinataActorStateMovementGetUrgencyBasedOnModifier);

}  // namespace detip::native::support
