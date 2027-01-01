// entity_avatar_pinata_contract_netsync, native: a contract's collect message to the other boxes, and (by the source
// map, which takes them from their neighbours; they are the competitor's) the racing competitors: cheering and
// disappointment with their effects, their rank icon, their pad in the lobby's multiplayer pads, and their driving: the
// race state, lane changes and shoves, the hop, the slipstream (drafting, boosting, knocked), the drive speed parts,
// the pad's throttle and shove buttons, the AI's lane choice and the host's sync messages.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract_net.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "game/support/support_pinata_competition.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace competitor;

namespace {

constexpr uint32_t kMsgContractCollect = 209;

// The emitter slots of the reactions: the slipstream (1), the disappointments (3 and 4) and the cheer (5).
constexpr uint32_t kSlotSlip = 1;
constexpr uint32_t kSlotDisappointA = 3;
constexpr uint32_t kSlotDisappointB = 4;
constexpr uint32_t kSlotCheer = 5;
constexpr uint32_t kEffectSlots = 6;

constexpr int32_t kStateReset = 2;
constexpr int32_t kStateResting = 3;

constexpr const char* kNameCheer1 = "cheer1";            // 0x8212CB0C
constexpr const char* kNameDisappoint1 = "disappoint1";  // 0x8212D0C8
constexpr const char* kNameCheer = "cheer";              // 0x8212D0C0
constexpr const char* kNameRest = "rest";                // 0x8212D034
constexpr const char* kPadNameFormat = "Racer Pad %d";   // 0x8212D0B0
constexpr uint32_t kPadNameSize = 2048;                  // the pad's name buffer (0x83E9ECB0)
constexpr uint32_t kAidName = 128;

// The random reactions (0x82BF7B98): eight cheers, the last three of which are the three disappointments (0x82BF7BB8).
constexpr const char* kCheerNames[] = {"cheer1", "flirt1", "rest1", "rest2", "rest3", "taunt1", "groom", "investigate"};
constexpr const char* const* kDisappointNames = &kCheerNames[2];
constexpr float kCheerCount = std::bit_cast<float>(0xC1000000u);       // 0x821613D8: -8
constexpr float kDisappointCount = std::bit_cast<float>(0xC0400000u);  // 0x821611BC: -3

// The rank icons' ui tags, first to fifth, and the float icon they show in.
constexpr int32_t kRankTags[] = {674, 667, 666, 665, 664};
constexpr uint32_t kIconRank = 16;
constexpr uint32_t kRankImageSize = 32;

constexpr float kCycleEnd = std::bit_cast<float>(0x3F7D70A4u);          // 0x82161708: 0.99
constexpr float kCheerRange = 200.0f;                                    // 0x8212D02C
constexpr float kFar = std::bit_cast<float>(0x7F7FFFFFu);               // 0x82161304: FLT_MAX
constexpr float kThrottleDeadZone = std::bit_cast<float>(0x3ECCCCCDu);  // 0x820C9F6C: 0.4
constexpr float kThrottleScale = std::bit_cast<float>(0xBE2AAAAAu);     // 0x82161A2C: -1/6
constexpr float kThrottleFall = std::bit_cast<float>(0x3E4CCCCDu);      // 0x820C92DC: 0.2
constexpr float kThrottleRise = std::bit_cast<float>(0x3E19999Au);      // 0x82161138: 0.15
constexpr float kThrottleSnap = std::bit_cast<float>(0x3E6147AFu);      // 0x82161A28: 0.22
constexpr float kStickUp = std::bit_cast<float>(0x3F333333u);           // 0x8204E438: 0.7
constexpr float kStickDown = std::bit_cast<float>(0xBF333333u);         // 0x820CC440: -0.7
constexpr float kTintLow = std::bit_cast<float>(0x3DCCCCCDu);           // 0x8215C720: 0.1
constexpr float kByteMax = std::bit_cast<float>(0x437F0000u);           // 0x82161110: 255
constexpr float kAiPace = std::bit_cast<float>(0x3F666666u);            // 0x82048198: 0.9
constexpr float kSyncInterval = std::bit_cast<float>(0x3D4CCCCDu);      // 0x820CC434: 0.05
constexpr uint32_t kWhite = 0xFFFFFFFFu;                                // 0x820E8FF8

constexpr uint32_t kMsgLaneState = 440;
constexpr uint32_t kMsgThrottle = 443;
constexpr uint32_t kMsgSync = 444;
constexpr uint32_t kMsgPlace = 445;
constexpr uint32_t kHostSession = 101;
constexpr uint32_t kBlockAt = 5;  // a racer message's block, after its user byte and its pad number

constexpr int32_t kCalloutHop = 108;
constexpr int32_t kCalloutBoost = 109;
constexpr int32_t kCalloutKnocked = 110;
constexpr int32_t kCalloutShoveWindUp = 118;
constexpr int32_t kCalloutShoveMiss = 119;
constexpr int32_t kCalloutShoveRecover = 120;
constexpr int32_t kCalloutKnock = 121;
constexpr int32_t kCalloutShoveButton = 124;
constexpr int32_t kCalloutPlace = 126;

constexpr uint32_t kPadKind = 3;
constexpr uint32_t kPadFlags = 2;

// The pad buttons that ask for a shove, one way and the other.
constexpr uint32_t kShoveRight = 0x2000u | 0x8000u | 0x20000u;
constexpr uint32_t kShoveLeft = 0x1000u | 0x4000u | 0x10000u;

// The racer's pad name (0x83E9ECB0), which the lobby's pad list keeps.
char* PadName() {
  static char name[kPadNameSize];
  return name;
}

// A word that is not zero, as the original tests a float's word.
bool WordSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// A racer message to the session: its user byte, its pad number, then its block (already in place); `kind` the
// original's sixth argument (4 or 2).
void SendRacerMessage(avatarInst_s* inst, uint8_t* data, uint32_t messageId, uint32_t kind, uint32_t size) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  data[0] = part->user;
  std::memcpy(data + 1, &part->padNumber, sizeof(uint32_t));
  live::liveSessionSendMessage(1u, 2u, 0xFFFFFFFFu, 1u, messageId, kind, data, size, 0u);
}

// The racer's tint taken off: blend 255, the white colour, no tint.
void ResetTint(avatarInst_s* inst) {
  inst->_draw.blend.r = 0xFF;
  inst->_draw.blend.g = 0xFF;
  inst->_draw.blend.b = 0xFF;
  std::memcpy(&inst->_draw.colour, &kWhite, sizeof(kWhite));
  inst->_draw.useOpaqueDithering = 0;
}

// The anim of `name` played with its anim events; whether it played.
uint32_t StartAnim(avatarInst_s* inst, const char* name) {
  char anim[kAidName];
  char events[kAidName];
  entityAvatarPinataCompetitor_meGetAnimAids(inst, name, anim, events);
  return entityAvatarPinataCompetitorPlayAnim(inst, anim, events);
}

// The "rest" anim set as the racer's default anim.
void PlayRest(avatarInst_s* inst) {
  char anim[kAidName];
  char events[kAidName];
  uint8_t aid[avatar::kAidSize];
  uint8_t eventsAid[avatar::kAidSize];
  entityAvatarPinataCompetitor_meGetAnimAids(inst, kNameRest, anim, events);
  asset::statsCommonGetStatsAidFromTag(anim, aid);
  asset::statsCommonGetStatsAidFromTag(events, eventsAid);
  avatar::avatarAnimSetAnimDefault(inst, aid, eventsAid);
}

// A random reaction from a name table, tried until one plays: the competitor's seed stepped (seed * 1664525 +
// 1013904223), its low 23 bits as a float in [1, 2), less 1, times the (negative) count, toward zero, read backwards.
void PlayRandomReaction(avatarInst_s* inst, const char* const* names, float count) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  uint32_t played = 0;
  do {
    part->seed = part->seed * 1664525u + 1013904223u;
    const float unit = std::bit_cast<float>((part->seed & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
    const int32_t index = fpu::ConvertToInt32TowardZero(static_cast<double>(unit * count));
    played = StartAnim(inst, names[-index]);
  } while (played == 0);
}

// The racer nearest in its target lane (its gap into `distance`): whether it is within the course's close range.
bool RacerCloseInTargetLane(avatarInst_s* inst, uint32_t target, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (scenecontrol::competitionRace2FindNearestRival(part->track, inst, target, distance) == nullptr) {
    return false;
  }
  return !(std::fabs(*distance) > CourseOf(part)->closeRange);
}

// meSetSlipState's body, which its callers inline: leaving drafting or boosting without a hop restarts the cooldown;
// none (with a hop or forced) clears the charge and its speed, and restores the speed factor; drafting starts the
// delay; boosting runs its callout; knocked starts the knock timer and the knocked anim. (The original then copies
// the blocks into a local it never reads.)
void ApplySlipState(avatarInst_s* inst, int32_t state, uint32_t force) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t current = part->slip.state;
  if (current > 0 && current <= 2 && part->lane.hop == 0) {
    part->slip.cooldown = CourseOf(part)->slipCooldown;
  }
  part->slip.state = state;
  switch (state) {
    case 0:
      if (part->lane.hop != 0 || force != 0) {
        part->slip.charge = 0.0f;
        part->slip.speed = 0.0f;
      }
      part->knock.speedFactor = 1.0f;
      break;
    case 1: {
      const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
      part->slip.cooldown = 0.0f;
      part->slip.delay = course->slipDelay;
      break;
    }
    case 2:
      PadCallout(inst, kCalloutBoost);
      break;
    case 3: {
      const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
      part->knock.timer = course->knockTime;
      part->knock.speedFactor = 1.0f;
      part->slip.charge = 0.0f;
      part->slip.speed = 0.0f;
      part->slip.cooldown = 0.0f;
      entityAvatarPinataCompetitorSetAnimState(inst, kCompetitorAnimKnocked, 0);
      PadCallout(inst, kCalloutKnocked);
      break;
    }
    default:
      break;
  }
}

// The lane state's straight case: the racer settles in its target lane, its lane change cleared; the hop too unless it
// hops and the caller does not keep it.
void Straighten(avatarInst_s* inst, uint32_t keep) {
  competitorLaneState_s& lane = CompetitorOf(inst)->lane;
  lane.lane = lane.targetLane;
  lane.share = 0.0f;
  lane.timer = 0.0f;
  lane.slow = 0.0f;
  lane.move = 0.0f;
  lane.stateTimer = 0.0f;
  if (lane.hop != 0 && keep == 0) {
    return;
  }
  lane.hopFall = 0.0f;
  lane.hop = 0;
  lane.hopRise = 0.0f;
  lane.hopSpeed = 0.0f;
  lane.hopShare = 0.0f;
}

// A lane change up (1) or down (2): past the outer lane it straightens instead (result 0). A change made while boosting
// is a hop. A racer close in the target lane makes it wind up a shove that way, or, when the caller keeps its hop,
// straighten (result 0).
uint32_t StartLaneChange(avatarInst_s* inst, int32_t state, uint32_t keep, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const uint32_t lane = part->lane.lane;
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const bool atEdge = state == 1 ? !(lane < course->rows - 1u) : lane == 0;
  if (atEdge) {
    entityAvatarPinataCompetitor_meSetLaneState(inst, 0u, keep, 0u, 0u);
    return 0;
  }
  part->lane.targetLane = state == 1 ? lane + 1u : lane - 1u;
  part->lane.share = 0.0f;
  part->lane.timer = course->laneTime;
  part->lane.stateTimer = 0.0f;
  if (part->lane.hop == 0 && keep == 0) {
    part->lane.hopFall = 0.0f;
    const uint32_t hop = part->slip.state == 2 ? 1u : 0u;
    part->lane.hop = hop;
    if (hop != 0) {
      part->lane.hopRise = course->hopRise;
      PadCallout(inst, kCalloutHop);
    } else {
      part->lane.hopRise = 0.0f;
    }
  }
  if (!RacerCloseInTargetLane(inst, part->lane.targetLane, distance)) {
    return 1;
  }
  if (keep == 0) {
    entityAvatarPinataCompetitor_meSetLaneState(inst, state == 1 ? 3u : 7u, 0u, 0u, 0u);
    return 1;
  }
  entityAvatarPinataCompetitor_meSetLaneState(inst, 0u, keep, 0u, 0u);
  return 0;
}

// The shove (4 up, 8 down): with a racer close in the target lane its timer starts and its electricity effect is made
// (once); else the racer takes the target lane and recovers.
void StartShove(avatarInst_s* inst, int32_t state, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const uint32_t target = part->lane.targetLane;
  if (RacerCloseInTargetLane(inst, target, distance)) {
    part->lane.stateTimer = CourseOf(part)->shoveTime;
    if (part->electricity != nullptr) {
      return;
    }
    void* memory = Allocate(sizeof(fx::effectElectricity));
    fx::effectElectricity* effect = memory != nullptr ? fx::effectElectricity__effectElectricity(static_cast<fx::effectElectricity*>(memory), inst->scene, inst, nullptr, part->emitterAids[0]) : nullptr;
    part->electricity = effect != nullptr ? &effect->base : nullptr;
    return;
  }
  part->lane.lane = target;
  entityAvatarPinataCompetitor_meSetLaneState(inst, state == 4 ? 5u : 9u, 0u, 0u, 0u);
}

// A lane state that only runs a timer from the course and a callout.
void StartTimedLaneState(avatarInst_s* inst, float time, int32_t callout) {
  CompetitorOf(inst)->lane.stateTimer = time;
  PadCallout(inst, callout);
}

// meSetLaneState's body: a new lane state unless it has it already or drives in mode 1 (unless forced); a shove's
// effect killed as it ends. In race state 1, unless quiet, a racing racer sends its 52 bytes of lane state (message
// 440). Returns 0 when it did not change, or straightened instead.
uint32_t SetLaneState(avatarInst_s* inst, uint32_t state, uint32_t keep, uint32_t force, uint32_t quiet) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  float distance = 0.0f;
  const int32_t current = part->lane.state;
  if (static_cast<int32_t>(state) == current && force == 0) {
    return 0;
  }
  if (part->drive.mode == 1 && force == 0) {
    return 0;
  }
  uint32_t result = 1;
  if (current == 4 || current == 8) {
    fx::effectBase* effect = part->electricity;
    if (effect != nullptr) {
      fx::effectMainKillEffect(effect);
      part->electricity = nullptr;
    }
  }
  part->lane.state = static_cast<int32_t>(state);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  switch (state) {
    case 0:
      Straighten(inst, keep);
      break;
    case 1:
    case 2:
      result = StartLaneChange(inst, static_cast<int32_t>(state), keep, &distance);
      break;
    case 3:
    case 7:
      StartTimedLaneState(inst, course->windUpTime, kCalloutShoveWindUp);
      break;
    case 4:
    case 8:
      StartShove(inst, static_cast<int32_t>(state), &distance);
      break;
    case 5:
    case 9:
      StartTimedLaneState(inst, course->recoverTime, kCalloutShoveRecover);
      break;
    case 6:
    case 10:
      StartTimedLaneState(inst, course->missTime, kCalloutShoveMiss);
      break;
    default:
      break;
  }
  if (part->state == 1 && quiet == 0 && IsRacing(part)) {
    uint8_t data[kBlockAt + sizeof(competitorLaneState_s)];
    std::memcpy(data + kBlockAt, &part->lane, sizeof(competitorLaneState_s));
    SendRacerMessage(inst, data, kMsgLaneState, 4u, static_cast<uint32_t>(sizeof(data)));
  }
  return result;
}

// The share of a timed lane state done (1 less the time left over the state's time) through the state's curve, as the
// lane share (negated for the downward states).
void TickLaneShare(avatarInst_s* inst, float time, const float* curve, int32_t downward) {
  competitorLaneState_s& lane = CompetitorOf(inst)->lane;
  const float done = 1.0f - lane.stateTimer / time;
  lane.move = done;
  const float share = CourseCurve(curve, done);
  lane.share = share;
  if (lane.state == downward) {
    lane.share = -share;
  }
}

// Slipstream state 0: the cooldown runs out, then the charge drains at the course's rate; drained, the boost emitter is
// released.
void TickSlipIdle(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (WordSet(part->slip.cooldown)) {
    TimerStep(inst, &part->slip.cooldown);
  }
  const float charge = part->slip.charge;
  if (!(charge > 0.0f) || !(part->slip.cooldown == 0.0f)) {
    return;
  }
  const float drained = charge - CourseOf(part)->slipChargeFall * inst->_timer.secs;
  part->slip.charge = drained;
  if (drained > 0.0f) {
    return;
  }
  ReleaseEmitter(inst, kSlotSlip);
  part->slip.charge = 0.0f;
  part->slip.speed = 0.0f;
}

// A knocked racer's wobble: its speed factor from the course's knock curve over the knock's progress, a red tint fading
// with it (its blend from 0.1 to 1 of the factor, as a byte), and a bounce (rot pitch and height) between the course's
// bounce start and end.
void TickKnockWobble(avatarInst_s* inst, ml::mlRot_s* rot) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float knock = part->knock.timer;
  const float progress = 1.0f - knock / course->knockTime;
  const float factor = CourseCurve(course->knockSpeedCurve, progress);
  part->knock.speedFactor = factor;
  uint32_t colour = kWhite;
  const float tint = ml::mlMap(factor, 0.0f, 1.0f, kTintLow, 1.0f);
  const uint8_t level = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(tint * kByteMax)));
  reinterpret_cast<uint8_t*>(&colour)[3] = level;
  // Retail quirk: a level of 0 keeps the white colour with blend 0; any other takes the colour with its last byte set.
  const uint32_t tinted = level != 0 ? colour : kWhite;
  inst->_draw.blend.b = level;
  inst->_draw.blend.g = level;
  inst->_draw.blend.r = level;
  std::memcpy(&inst->_draw.colour, &tinted, sizeof(tinted));
  inst->_draw.useOpaqueDithering = 1;
  const float end = course->knockBounceEnd;
  if (progress > end) {
    part->bounce = 0.0f;
    return;
  }
  const float start = course->knockBounceStart;
  float bounce = start > progress ? ml::mlMap(progress, 0.0f, start, 0.0f, 1.0f) : ml::mlMap(progress, start, end, 0.0f, 1.0f);
  rot->p = bounce * ml::kTwoPi;
  if (bounce > 0.5f) {
    bounce = 1.0f - bounce;
  }
  part->bounce = (bounce * 2.0f) * course->knockBounceHeight;
}

// Slipstream state 3: the knock timer runs out to a recovery (untinted, no bounce, slipstream state 0), else the racer
// wobbles; its rotation set either way.
void TickKnocked(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const bool timed = WordSet(part->knock.timer);
  ml::mlRot_s rot{};
  if (timed && TimerStep(inst, &part->knock.timer) == 0.0f) {
    part->bounce = 0.0f;
    part->knock.speedFactor = 1.0f;
    ResetTint(inst);
    if (part->slip.state != 0) {
      ApplySlipState(inst, 0, 0u);
    }
  } else {
    TickKnockWobble(inst, &rot);
  }
  avatar::avatarRotSetPYR(inst, &rot);
}

// Lane state 0: the pad's stick past 0.7 either way starts a lane change (unless knocked).
void TickLaneStick(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  pad::padInfo_s* pad = part->pad;
  if (pad == nullptr || part->slip.state == 3) {
    return;
  }
  const float stick = pad::padInfoGetLaneStick(pad);
  uint32_t state = 1;
  if (stick < kStickUp) {
    if (stick > kStickDown) {
      return;
    }
    state = 2;
  }
  SetLaneState(inst, state, 0u, 0u, 0u);
}

// Lane states 1 and 2: the change's timer runs out to straight; meanwhile its progress through the lane curve (the
// hop's own while hopping) is the lane share, and from half way the racer is in the target lane.
void TickLaneChange(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (WordSet(part->lane.timer)) {
    if (TimerStep(inst, &part->lane.timer) == 0.0f) {
      SetLaneState(inst, 0u, 0u, 0u, 0u);
      return;
    }
  }
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float done = 1.0f - part->lane.timer / course->laneTime;
  part->lane.move = done;
  const float* curve = part->lane.hop != 0 ? course->hopLaneCurve : course->laneCurve;
  const float share = CourseCurve(curve, done);
  const int32_t state = part->lane.state;
  part->lane.share = share;
  if (state == 2) {
    part->lane.share = -share;
  }
  if (!(part->lane.move < 0.5f)) {
    part->lane.lane = part->lane.targetLane;
  }
}

// Lane states 3 and 7: the wind up's timer runs out to the shove.
void TickShoveWindUp(avatarInst_s* inst, uint32_t state) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (WordSet(part->lane.stateTimer)) {
    if (TimerStep(inst, &part->lane.stateTimer) == 0.0f) {
      SetLaneState(inst, state == 3 ? 4u : 8u, 0u, 0u, 0u);
      return;
    }
  }
  TickLaneShare(inst, CourseOf(part)->windUpTime, CourseOf(part)->windUpCurve, 7);
}

// A shove that lands: the racer beside it pushed a lane on (when it cannot move, it is knocked), and this one takes its
// target lane and recovers. (The upward push of a timed out shove is inlined in the original, always a push up.)
void ShoveNeighbour(avatarInst_s* inst, avatarInst_s* other, bool upward, bool inlined) {
  uint32_t moved = 0;
  if (inlined) {
    moved = SetLaneState(other, 1u, 1u, 0u, 0u);
  } else {
    moved = entityAvatarPinataCompetitor_meSetLaneState(other, upward ? 1u : 2u, 1u, 0u, 0u);
  }
  if (moved == 0) {
    entityAvatarPinataCompetitor_meSetSlipState(other, 3u, 0u);
  }
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  part->lane.lane = part->lane.targetLane;
  entityAvatarPinataCompetitor_meSetLaneState(inst, upward ? 5u : 9u, 0u, 0u, 0u);
}

// The shove missed: the racer stays in its lane.
void ShoveMissed(avatarInst_s* inst, bool upward) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  part->lane.targetLane = part->lane.lane;
  entityAvatarPinataCompetitor_meSetLaneState(inst, upward ? 6u : 10u, 0u, 0u, 0u);
}

// Lane states 4 and 8: with no racer close beside it the shove lands on the one behind (or misses); with one, the
// shove's timer runs (its share through the shove curve) and then lands on it if it is behind, else misses.
void TickShove(avatarInst_s* inst, uint32_t state) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  Ptr<avatarInst_s> neighbour;
  uint32_t behind = 0;
  const bool upward = state == 4;
  if (entityAvatarPinataCompetitor_meGetNeighbour(inst, &neighbour, &behind) == 0) {
    if (behind != 0) {
      ShoveNeighbour(inst, neighbour, upward, false);
    } else {
      ShoveMissed(inst, upward);
    }
    return;
  }
  if (WordSet(part->lane.stateTimer)) {
    if (TimerStep(inst, &part->lane.stateTimer) == 0.0f) {
      if (behind == 0) {
        ShoveMissed(inst, part->lane.state == 4);
        return;
      }
      const bool up = part->lane.state == 4;
      ShoveNeighbour(inst, neighbour, up, up);
      return;
    }
  }
  TickLaneShare(inst, CourseOf(part)->shoveTime, CourseOf(part)->shoveCurve, 8);
}

// Lane states 5, 6, 9 and 10: their timer runs out to straight, else their share runs through their curve.
void TickTimedLaneState(avatarInst_s* inst, float time, const float* curve, int32_t downward) {
  if (avatar::avatarTimerCountDown(inst, &CompetitorOf(inst)->lane.stateTimer) != 0) {
    entityAvatarPinataCompetitor_meSetLaneState(inst, 0u, 0u, 0u, 0u);
    return;
  }
  TickLaneShare(inst, time, curve, downward);
}

// The hop's speed part from its share through the hop curve.
void SetHopSpeed(entityAvatarPinataCompetitorInst_s* part, const scenecontrol::competitionRace2Tuning_s* course, float share) {
  part->lane.hopShare = share;
  const float curve = CourseCurve(course->hopCurve, share);
  part->lane.hopSpeed = curve;
  part->lane.hopSpeed = (course->hopScale * course->baseSpeed) * curve;
}

// The hop: its rise, then its fall (each a timer), drive the hop's speed part through the hop curve; risen, effect slot
// 1 is killed and the fall starts, fallen, the hop ends. Without a hop, a lane change (or a missed shove) in progress
// slows the racer through the lane slow curve.
void TickHop(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (part->lane.hop != 0) {
    if (part->lane.hopRise > 0.0f) {
      if (avatar::avatarTimerCountDown(inst, &part->lane.hopRise) != 0) {
        entityAvatarPinataCompetitor_meKillEffect(inst, 1u);
        part->lane.hopFall = CourseOf(part)->hopFall;
        return;
      }
      const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
      SetHopSpeed(part, course, 1.0f - part->lane.hopRise / course->hopRise);
      return;
    }
    if (!(part->lane.hopFall > 0.0f)) {
      return;
    }
    if (avatar::avatarTimerCountDown(inst, &part->lane.hopFall) != 0) {
      part->lane.hopShare = 0.0f;
      part->lane.hop = 0;
      part->lane.hopSpeed = 0.0f;
      return;
    }
    const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
    SetHopSpeed(part, course, part->lane.hopFall * (1.0f / course->hopFall));
    return;
  }
  if (!(part->lane.move > 0.0f)) {
    return;
  }
  const int32_t state = part->lane.state;
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  float scale = 0.0f;
  if (state == 1 || state == 2) {
    scale = course->laneSlowScale;
  } else if (state == 6 || state == 10) {
    scale = course->shoveSlowScale;
  } else {
    return;
  }
  const float curve = CourseCurve(course->laneSlowCurve, part->lane.move);
  part->lane.slow = curve;
  const float slow = scale * course->baseSpeed;
  part->lane.slow = -(slow * curve);
}

// The race ticks of a racer in race states 1 and 2: by who drives it (1 a local pad, 2 a remote racer, 3 the AI, which
// waits in state 2), then its distance moved by its speed (the AI's at 0.9) and its anim paced by its speed against the
// course's top speed.
void TickRacing(avatarInst_s* inst, int32_t state) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t mode = part->mode;
  if (mode == 1) {
    entityAvatarPinataCompetitor_meTickLane(inst);
    entityAvatarPinataCompetitor_meTickSlip(inst);
    entityAvatarPinataCompetitor_meTickPadThrottle(inst);
    entityAvatarPinataCompetitor_meTickDrive(inst);
    entityAvatarPinataCompetitor_meTickShoveButtons(inst);
  } else if (mode == 2) {
    entityAvatarPinataCompetitor_meTickLane(inst);
    entityAvatarPinataCompetitor_meTickSlip(inst);
    entityAvatarPinataCompetitor_meTickDrive(inst);
  } else if (mode == 3 && state != 2) {
    entityAvatarPinataCompetitor_meTickAi(inst);
  }
  // meGetSpeed's second argument only reaches the spline's segment search, which does not read it.
  const float speed = entityAvatarPinataCompetitor_meGetSpeed(inst, 0u);
  const float move = speed + part->speedBonus * inst->_timer.secs;
  if (part->mode == 3) {
    part->distance += move * kAiPace;
  } else {
    part->distance += move;
  }
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float scale = course->baseSpeed;
  const float top = scale + course->coastScale * scale;
  float shown = move;
  if (move == -1.0f) {
    shown = entityAvatarPinataCompetitor_meGetSpeed(inst, 0u);
  }
  const double clamped = shown >= 0.0f ? static_cast<double>(shown) : static_cast<double>(0.0f);
  const float over = static_cast<float>(clamped - static_cast<double>(top));
  const double capped = over >= 0.0f ? static_cast<double>(top) : clamped;
  entityAvatarPinataCompetitor_meTickMoveAnim(inst, move, static_cast<float>(capped / static_cast<double>(top)));
}

// The racer placed on the track (its local position, copied out to `pos`); knocked, its anim and extent are updated and
// it is moved by its animated cylinder's offset. A local pad's racer keeps its pad's position, and the race's place
// follows it.
void PlaceOnTrack(avatarInst_s* inst, ml::mlVec* pos) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  ml::mlVec local;
  entityAvatarPinataCompetitor_meGetLocalPos(inst, &local, 0u);
  avatar::avatarPosSet(inst, &local);
  const int32_t slip = part->slip.state;
  const ml::mlVec place = local;
  *pos = local;
  if (slip == 3) {
    avatar::avatarAnimUpdateAnimation(inst);
    avatar::avatarMtxBuild(inst);
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, 0xFFFFFFFFu);
    float radius;
    ml::mlVec centre;
    avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(inst, &radius, &centre);
    const ml::mlVec delta = place - centre;
    centre = delta + place;
    avatar::avatarPosSet(inst, &centre);
  }
  if (part->mode == 1) {
    ml::mlVec* slot = pad::padGetRacePosition(static_cast<uint32_t>(part->padIndex));
    *slot = place;
  }
  scenecontrol::competitionRace2CompetitorTick(&part->race, &local);
}

// Every 0.05 seconds the host sends the racer's distance and lane share (message 444); a client keeps its distance as
// the last synced one.
void TickSync(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (!WordSet(part->syncTimer)) {
    return;
  }
  if (!(TimerStep(inst, &part->syncTimer) == 0.0f)) {
    return;
  }
  if (live::liveSessionInstIsHosting(1u) != 0) {
    uint8_t data[kBlockAt + 8];
    std::memcpy(data + kBlockAt, &part->distance, sizeof(float));
    std::memcpy(data + kBlockAt + 4, &part->lane.share, sizeof(float));
    SendRacerMessage(inst, data, kMsgSync, 2u, static_cast<uint32_t>(sizeof(data)));
  } else {
    part->syncedDistance = part->distance;
  }
  part->syncTimer = kSyncInterval;
}

}  // namespace

// entityAvatarPinataContractNetSyncSendCollect(inst): the contract's game id sent to every member of the session
// (message 209).
void entityAvatarPinataContractNetSyncSendCollect(avatarInst_s* inst) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1u));
  net::netPackCommonAvatarTo(buffer, &inst->objectInstance._id.complete, 0u, 1u);
  contract::SendToSessionMembers(kMsgContractCollect, buffer, contract::kGameIdBits);
  platform::online::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82327A20, entityAvatarPinataContractNetSyncSendCollect);

// entityAvatarPinataCompetitor_meKillEffect(inst, slot) (name proposed): slot 0 kills the electricity (or cheer)
// effect, the others release their emitter.
void entityAvatarPinataCompetitor_meKillEffect(avatarInst_s* inst, uint32_t slot) {
  if (slot == 0) {
    entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
    fx::effectBase* effect = part->electricity;
    if (effect == nullptr) {
      return;
    }
    fx::effectMainKillEffect(effect);
    part->electricity = nullptr;
    return;
  }
  ReleaseEmitter(inst, slot);
}
DETIP_NATIVE(sub_82326C60, entityAvatarPinataCompetitor_meKillEffect);

// entityAvatarPinataCompetitor_meCheer(inst) (name proposed): the "cheer1" anim and the cheer emitter.
void entityAvatarPinataCompetitor_meCheer(avatarInst_s* inst) {
  StartAnim(inst, kNameCheer1);
  InsertEmitter(inst, kSlotCheer, 0);
}
DETIP_NATIVE(sub_82327258, entityAvatarPinataCompetitor_meCheer);

// entityAvatarPinataCompetitor_meDisappoint(inst) (name proposed): the "disappoint1" anim and both disappointment
// emitters (locators 7 and 6).
void entityAvatarPinataCompetitor_meDisappoint(avatarInst_s* inst) {
  StartAnim(inst, kNameDisappoint1);
  InsertEmitter(inst, kSlotDisappointA, 7);
  InsertEmitter(inst, kSlotDisappointB, 6);
}
DETIP_NATIVE(sub_823272D8, entityAvatarPinataCompetitor_meDisappoint);

// entityAvatarPinataCompetitor_meResetReactions(inst) (name proposed): the reaction emitters released, the race state
// reset with the course's finish time, every effect slot killed and the pad let go.
void entityAvatarPinataCompetitor_meResetReactions(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  ReleaseEmitter(inst, kSlotDisappointA);
  ReleaseEmitter(inst, kSlotDisappointB);
  ReleaseEmitter(inst, kSlotCheer);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  part->state = kStateReset;
  part->drive.finishTimer = course->topSpeed;
  part->drive.progress = 0.0f;
  for (uint32_t slot = 0; slot < kEffectSlots; ++slot) {
    entityAvatarPinataCompetitor_meKillEffect(inst, slot);
  }
  entityAvatarPinataCompetitor_meReleasePad(inst);
}
DETIP_NATIVE(sub_82327380, entityAvatarPinataCompetitor_meResetReactions);

// entityAvatarPinataCompetitor_mePlayRandomCheer(inst) (name proposed): one of the eight cheers.
void entityAvatarPinataCompetitor_mePlayRandomCheer(avatarInst_s* inst) {
  PlayRandomReaction(inst, kCheerNames, kCheerCount);
}
DETIP_NATIVE(sub_823270D8, entityAvatarPinataCompetitor_mePlayRandomCheer);

// entityAvatarPinataCompetitor_mePlayRandomDisappointment(inst) (name proposed): one of the three disappointments.
void entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatarInst_s* inst) {
  PlayRandomReaction(inst, kDisappointNames, kDisappointCount);
}
DETIP_NATIVE(sub_82327198, entityAvatarPinataCompetitor_mePlayRandomDisappointment);

// entityAvatarPinataCompetitor_meSetRank(inst, rank) (name proposed): the rank kept and its icon (first to fifth) shown
// over the competitor. Retail quirk: a rank past five shows whatever image the frame held; natively an empty one.
void entityAvatarPinataCompetitor_meSetRank(avatarInst_s* inst, uint32_t rank) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  uint8_t image[kRankImageSize] = {};
  part->rank = rank;
  if (rank <= 4) {
    ui::uiGameGetImageFromTag(kRankTags[rank], image);
  }
  pinatajuice::pinatajuiceFloatIconsSetIcon(&part->icons, kIconRank, image);
}
DETIP_NATIVE(sub_82327980, entityAvatarPinataCompetitor_meSetRank);

// entityAvatarPinataCompetitor_meTickCheerAtTarget(inst) (name proposed): at the end of each anim cycle a competitor
// within 200 of the avatar it cheers at plays "cheer".
void entityAvatarPinataCompetitor_meTickCheerAtTarget(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (part->rival == nullptr) {
    return;
  }
  if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, kCycleEnd) == 0) {
    return;
  }
  ml::mlVec own;
  ml::mlVec target;
  avatar::avatarPosGet(inst, &own);
  avatar::avatarPosGet(part->rival, &target);
  const float sum = DistanceSq(own, target);
  const float distance = std::sqrt(sum);
  if (distance > kCheerRange) {
    return;
  }
  StartAnim(inst, kNameCheer);
}
DETIP_NATIVE(sub_82327000, entityAvatarPinataCompetitor_meTickCheerAtTarget);

// entityAvatarPinataCompetitor_meSetMode(inst, mode) (name proposed): a new mode; racing (1) sets the pad up, names it
// "Racer Pad <n>" and adds it to the lobby's multiplayer pads; finished (3) lets the pad go.
void entityAvatarPinataCompetitor_meSetMode(avatarInst_s* inst, uint32_t mode) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  scene::sceneMultiplayerWorkspace_s* pads = support::supportPinataCompetitionGetLobbyPads();
  if (part->mode == static_cast<int32_t>(mode)) {
    return;
  }
  part->mode = static_cast<int32_t>(mode);
  if (mode == 3) {
    entityAvatarPinataCompetitor_meReleasePad(inst);
    return;
  }
  if (mode != 1) {
    return;
  }
  pad::padInfoInit(&part->pad, kPadKind, kPadFlags);
  pad::padInfoSetPort(part->pad, static_cast<uint32_t>(part->padIndex));
  libcmt::sprintf_s(PadName(), kPadNameSize, kPadNameFormat, part->padNumber);
  if (pads == nullptr) {
    return;
  }
  scene::sceneMultiplayerAddPad(pads, part->pad, PadName());
}
DETIP_NATIVE(sub_82323B50, entityAvatarPinataCompetitor_meSetMode);

// entityAvatarPinataCompetitor_meGetSpeed(inst, leftover) (name proposed): the sum of its speed parts times its speed
// factor, scaled by the course's speed curve at its progress once it has finished; never below 0. The original hands
// its r4 on to the curve's segment search, which does not read it; natively the curve does not take it.
float entityAvatarPinataCompetitor_meGetSpeed(avatarInst_s* inst, [[maybe_unused]] uint32_t leftover) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const float parts = ((((part->drive.coastSpeed + part->drive.padThrottle) + part->drive.speed) + part->slip.speed) + part->lane.hopSpeed) + part->lane.slow;
  float speed = parts * part->knock.speedFactor;
  const float current = part->drive.progress;
  if (current > 0.0f) {
    const float curve = CourseCurve(CourseOf(part)->speedCurve, current);
    speed *= curve;
  }
  return std::max(speed, 0.0f);
}
DETIP_NATIVE(sub_82326BC0, entityAvatarPinataCompetitor_meGetSpeed);

// entityAvatarPinataCompetitor_meGetNeighbour(inst, neighbour, behind) (name proposed): the nearest racer in its target
// lane (into *neighbour, null for none); whether it is within the course's close range (*behind set when it is behind
// it, else cleared).
uint32_t entityAvatarPinataCompetitor_meGetNeighbour(avatarInst_s* inst, Ptr<avatarInst_s>* neighbour, uint32_t* behind) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  float distance = 0.0f;
  avatarInst_s* found = scenecontrol::competitionRace2FindNearestRival(part->track, inst, part->lane.targetLane, &distance);
  if (behind != nullptr) {
    *behind = 0;
  }
  if (found == nullptr) {
    if (neighbour != nullptr) {
      *neighbour = nullptr;
    }
    return 0;
  }
  if (neighbour != nullptr) {
    *neighbour = found;
  }
  const float gap = distance;
  if (std::fabs(gap) > CourseOf(part)->closeRange) {
    return 0;
  }
  if (behind != nullptr) {
    *behind = gap < 0.0f ? 1u : 0u;
  }
  return 1;
}
DETIP_NATIVE(sub_82324190, entityAvatarPinataCompetitor_meGetNeighbour);

// entityAvatarPinataCompetitor_meSetDriveMode(inst, mode, force) (name proposed): a new drive mode (or the same one
// forced): leaving mode 2 takes the course's boost, mode 1 clears its speed parts and boost, mode 2 its boost. (The
// original then copies its drive state into a local it never reads.)
void entityAvatarPinataCompetitor_meSetDriveMode(avatarInst_s* inst, uint32_t mode, uint32_t force) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t current = part->drive.mode;
  if (static_cast<int32_t>(mode) == current && force == 0) {
    return;
  }
  if (current == 2) {
    part->drive.boost = CourseOf(part)->boost;
  }
  part->drive.mode = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) == 1) {
    part->drive.speed = 0.0f;
    part->drive.share = 0.0f;
    part->drive.coastSpeed = 0.0f;
    part->drive.coast = 0.0f;
    part->drive.unknown_B38 = 0.0f;
    part->drive.groundTimer = 0.0f;
    part->drive.groundCurve = 0.0f;
    part->drive.onGround = 0.0f;
    part->drive.boost = 0.0f;
  } else if (static_cast<int32_t>(mode) == 2) {
    part->drive.boost = 0.0f;
  }
}
DETIP_NATIVE(sub_823269D8, entityAvatarPinataCompetitor_meSetDriveMode);

// entityAvatarPinataCompetitor_meGetLocalPos(inst, pos, noOffset) (name proposed): where the racer is on the track: x
// across the lanes (its lane, and its move toward the target lane while it changes lanes), y its height on the track,
// z along it (its distance, plus its offset unless asked not to).
void entityAvatarPinataCompetitor_meGetLocalPos(avatarInst_s* inst, ml::mlVec* pos, uint32_t noOffset) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::entitySceneControlPinataCompetitionRace2Inst_s* track = RaceOf(part);
  const float laneWidth = track->scale * 2.0f;
  const float height = track->mapScale;
  float z = part->distance * laneWidth;
  if (noOffset == 0) {
    z += part->lift / laneWidth;
  }
  const float laneStep = height * 2.0f;
  const uint32_t lane = part->lane.lane;
  const float laneIndex = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(lane))));
  float x = height + laneIndex * laneStep;
  if (part->lane.move > 0.0f) {
    const float share = part->lane.share;
    float shift = 0.0f;
    if (lane == part->lane.targetLane && part->lane.state != 6 && part->lane.state != 10) {
      shift = share < 0.0f ? -(laneStep * (-1.0f - share)) : -(laneStep * (1.0f - share));
    } else {
      shift = laneStep * share;
    }
    x += shift;
  }
  const float heightB = part->bounce;
  const float heightA = part->travel;
  const float lift = part->drive.groundCurve;
  *pos = {x, height * 4.0f * heightB + height * 0.5f + heightA + lift, z};
}
DETIP_NATIVE(sub_82326AB0, entityAvatarPinataCompetitor_meGetLocalPos);

// entityAvatarPinataCompetitor_meTakePlace(inst, time, place) (name proposed; the race tick and the net sync handler
// call it): callout 126 on its pad; a racer without a place yet takes it and its time (the race part's +0x28 and +0x38,
// which the race module names its laps and tag), its lap marker's hide count is lowered, and the host tells the
// session (message 445: its pad number, the time and the place).
void entityAvatarPinataCompetitor_meTakePlace(avatarInst_s* inst, uint32_t effect, uint32_t how) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  PadCallout(inst, kCalloutPlace);
  scenecontrol::competitionRace2Competitor_s* placed = &part->race;
  if (placed->laps != 0) {
    return;
  }
  placed->tag = static_cast<int32_t>(effect);
  placed->laps = static_cast<int32_t>(how);
  scenecontrol::competitionRace2CompetitorShowLaps(placed);
  avatarInst_s* marker = placed->lapMarker;
  const int32_t left = marker->_draw.hide;
  if (left > 0) {
    marker->_draw.hide = left - 1;
  }
  if (live::liveSessionInstIsHosting(kHostSession) == 0) {
    return;
  }
  uint32_t data[3];
  data[0] = CompetitorOf(placed->avatar)->padNumber;
  data[1] = effect;
  data[2] = how;
  live::liveSessionSendMessage(1u, 2u, 0xFFFFFFFFu, 1u, kMsgPlace, 4u, data, static_cast<uint32_t>(sizeof(data)), 0u);
}
DETIP_NATIVE(sub_82327730, entityAvatarPinataCompetitor_meTakePlace);

// entityAvatarPinataCompetitor_meTickPadThrottle(inst) (name proposed): the pad's throttle (its stick pulled back past
// 0.4, times -1/6) approached at 0.2 a step down and 0.15 up, snapped to within 0.22 a step; every fifth tick a changed
// throttle is sent to the session (message 443).
void entityAvatarPinataCompetitor_meTickPadThrottle(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  pad::padInfo_s* pad = part->pad;
  const float step = inst->_timer.secs;
  float target = 0.0f;
  if (pad != nullptr) {
    const float stick = pad::padInfoGetThrottleStick(pad);
    if (stick < 0.0f) {
      if (!(std::fabs(stick) - kThrottleDeadZone < 0.0f)) {
        target = std::fabs(stick) - kThrottleDeadZone;
      }
      target *= kThrottleScale;
    }
  }
  const float throttle = part->drive.padThrottle;
  if (target < throttle) {
    part->drive.padThrottle = throttle - step * kThrottleFall;
  } else if (target > throttle) {
    part->drive.padThrottle = throttle + step * kThrottleRise;
  }
  const float current = part->drive.padThrottle;
  const float snap = step * kThrottleSnap;
  if (!(current < target - snap) && !(current > snap + target)) {
    part->drive.padThrottle = target;
  }
  ++part->drive.throttleTicks;
  if (part->drive.throttleTicks <= 4) {
    return;
  }
  const float send = part->drive.padThrottle;
  if (part->drive.sentThrottle == send) {
    return;
  }
  part->drive.sentThrottle = send;
  part->drive.throttleTicks = 0;
  uint8_t data[kBlockAt + 4];
  std::memcpy(data + kBlockAt, &send, sizeof(send));
  SendRacerMessage(inst, data, kMsgThrottle, 4u, static_cast<uint32_t>(sizeof(data)));
}
DETIP_NATIVE(sub_82325780, entityAvatarPinataCompetitor_meTickPadThrottle);

// entityAvatarPinataCompetitor_meTickShoveButtons(inst) (name proposed): unless knocked, a shoulder or side button asks
// the race for a shove (one way or the other), and a granted one runs callout 124 on the racer's pad.
void entityAvatarPinataCompetitor_meTickShoveButtons(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  pad::padInfo_s* pad = part->pad;
  if (pad == nullptr || part->slip.state == 3) {
    return;
  }
  const uint32_t buttons = pad::padInfoGetButtons(pad);
  uint32_t side = 0;
  if ((buttons & kShoveRight) != 0) {
    side = 1;
  } else if ((buttons & kShoveLeft) == 0) {
    return;
  }
  if (scenecontrol::competitionRace2CompetitorDrop(&part->race, side, 1u) == 0) {
    return;
  }
  PadCallout(inst, kCalloutShoveButton);
}
DETIP_NATIVE(sub_823266C8, entityAvatarPinataCompetitor_meTickShoveButtons);

// entityAvatarPinataCompetitor_meTickDriveMode(inst) (name proposed): the drive speed from the course; on a cell of the
// track marked with its rank (away from the ends) the racer drives in mode 2 with no boost, elsewhere in mode 0 (mode
// 2 left with the course's boost). Mode 1 (the start) is left alone.
void entityAvatarPinataCompetitor_meTickDriveMode(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  uint32_t cell = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(part->distance)));
  const uint32_t lane = part->lane.lane;
  part->drive.speed = course->baseSpeed;
  cell = WrapCell(course, cell);
  const int32_t mode = part->drive.mode;
  if (mode == 1) {
    return;
  }
  bool onRankCells = false;
  if (static_cast<int32_t>(GridCell(part, lane, cell)) == static_cast<int32_t>(part->rank)) {
    const float margin = course->runUp;
    const float at = static_cast<float>(cell);
    const float end = static_cast<float>(course->cellsPerLap) - margin;
    onRankCells = at < end && at > margin;
  }
  if (onRankCells) {
    if (mode == 2) {
      return;
    }
    part->drive.mode = 2;
    part->drive.boost = 0.0f;
  } else {
    if (mode == 0) {
      return;
    }
    if (mode == 2) {
      part->drive.boost = course->boost;
    }
    part->drive.mode = 0;
  }
}
DETIP_NATIVE(sub_82326888, entityAvatarPinataCompetitor_meTickDriveMode);

// entityAvatarPinataCompetitor_meTickDrive(inst) (name proposed): the drive mode ticked, then its speed parts: in mode 0
// the boost runs out and the coast eases off; in mode 1 the start's run up drives it along the course's drive curve (to
// mode 0 once past); in mode 2 the coast builds (unless the course limits it to plain driving) and its icons stay on
// top. The coast speed follows the coast curve (held at half in a multiplayer race), and the finish timer counts down
// to the "rest" anim.
void entityAvatarPinataCompetitor_meTickDrive(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  entityAvatarPinataCompetitor_meTickDriveMode(inst);
  const int32_t mode = part->drive.mode;
  if (mode == 0) {
    if (WordSet(part->drive.boost)) {
      TimerStep(inst, &part->drive.boost);
    }
    const float coast = part->drive.coast;
    if (coast > 0.0f && part->drive.boost == 0.0f) {
      const float eased = coast - CourseOf(part)->coastFall * inst->_timer.secs;
      part->drive.coast = eased;
      if (eased < 0.0f) {
        part->drive.coast = 0.0f;
      }
    }
  } else if (mode == 1) {
    const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
    const float distance = part->distance;
    const float runUp = course->runUp;
    if (!(distance < runUp)) {
      part->drive.mode = 0;
    } else {
      const float share = distance * (1.0f / runUp);
      part->drive.share = share;
      const float curve = CourseCurve(course->driveCurve, share);
      part->drive.speed = curve;
      part->drive.padThrottle = 0.0f;
      part->drive.speed = course->baseSpeed * curve;
    }
  } else if (mode == 2) {
    const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
    const int32_t slip = part->slip.state;
    if (course->coastAlways == 0 || (slip != 1 && slip != 2)) {
      const float coast = part->drive.coast + course->coastRise * inst->_timer.secs;
      part->drive.coast = coast;
      if (coast > 1.0f) {
        part->drive.coast = 1.0f;
      }
      // Retail quirk: the float icons' highest priority is raised to 16, then to 15 when below it (never, after that).
      int32_t& layer = part->icons.highestPriority;
      layer = std::max(layer, 16);
      layer = std::max(layer, 15);
    }
  }
  if (support::supportPinataCompetitionGetWorkspace()->multiplayer != 0) {
    part->drive.coast = 0.5f;
  }
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float coastCurve = CourseCurve(course->coastCurve, part->drive.coast);
  part->drive.coastSpeed = coastCurve;
  part->drive.coastSpeed = (course->coastScale * course->baseSpeed) * coastCurve;
  if (!(part->drive.finishTimer > 0.0f)) {
    return;
  }
  if (WordSet(part->drive.finishTimer) && TimerStep(inst, &part->drive.finishTimer) == 0.0f) {
    ReleaseEmitter(inst, kSlotDisappointA);
    ReleaseEmitter(inst, kSlotDisappointB);
    ReleaseEmitter(inst, kSlotCheer);
    part->state = kStateResting;
    PlayRest(inst);
    return;
  }
  part->drive.progress = 1.0f - part->drive.finishTimer / CourseOf(part)->topSpeed;
}
DETIP_NATIVE(sub_823263C8, entityAvatarPinataCompetitor_meTickDrive);

// entityAvatarPinataCompetitor_meSetSlipState(inst, state, force) (name proposed): a new slipstream state unless it has
// it already (or forced).
void entityAvatarPinataCompetitor_meSetSlipState(avatarInst_s* inst, uint32_t state, uint32_t force) {
  if (CompetitorOf(inst)->slip.state == static_cast<int32_t>(state) && force == 0) {
    return;
  }
  ApplySlipState(inst, static_cast<int32_t>(state), force);
}
DETIP_NATIVE(sub_823261A0, entityAvatarPinataCompetitor_meSetSlipState);

// entityAvatarPinataCompetitor_meKnock(inst) (name proposed): the racer knocked (slipstream state 3) unless it is.
void entityAvatarPinataCompetitor_meKnock(avatarInst_s* inst) {
  if (CompetitorOf(inst)->slip.state == 3) {
    return;
  }
  ApplySlipState(inst, 3, 0u);
}
DETIP_NATIVE(sub_82327828, entityAvatarPinataCompetitor_meKnock);

// entityAvatarPinataCompetitor_meTickDrafting(inst) (name proposed): drafting or boosting, the charge builds (to 1) and
// the delay runs out; then, still within the course's slipstream range of the racer it drafts, the boost emitter
// starts and it boosts. The original reads the drafted racer at guest address 0 on when there is none.
void entityAvatarPinataCompetitor_meTickDrafting(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float charge = part->slip.charge;
  const float step = inst->_timer.secs;
  avatarInst_s* target = part->slip.target;
  const float distance = part->distance;
  const float charged = charge + course->slipChargeRise * step;
  const float gap = CompetitorOf(target)->distance - distance;
  part->slip.charge = charged;
  if (charged > 1.0f) {
    part->slip.charge = 1.0f;
  }
  if (WordSet(part->slip.delay)) {
    TimerStep(inst, &part->slip.delay);
  }
  if (!(part->slip.delay == 0.0f)) {
    return;
  }
  if (gap > CourseOf(part)->slipRange) {
    return;
  }
  InsertEmitter(inst, kSlotSlip, 0);
  if (part->slip.state == 2) {
    return;
  }
  ApplySlipState(inst, 2, 0u);
}
DETIP_NATIVE(sub_82325FD8, entityAvatarPinataCompetitor_meTickDrafting);

// entityAvatarPinataCompetitor_meTickRacerAhead(inst) (name proposed): unless knocked, the racer ahead in its lane:
// within the close range it knocks this one (callout 121 on the other); further on it is drafted; with none the
// slipstream ends.
void entityAvatarPinataCompetitor_meTickRacerAhead(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  float distance = kFar;
  const int32_t state = part->slip.state;
  if (state == 3) {
    return;
  }
  avatarInst_s* ahead = scenecontrol::competitionRace2FindRacerAhead(part->track, inst, &distance);
  if (ahead == nullptr) {
    if (state != 0) {
      ApplySlipState(inst, 0, 0u);
    }
    return;
  }
  if (distance > CourseOf(part)->closeRange) {
    part->slip.target = ahead;
    if (state != 2 && state != 1) {
      ApplySlipState(inst, 1, 0u);
    }
    return;
  }
  ApplySlipState(inst, 3, 0u);
  PadCallout(ahead, kCalloutKnock);
}
DETIP_NATIVE(sub_82325C88, entityAvatarPinataCompetitor_meTickRacerAhead);

// entityAvatarPinataCompetitor_meTickSlip(inst) (name proposed): the racer ahead checked, the slipstream state ticked,
// then (with charge or drafting, and not knocked) the slipstream speed from the course's slipstream curve.
void entityAvatarPinataCompetitor_meTickSlip(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  entityAvatarPinataCompetitor_meTickRacerAhead(inst);
  switch (part->slip.state) {
    case 0:
      TickSlipIdle(inst);
      break;
    case 1:
    case 2:
      entityAvatarPinataCompetitor_meTickDrafting(inst);
      break;
    case 3:
      TickKnocked(inst);
      break;
    default:
      break;
  }
  if (part->slip.charge == 0.0f && part->slip.state != 1) {
    return;
  }
  if (part->slip.state == 3) {
    return;
  }
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float curve = CourseCurve(course->slipCurve, part->slip.charge);
  part->slip.speed = curve;
  part->slip.speed = (course->slipScale * course->baseSpeed) * curve;
}
DETIP_NATIVE(sub_823258D8, entityAvatarPinataCompetitor_meTickSlip);

// entityAvatarPinataCompetitor_meSetLaneState(inst, state, keep, force, quiet) (name proposed): see SetLaneState.
uint32_t entityAvatarPinataCompetitor_meSetLaneState(avatarInst_s* inst, uint32_t state, uint32_t keep, uint32_t force, uint32_t quiet) {
  return SetLaneState(inst, state, keep, force, quiet);
}
DETIP_NATIVE(sub_823251C0, entityAvatarPinataCompetitor_meSetLaneState);

// entityAvatarPinataCompetitor_meTickAi(inst) (name proposed): outside a multiplayer race the AI's lane choice is taken;
// then the lane, slipstream and drive ticks.
void entityAvatarPinataCompetitor_meTickAi(avatarInst_s* inst) {
  if (support::supportPinataCompetitionGetWorkspace()->multiplayer == 0) {
    const int32_t wanted = entityAvatarPinataCompetitor_meChooseAiLane(inst);
    if (wanted != 0) {
      SetLaneState(inst, static_cast<uint32_t>(wanted), 0u, 0u, 0u);
    }
  }
  entityAvatarPinataCompetitor_meTickLane(inst);
  entityAvatarPinataCompetitor_meTickSlip(inst);
  entityAvatarPinataCompetitor_meTickDrive(inst);
}
DETIP_NATIVE(sub_82323C08, entityAvatarPinataCompetitor_meTickAi);

// entityAvatarPinataCompetitor_meTickLane(inst) (name proposed): the racer's lane state ticked (the stick, lane changes,
// shoves and their timers), then its hop or its lane change slowdown.
void entityAvatarPinataCompetitor_meTickLane(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const uint32_t state = static_cast<uint32_t>(part->lane.state);
  switch (state) {
    case 0:
      TickLaneStick(inst);
      break;
    case 1:
    case 2:
      TickLaneChange(inst);
      break;
    case 3:
    case 7:
      TickShoveWindUp(inst, state);
      break;
    case 4:
    case 8:
      TickShove(inst, state);
      break;
    case 5:
    case 9:
      TickTimedLaneState(inst, course->recoverTime, course->recoverCurve, 9);
      break;
    case 6:
    case 10:
      TickTimedLaneState(inst, course->missTime, course->missCurve, 10);
      break;
    default:
      break;
  }
  TickHop(inst);
}
DETIP_NATIVE(sub_82324258, entityAvatarPinataCompetitor_meTickLane);

// entityAvatarPinataCompetitor_meTickRace(inst, pos) (name proposed): in race states 1 and 2 the racer drives; except
// in states 4 to 6 it is placed on the track (into `pos`); then the host's sync.
void entityAvatarPinataCompetitor_meTickRace(avatarInst_s* inst, ml::mlVec* pos) {
  const int32_t state = CompetitorOf(inst)->state;
  const uint32_t phase = static_cast<uint32_t>(state) - 1u;
  if (phase > 5 || phase <= 2) {
    if (phase <= 1) {
      TickRacing(inst, state);
    }
    PlaceOnTrack(inst, pos);
  }
  TickSync(inst);
}
DETIP_NATIVE(sub_82326CD8, entityAvatarPinataCompetitor_meTickRace);

// entityAvatarPinataCompetitor_meSetState(inst, state) (name proposed): the reaction emitters released, then the race
// state: 0 and 3 rest; 1 ready (finish timer and progress cleared, sync soon); 2 finished (the finish timer from the
// course, every effect killed, the pad let go); 4 to 6 the end of the race (cheer, a random disappointment or a
// disappointment, the lap marker hidden once more, the tint taken off); 7, 9, 10 and 11 a random cheer, a random
// disappointment, a cheer and a disappointment.
void entityAvatarPinataCompetitor_meSetState(avatarInst_s* inst, uint32_t state) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  ReleaseEmitter(inst, kSlotDisappointA);
  ReleaseEmitter(inst, kSlotDisappointB);
  ReleaseEmitter(inst, kSlotCheer);
  part->state = static_cast<int32_t>(state);
  auto killEffects = [inst] {
    for (uint32_t slot = 0; slot < kEffectSlots; ++slot) {
      entityAvatarPinataCompetitor_meKillEffect(inst, slot);
    }
  };
  auto endOfRace = [inst, part](void (*reaction)(avatarInst_s*)) {
    reaction(inst);
    avatarInst_s* marker = part->race.lapMarker;
    if (marker != nullptr) {
      const int32_t count = marker->_draw.hide;
      if (!(count > 0)) {
        marker->_draw.hide = count + 1;  // Retail quirk: raised only while it is 0 or less
      }
    }
    ResetTint(inst);
  };
  switch (state) {
    case 0:
    case 3:
      PlayRest(inst);
      break;
    case 1:
      part->drive.finishTimer = 0.0f;
      part->drive.progress = 0.0f;
      part->syncTimer = kSyncInterval;
      break;
    case 2: {
      const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
      part->drive.finishTimer = course->topSpeed;
      part->drive.progress = 0.0f;
      killEffects();
      entityAvatarPinataCompetitor_meReleasePad(inst);
      break;
    }
    case 4:
      killEffects();
      endOfRace(entityAvatarPinataCompetitor_meCheer);
      break;
    case 5:
      killEffects();
      endOfRace(entityAvatarPinataCompetitor_mePlayRandomDisappointment);
      break;
    case 6:
      killEffects();
      endOfRace(entityAvatarPinataCompetitor_meDisappoint);
      break;
    case 7:
      entityAvatarPinataCompetitor_mePlayRandomCheer(inst);
      break;
    case 9:
      entityAvatarPinataCompetitor_mePlayRandomDisappointment(inst);
      break;
    case 10:
      entityAvatarPinataCompetitor_meCheer(inst);
      break;
    case 11:
      entityAvatarPinataCompetitor_meDisappoint(inst);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82327438, entityAvatarPinataCompetitor_meSetState);

}  // namespace detip::native::entity
