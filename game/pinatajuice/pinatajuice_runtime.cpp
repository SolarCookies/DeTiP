// pinatajuice_runtime, native: what a pinata kind can do, found from the animations its stats have: the "has" flags
// (fly, swim, dig, fight and the rest), whether it can fight, and the distances its jump animations move.

#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/stats/stats.h"
#include "core/native.h"

namespace detip::native::pinatajuice {

namespace {

// The animation asset names: "aid_anim_pinata_actor_%s_%s_%s" of the kind's name, "%s" and the animation.
constexpr char kAnimFormat[] = "aid_anim_pinata_actor_%s_%s_%s";                   // 0x82137D98
constexpr char kEventsFormat[] = "aid_animevents_pinata_actor_%s_%s_%s";           // 0x8213BC04
constexpr char kFightHoverFormat[] = "aid_anim_pinata_actor_%s_%s_fight_hover";    // 0x8213BBAC
constexpr char kPercentS[] = "%s";                                                 // 0x8212E204
constexpr char kUnknownName[] = "Unknown";                                         // 0x8213F5FC, the name of class 46

constexpr char kAnimFly[] = "fly";                  // 0x8212CB34
constexpr char kAnimWalk[] = "walk";                // 0x82123BB4
constexpr char kAnimSwimFast[] = "swimfast";        // 0x8212CB38
constexpr char kAnimStand[] = "stand1";             // 0x8212D958
constexpr char kAnimClimb[] = "climb";              // 0x8212F580
constexpr char kAnimEat[] = "eat";                  // 0x8213BB98
constexpr char kAnimEatOther[] = "eat1";            // 0x8213BB9C
constexpr char kAnimSleep[] = "sleep";              // 0x8213BBA4
constexpr char kAnimRest[] = "rest1";               // 0x8212CAFC
constexpr char kAnimCollect[] = "collect";          // 0x8213BBD4
constexpr char kAnimFightStand[] = "fight_stand";   // 0x8213BBDC
constexpr char kAnimFightHover[] = "fight_hover";   // 0x8213BBE8
constexpr char kAnimFightAttack[] = "fight_attack";  // 0x8213BBF4
constexpr char kAnimRun[] = "run";                  // 0x82123BBC
constexpr char kAnimRunOutOf[] = "runoutof";        // 0x8213BC2C

// The has flags (pinatajuiceRuntime_s.hasFlagsTo).
constexpr uint32_t kHasFight = 1;
constexpr uint32_t kHasFly = 2;
constexpr uint32_t kHasEat = 4;
constexpr uint32_t kHasSleep = 8;
constexpr uint32_t kHasRest = 16;
constexpr uint32_t kHasWalk = 32;
constexpr uint32_t kHasStand = 64;
constexpr uint32_t kHasCollect = 128;
constexpr uint32_t kHasSwimFast = 512;
constexpr uint32_t kHasFightHover = 1024;
constexpr uint32_t kHasClimb = 2048;

constexpr int32_t kClimbKindNone = 3;     // a stats climb kind that has no climb
constexpr int32_t kTagNoFightHover = 42;  // the juice tag that never hovers to fight
constexpr int32_t kFightTagNone = 1;

constexpr float kNoEvent = -1.0f;  // 0x820F5ABC

// Whether the kind has the animation: its name printed with format and its aid looked up.
bool HasAnim(const stats::statsCommon_s* stats, const char* format, const char* name, const char* animation) {
  char buffer[kAidTextSize];
  char aid[kAidTextSize];
  libcmt::sprintf_s(buffer, kAidTextSize, format, name, kPercentS, animation);
  return stats::statsCommonGetAid(stats, aid, buffer) != 0;
}

// The kind's name (the juice's class's name, "Unknown" for class 46).
const char* KindName(const pinatajuiceInst_s* juice) {
  const int32_t tagClass = juice->tagClass;
  return tagClass != static_cast<int32_t>(kTagClassNone) ? support::supportPinataTagClassName(tagClass) : kUnknownName;
}

}  // namespace

// meCanPinataFight(stats, name): whether the kind can fight: it needs one of two fight animations; a classified tag
// can then, any other needs the attack animation, its events with the attack hit event, a fight tag other than 1 and
// that tag usable.
uint32_t meCanPinataFight(const stats::statsCommon_s* stats, const char* name) {
  const int32_t tag = stats->ownTag;
  if (!HasAnim(stats, kAnimFormat, name, kAnimFightStand) && !HasAnim(stats, kAnimFormat, name, kAnimFightHover)) {
    return 0;
  }
  if (support::supportPinataTagClassify(tag) != 0) {
    return 1;
  }
  if (!HasAnim(stats, kAnimFormat, name, kAnimFightAttack)) {
    return 0;
  }
  char buffer[kAidTextSize];
  char aid[kAidTextSize];
  libcmt::sprintf_s(buffer, kAidTextSize, kEventsFormat, name, kPercentS, kAnimFightAttack);
  if (stats::statsCommonGetAid(stats, aid, buffer) == 0) {
    return 0;
  }
  const anim::animEvent_Common_Structure_s* events = static_cast<const anim::animEvent_Common_Structure_s*>(asset::assetManOpen(aid));
  if (events == nullptr) {
    return 0;
  }
  const bool hits = !(anim::animEventIsAnimationEventPresent(events) == kNoEvent);
  asset::assetManCloseData(events);
  if (!hits) {
    return 0;
  }
  const int32_t fightTag = stats::statsCommonGetFightTag(stats);
  if (fightTag == kFightTagNone) {
    return 0;
  }
  return support::supportPinataTagIsUsable(fightTag) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82522DB0, meCanPinataFight);

// meSetupHasFlags(juice, runtime): the flags of what the kind has animations for added: fly, walk, swim fast, stand,
// climb (unless the stats' climb kind is 3), eat, sleep, rest, can fight, fight hover (not for tag 42) and collect.
// Without the eat flag one more animation is looked up and its answer dropped.
void meSetupHasFlags(const pinatajuiceInst_s* juice, pinatajuiceRuntime_s* runtime) {
  const stats::statsCommon_s* stats = JuiceStats(juice);
  const char* name = KindName(juice);
  const auto has = [&](const char* animation) { return HasAnim(stats, kAnimFormat, name, animation); };
  const auto add = [&](uint32_t flag) { runtime->hasFlagsTo = runtime->hasFlagsTo | flag; };
  if (has(kAnimFly)) {
    add(kHasFly);
  }
  if (has(kAnimWalk)) {
    add(kHasWalk);
  }
  if (has(kAnimSwimFast)) {
    add(kHasSwimFast);
  }
  if (has(kAnimStand)) {
    add(kHasStand);
  }
  if (has(kAnimClimb) && stats::statsCommonGetClimbKind(stats) != kClimbKindNone) {
    add(kHasClimb);
  }
  if (has(kAnimEat)) {
    add(kHasEat);
  }
  if ((runtime->hasFlagsTo & kHasEat) == 0) {
    has(kAnimEatOther);
  }
  if (has(kAnimSleep)) {
    add(kHasSleep);
  }
  if (has(kAnimRest)) {
    add(kHasRest);
  }
  if (meCanPinataFight(stats, name) != 0) {
    add(kHasFight);
  }
  char buffer[kAidTextSize];
  char aid[kAidTextSize];
  libcmt::sprintf_s(buffer, kAidTextSize, kFightHoverFormat, name, kPercentS);
  if (stats::statsCommonGetAid(stats, aid, buffer) != 0 && juice->tag != kTagNoFightHover) {
    add(kHasFightHover);
  }
  if (has(kAnimCollect)) {
    add(kHasCollect);
  }
}
DETIP_NATIVE(sub_82522A28, meSetupHasFlags);

// meSetupAnimDistances(juice, runtime): the run out distance set to how far the kind's run and run out of animations
// move it together (0 without them).
void meSetupAnimDistances(const pinatajuiceInst_s* juice, pinatajuiceRuntime_s* runtime) {
  const stats::statsCommon_s* stats = JuiceStats(juice);
  const char* name = KindName(juice);
  runtime->runOutDistance = 0.0f;
  ml::mlVec4 move;
  char buffer[kAidTextSize];
  char aid[kAidTextSize];
  libcmt::sprintf_s(buffer, kAidTextSize, kAnimFormat, name, kPercentS, kAnimRun);
  if (stats::statsCommonGetAid(stats, aid, buffer) != 0) {
    support::supportAnimGetTotalMoveData(&move, aid);
    runtime->runOutDistance = move.z;
  }
  libcmt::sprintf_s(buffer, kAidTextSize, kAnimFormat, name, kPercentS, kAnimRunOutOf);
  if (stats::statsCommonGetAid(stats, aid, buffer) != 0) {
    support::supportAnimGetTotalMoveData(&move, aid);
    runtime->runOutDistance += move.z;
  }
}
DETIP_NATIVE(sub_82522F48, meSetupAnimDistances);

}  // namespace detip::native::pinatajuice
