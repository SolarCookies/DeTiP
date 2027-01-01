// stats_actor_movement_runtime_speeds, native: the runtime walk and swim speeds of an actor, from how far its
// animations move it, the random pause between its walks, and the five movement animation aid getters.
//
// The getters stage 1 calls statsActorMovementGetAnimAid0 to 4 copy 8 bytes from +1784 to +1816 of their first
// argument. Stage 1 names it the movement stats, but every caller passes a stats asset's start, and those offsets lie
// inside an animal's stats (statsActorAnimal_s, unknown_6B8), so they are read there.

#include <bit>
#include <cstddef>

#include "game/stats/stats.h"
#include "game/stats/stats_actor/stats_actor_movement/stats_actor_movement_runtime/stats_actor_movement_runtime_speeds.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr const char* kPercentS = "%s";  // 0x8212E204

constexpr const char* kTiptoeFormat = "aid_anim_pinata_actor_%s_%s_tiptoe";      // 0x8213CC58
constexpr const char* kWalkFormat = "aid_anim_pinata_actor_%s_%s_walk";          // 0x8213CC7C
constexpr const char* kJogFormat = "aid_anim_pinata_actor_%s_%s_jog";            // 0x8213CCA0
constexpr const char* kRunFormat = "aid_anim_pinata_actor_%s_%s_run";            // 0x8213CCC0
constexpr const char* kSwimSlowFormat = "aid_anim_pinata_actor_%s_%s_swimslow";  // 0x8213CCE0
constexpr const char* kSwimFastFormat = "aid_anim_pinata_actor_%s_%s_swimfast";  // 0x8213CD08

constexpr float kDefaultTiptoe = 5.0f;  // 820E6E90
constexpr float kDefaultWalk = 15.0f;   // 82109684
constexpr float kNoJog = std::bit_cast<float>(0x47C34FF3u);     // 99999.9 (82161CB8)
constexpr float kFasterBy = std::bit_cast<float>(0x3F99999Au);  // 1.2 (821611E8)

// The forward speed of the animation format names for the actor's class, or 0 when it has none (found tells which).
float AnimSpeed(const statsCommon_s* stats, const char* className, const char* format, bool* found) {
  char* buffer = AidFormatBuffer();
  libcmt::sprintf_s(buffer, kAidFormatBufferSize, format, className, kPercentS);
  char aid[kAidTextSize];
  *found = statsCommonGetAid(stats, aid, buffer) != 0;
  if (!*found) {
    return 0.0f;
  }
  return support::supportAnimCalculateForwardMoveSpeed(aid);
}

// The speed of the animation when it has one that moves forward, else the default.
float SpeedOr(const statsCommon_s* stats, const char* className, const char* format, float fallback) {
  bool found = false;
  const float speed = AnimSpeed(stats, className, format, &found);
  return found && speed > 0.0f ? speed : fallback;
}

// A pip of a helper's stats copied into aid; whether it is set.
int32_t GetPip(const uint8_t* pip, uint8_t* aid) {
  CopyAid(aid, pip);
  return AidIsSet(aid) ? 1 : 0;
}

const statsActorHelper_s* HelperStats(const statsCommon_s* stats) {
  return StatsAs<statsActorHelper_s>(stats);
}

}  // namespace

// statsActorMovementGetRandomPause(stats, timeMin, timeMax) (name proposed; the beta's is
// statsActorCommonGetWaitMinMaxTime): one of the actor's two wait ranges into the outs: the first when a random float
// is above its chance, else the second.
void statsActorMovementGetRandomPause(const statsActorCommon_s* stats, float* timeMin, float* timeMax) {
  const float random = RandomUnit();
  const statsActorCommon_Attributes_Wait_s& wait = stats->attributes.wait;
  const bool shorter = random > wait.longer.probability;
  const float low = shorter ? wait.minTime : wait.longer.minTime;
  const float high = shorter ? wait.maxTime : wait.longer.maxTime;
  *timeMax = high;
  *timeMin = low;
}
DETIP_NATIVE(sub_8254AAA8, statsActorMovementGetRandomPause);

// A helper's pips (the names proposed before the records named them: the pips at +1784 to +1816 of the helper's stats,
// statsActorHelper_s), each into aid; whether it is set.
int32_t statsActorMovementGetAnimAid0(const statsCommon_s* stats, uint8_t* aid) {
  return GetPip(HelperStats(stats)->introPip, aid);
}
DETIP_NATIVE(sub_8254AB50, statsActorMovementGetAnimAid0);

int32_t statsActorMovementGetAnimAid1(const statsCommon_s* stats, uint8_t* aid) {
  return GetPip(HelperStats(stats)->outOfWorkPip, aid);
}
DETIP_NATIVE(sub_8254ABE0, statsActorMovementGetAnimAid1);

int32_t statsActorMovementGetAnimAid2(const statsCommon_s* stats, uint8_t* aid) {
  return GetPip(HelperStats(stats)->cantReachWorkPip, aid);
}
DETIP_NATIVE(sub_8254AC70, statsActorMovementGetAnimAid2);

int32_t statsActorMovementGetAnimAid3(const statsCommon_s* stats, uint8_t* aid) {
  return GetPip(HelperStats(stats)->isTrappedPip, aid);
}
DETIP_NATIVE(sub_8254AD00, statsActorMovementGetAnimAid3);

int32_t statsActorMovementGetAnimAid4(const statsCommon_s* stats, uint8_t* aid) {
  return GetPip(HelperStats(stats)->isTrappedExitingPip, aid);
}
DETIP_NATIVE(sub_8254AD90, statsActorMovementGetAnimAid4);

// _statsActorMovementRuntimeCalculateWalkSpeeds(movement, stats, className): tiptoe (5 without its animation), walk
// (15), jog (none: 99999.9) and run speeds; a run without its animation is 1.2 times the jog, or the walk when there is
// no jog.
void _statsActorMovementRuntimeCalculateWalkSpeeds(statsActorMovement_s* movement, const statsCommon_s* stats, const char* className) {
  statsActorMovementRuntimeSpeeds_s& speeds = movement->runTime.speeds;
  speeds.walk.defaultTiptoe = SpeedOr(stats, className, kTiptoeFormat, kDefaultTiptoe);
  speeds.walk.defaultWalk = SpeedOr(stats, className, kWalkFormat, kDefaultWalk);
  bool found = false;
  float speed = AnimSpeed(stats, className, kJogFormat, &found);
  if (found && speed > 0.0f) {
    speeds.walk.defaultJog = speed;
    speeds.walk.hasJogAnim = 1;
  } else {
    speeds.walk.hasJogAnim = 0;
    speeds.walk.defaultJog = kNoJog;
  }
  speed = AnimSpeed(stats, className, kRunFormat, &found);
  if (found && speed > 0.0f) {
    speeds.walk.defaultRun = speed;
    return;
  }
  const float base = speeds.walk.hasJogAnim != 0 ? speeds.walk.defaultJog : speeds.walk.defaultWalk;
  speeds.walk.defaultRun = base * kFasterBy;
}
DETIP_NATIVE(sub_8254AE20, _statsActorMovementRuntimeCalculateWalkSpeeds);

// _statsActorMovementRuntimeCalculateSwimSpeeds(movement, stats, className): the slow swim speed (15 without its
// animation) and the fast one (1.2 times the slow one without its animation).
void _statsActorMovementRuntimeCalculateSwimSpeeds(statsActorMovement_s* movement, const statsCommon_s* stats, const char* className) {
  statsActorMovementRuntimeSpeeds_s& speeds = movement->runTime.speeds;
  speeds.swim.defaultWalk = SpeedOr(stats, className, kSwimSlowFormat, kDefaultWalk);
  bool found = false;
  const float speed = AnimSpeed(stats, className, kSwimFastFormat, &found);
  if (found && speed > 0.0f) {
    speeds.swim.defaultRun = speed;
    return;
  }
  speeds.swim.defaultRun = speeds.swim.defaultWalk * kFasterBy;
}
DETIP_NATIVE(sub_8254B018, _statsActorMovementRuntimeCalculateSwimSpeeds);

}  // namespace detip::native::stats
