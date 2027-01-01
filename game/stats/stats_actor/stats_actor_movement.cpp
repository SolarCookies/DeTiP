// stats_actor_movement, native: an actor's movement stats: opened into its runtime speeds, and the turn rates,
// accelerations and speeds by movement type.

#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kUnknown = "Unknown";                             // 0x8213F5FC
constexpr const char* kClimbFormat = "aid_anim_pinata_actor_%s_%s_climb";  // 0x8213CD30
constexpr const char* kPercentS = "%s";                                 // 0x8212E204
constexpr float kDefaultClimbSpeed = 20.0f;                             // 8215C718

// statsActorMovementType_e as these getters switch on it.
constexpr int32_t kTypeWalk = 1;
constexpr int32_t kTypeSwim = 2;
constexpr int32_t kTypeClimb = 3;
constexpr int32_t kTypeFly = 4;

// The index of a pinata tag in tables of class entries starts at this word.
constexpr uint32_t kClassTableFirstWord = 91;

}  // namespace

// statsActorMovementOpen(movement, stats): once, for stats with their own model: the walk and swim speeds worked out
// and the climb speed taken from the climb animation (20 when it has none or does not move).
void statsActorMovementOpen(statsActorMovement_s* movement, const statsCommon_s* stats) {
  if (statsCommonGetIsUsingOwnModel(stats) == 0 || movement->runTime.initialised != 0) {
    return;
  }
  const int32_t tagClass = support::supportPinataTagClassify(stats->ownTag);
  const char* className = tagClass != kClassNone ? support::supportPinataTagClassName(tagClass) : kUnknown;
  _statsActorMovementRuntimeCalculateWalkSpeeds(movement, stats, className);
  _statsActorMovementRuntimeCalculateSwimSpeeds(movement, stats, className);
  char* format = AidFormatBuffer();
  libcmt::sprintf_s(format, kAidFormatBufferSize, kClimbFormat, className, kPercentS);
  char aid[kAidTextSize];
  if (statsCommonGetAid(stats, aid, format) != 0) {
    float speed = support::supportAnimCalculateForwardMoveSpeed(aid);
    if (!(speed > 0.0f)) {
      speed = kDefaultClimbSpeed;
    }
    movement->runTime.speeds.climb.defaultWalk = speed;
  } else {
    movement->runTime.speeds.climb.defaultWalk = kDefaultClimbSpeed;
  }
  movement->runTime.fly.isSet = 0;
  movement->db.playerControlled.useRegularWalkValues = 0;
  movement->runTime.initialised = 1;
}
DETIP_NATIVE(sub_8254B120, statsActorMovementOpen);

// statsActorMovementGetTurnRate(movement, type, playerControlled): the turn rate of a movement type (the player
// controlled ones for walking and flying when they apply), 0 for any other type.
float statsActorMovementGetTurnRate(const statsActorMovement_s* movement, int32_t type, uint32_t playerControlled) {
  const bool controlled = playerControlled != 0 && movement->db.playerControlled.useRegularWalkValues == 0;
  switch (type) {
    case kTypeWalk:
      return controlled ? movement->db.playerControlled.walk.turnRate : movement->db.walk.turnRate;
    case kTypeSwim:
      return movement->db.swim.turnRate;
    case kTypeClimb:
      return movement->db.climb.turnRate;
    case kTypeFly:
      return controlled ? movement->db.playerControlled.fly.turnRate : movement->db.fly.turnRate;
    default:
      return 0.0f;
  }
}
DETIP_NATIVE(sub_8254B230, statsActorMovementGetTurnRate);

// statsActorMovementGetRuntimeSpeed(movement, type, [unused], kind, fallback) (name proposed): a runtime speed by kind
// (0 walk, 1 swim, 2 climb, 3 fly) and type; a type the kind has no speed for answers fallback (the f1 the caller
// passed). kind is not checked (the original's jump table has 4 entries, and any other
// kind takes the fly speeds here).
float statsActorMovementGetRuntimeSpeed(const statsActorMovement_s* movement, int32_t type, [[maybe_unused]] uint32_t unused, uint32_t kind, float fallback) {
  const statsActorMovementRuntimeSpeeds_s& speeds = movement->runTime.speeds;
  switch (kind) {
    case 0:
      if (type == 1) {
        return speeds.walk.defaultTiptoe;
      }
      if (type == 2) {
        return speeds.walk.defaultWalk;
      }
      return type == 3 ? speeds.walk.defaultRun : fallback;
    case 1:
      if (type == 2) {
        return speeds.swim.defaultWalk;
      }
      return type == 3 ? speeds.swim.defaultRun : fallback;
    case 2:
      return (type >= 2 && type <= 3) ? speeds.climb.defaultWalk : fallback;
    default:
      if (type == 2) {
        return movement->db.fly.walkSpeed;
      }
      return type == 3 ? movement->db.fly.chaseSpeed : fallback;
  }
}
DETIP_NATIVE(sub_8254B2E8, statsActorMovementGetRuntimeSpeed);

// statsActorMovementGetMeander(movement, timeMin, timeMax) (name proposed; the beta's is
// statsActorMovementGetWalkMinMaxDistance): the walk's minimum and maximum distance into the two outs, and a random
// angle from the direction variation, negated half the time (by the sign of the next random seed).
float statsActorMovementGetMeander(const statsActorMovement_s* movement, float* timeMin, float* timeMax) {
  *timeMin = movement->db.walk.minDistance;
  *timeMax = movement->db.walk.maxDistance;
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  const bool positive = static_cast<int32_t>(next) > 0;
  const float random = RandomUnit();
  const float low = movement->db.directionVariation.min;
  const float span = movement->db.directionVariation.max - low;
  return positive ? low + span * random : -(low + span * random);
}
DETIP_NATIVE(sub_8254B398, statsActorMovementGetMeander);

// supportPinataTagClassifyGetOffsetFromStartOfClass(table, tag): the word for tag in a table indexed by the tag's place
// in its class (counted from 0 at the class's first tag, as a 16 bit index), from the table's word 91.
uint32_t supportPinataTagClassifyGetOffsetFromStartOfClass(const uint32_t* table, int32_t tag) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  const int32_t first = tagClass != kClassNone ? support::supportPinataTagClassFirstTag(tagClass) : 1;
  const uint32_t index = static_cast<uint32_t>(tag - first - 1) & 0xFFFFu;
  return table[index + kClassTableFirstWord];
}
DETIP_NATIVE(sub_8254B490, supportPinataTagClassifyGetOffsetFromStartOfClass);

// statsActorMovementGetAcceleration(stats, type, playerControlled): the acceleration of a movement type (the player
// controlled ones for walking and flying when they apply), 0 for any other type. It takes the actor's stats, not its
// movement stats.
float statsActorMovementGetAcceleration(const statsActorCommon_s* stats, int32_t type, uint32_t playerControlled) {
  const statsActorMovement_s& movement = stats->movement;
  const bool controlled = playerControlled != 0 && movement.db.playerControlled.useRegularWalkValues == 0;
  switch (type) {
    case kTypeWalk:
      return controlled ? movement.db.playerControlled.walk.acceleration : movement.db.walk.acceleration;
    case kTypeSwim:
      return movement.db.swim.acceleration;
    case kTypeClimb:
      return movement.db.climb.acceleration;
    case kTypeFly:
      return controlled ? movement.db.playerControlled.fly.acceleration : movement.db.fly.acceleration;
    default:
      return 0.0f;
  }
}
DETIP_NATIVE(sub_8254B4F8, statsActorMovementGetAcceleration);

}  // namespace detip::native::stats
