// entity_avatar_pinata_competitor_anim, native: the competitor's score tables, its anims (the anim states, the anim
// aids from its stats' folder, its move anims and the anim state the track under it picks) and its rival.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "lib/anim/anim.h"

namespace detip::native::entity {

using namespace competitor;

namespace {

constexpr int32_t kMaxColumns = 10;
constexpr float kCycleEnd = std::bit_cast<float>(0x3F7D70A4u);   // 0x82161708: 0.99
constexpr float kMinCycle = std::bit_cast<float>(0xC1200000u);   // 0x82BF7BFC: -10
constexpr float kBlockOutCap = std::bit_cast<float>(0x3F666666u);  // 0x82048198: 0.9
constexpr uint32_t kBlendMode = 34;
constexpr uint32_t kTerminateMode = 64;
constexpr uint32_t kAidName = 128;
constexpr uint32_t kTrailSlot = 2;

constexpr const char* kAnimFormat = "aid_anim_pinata_actor_animal_%s_%s";           // 0x8212D058
constexpr const char* kNumberedAnimFormat = "aid_anim_pinata_actor_animal_%s_%s%d";  // 0x8212D07C
constexpr const char* kEventsFormat = "aid_%s_%s";                                  // 0x82113614
constexpr const char* kEventsFolder = "animevents";                                 // 0x8212D0A4
constexpr const char* kRestAnimName = "rest";                                       // 0x8212D034
constexpr char kAidPrefix[] = {'a', 'i', 'd', '_'};

// The seven move anims (0x8212D03C): walk, run, swim slow, swim fast, fly, fight block and fight block out of it.
constexpr const char* kMoveAnimNames[kCompetitorAnimStates] = {"walk", "run", "swimslow", "swimfast", "fly", "fight_block", "fight_blockoutof"};

// The rival's scores.
constexpr uint32_t kRivalFirst = 0x00000001u;
constexpr uint32_t kRivalSameTag = 0x01000000u;
constexpr uint32_t kRivalOwnPad = 0x10000000u;
constexpr uint32_t kRivalPadDriven = 0x00100000u;

// A word that is not zero, as the original tests a float's word.
bool WordSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

const stats::statsActorAnimal_s* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? stats::StatsAs<stats::statsActorAnimal_s>(unit->common.get()) : nullptr;
}

// The emitter of the trail on the ground released, when there is one.
void ReleaseTrail(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const uint32_t ref = part->emitterRefs[kTrailSlot];
  if (ref != 0) {
    avatar::avatarEmitterReleaseFromRef(inst, ref);
    part->emitterRefs[kTrailSlot] = 0;
  }
}

// The landing or take off curve of a move kind.
const scenecontrol::competitionRace2MoveTuning_s& MoveCurve(const scenecontrol::competitionRace2Tuning_s* course, uint32_t kind) {
  return kind == 1 ? course->fly : (kind == 2 ? course->swim : course->walk);
}

// A tag group's entry key (meFindTagMatch's): the tag, then a word cleared.
struct TagKey {
  int32_t tag;
  uint32_t unknown_04;
  uint32_t cleared;
};

}  // namespace

// The competitor's score tables made once (all cleared), and its order taken from the scene's counter (1 to 127) when
// it has none; its scale 1 and weight 0.5.
void entityAvatarPinataCompetitorCreateTables(avatarInst_s* competitor) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(competitor);
  if (part->rows != nullptr) {
    return;
  }
  const uint32_t rows = CourseOf(part)->rows;
  part->rowCount = rows;
  part->rows = static_cast<competitorLaneRow_s*>(gl::glMemAllocCleared(rows * static_cast<uint32_t>(sizeof(competitorLaneRow_s))));
  int32_t columns = static_cast<int32_t>(CourseOf(part)->cellsPerLap);
  columns = std::min(columns, kMaxColumns);
  part->columns = static_cast<uint32_t>(columns);
  for (uint32_t row = 0; row < part->rowCount; ++row) {
    part->rows.get()[row].weights = static_cast<float*>(gl::glMemAllocCleared(part->columns << 2));
  }
  uint8_t* counter = app::appSceneGetCompetitorOrderCounter(competitor->scene);
  if (part->order == 0) {
    part->order = *counter;
    const uint8_t next = static_cast<uint8_t>(*counter + 1);
    *counter = next;
    if (next > 127) {
      *counter = 1;
    }
  }
  part->scale = 1.0f;
  part->weight = 0.5f;
}
DETIP_NATIVE(sub_8231FCB8, entityAvatarPinataCompetitorCreateTables);

// The competitor moved to anim state `state` when it is another one and set up: when asked to wait (and neither is the
// none state, nor state 1 after a state other than 0) only once the current anim has just passed its cycle; the state's
// anim set with its blend and cycle time, and the state's time restarted. Returns 1 when it moved, else 0.
uint32_t entityAvatarPinataCompetitorSetAnimState(avatarInst_s* competitor, int32_t state, int32_t wait) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(competitor);
  const int32_t current = part->animState;
  if (state == current) {
    return 0;
  }
  const competitorAnimState_s& entry = part->animStates[state];
  if (entry.used == 0) {
    return 0;
  }
  if (wait != 0 && current != kCompetitorAnimNone && (state != kCompetitorAnimRun || current == 0)) {
    if (avatar::avatarAnimHasStreamJustPassedCycle(competitor, 0u, kCycleEnd) == 0) {
      return 0;
    }
  }
  uint8_t blendAid[avatar::kAidSize];
  uint8_t aid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(entry.anim, aid);
  asset::statsCommonGetStatsAidFromTag(entry.blend, blendAid);
  if (avatar::avatarAnimSetAnimDefault(competitor, aid, blendAid) == 0) {
    return 0;
  }
  anim::animMixer_s* mixer = competitor->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0u, entry.cycleTime);
  }
  part->animState = state;
  part->travel = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_82322DD8, entityAvatarPinataCompetitorSetAnimState);

// An avatar's anim changed to `name` (blending from `blend`) when that anim exists and is not the one playing. Returns
// the anim set's answer, or 0.
uint32_t entityAvatarPinataCompetitorPlayAnim(avatarInst_s* avatar, const char* name, const char* blend) {
  uint8_t check[avatar::kAidSize];
  uint8_t blendAid[avatar::kAidSize];
  uint8_t aid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, check);
  if (asset::assetDbExists(check) == 0) {
    return 0;
  }
  if (gl::glStringCompare(name, avatar::avatarAnimGetStreamAnimationName(avatar, 0u)) == 0) {
    return 0;
  }
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::statsCommonGetStatsAidFromTag(blend, blendAid);
  return avatar::avatarAnimSetAnimDefault(avatar, aid, blendAid);
}
DETIP_NATIVE(sub_82322EC0, entityAvatarPinataCompetitorPlayAnim);

// entityAvatarPinataCompetitor_meGetAnimAids(inst, name, animAid, eventsAid) (name proposed): the anim of `name` in the
// racer's stats' anim folder (or its first numbered one), and its anim events beside it (the part of the anim's name
// after its first '_' from the sixth character on); the events are cleared when either is missing. The stats unit is
// closed without a check, as the original does (guest address 8 without one).
void entityAvatarPinataCompetitor_meGetAnimAids(avatarInst_s* inst, const char* name, char* animAid, char* eventsAid) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(CompetitorOf(inst)->tag);
  const char* folder = StatsData(unit)->actorCommon.common.assetModel;
  uint8_t aid[avatar::kAidSize];
  asset::assetIdPrintf(animAid, kAnimFormat, folder, name);
  asset::statsCommonGetStatsAidFromTag(animAid, aid);
  bool found = asset::assetDbExists(aid) != 0;
  for (int32_t number = 1; !found && number < 2; ++number) {
    asset::assetIdPrintf(animAid, kNumberedAnimFormat, folder, name, number);
    asset::statsCommonGetStatsAidFromTag(animAid, aid);
    found = asset::assetDbExists(aid) != 0;
  }
  if (found) {
    uint32_t split = 5;
    while (animAid[split] != '_') {
      ++split;
    }
    asset::assetIdPrintf(eventsAid, kEventsFormat, kEventsFolder, animAid + split + 1);
    asset::statsCommonGetStatsAidFromTag(eventsAid, aid);
    found = asset::assetDbExists(aid) != 0;
  }
  if (!found) {
    eventsAid[0] = 0;
  }
  StatsClose(unit);
}
DETIP_NATIVE(sub_82323A10, entityAvatarPinataCompetitor_meGetAnimAids);

// entityAvatarPinataCompetitor_meChooseRival(inst) (name proposed): the rest anim played, then each racer of the race not
// in its tag group's list is scored (1 while there is no rival yet, 0x1000000 more for a racer of its own tag and
// 0x10000000 more when this one has a pad of this box, 0x100000 more for a racer driven by a pad); the best wins, a tie
// by the random seed's sign. Retail quirk: the competitor itself is kept as the rival, not the racer that scored.
void entityAvatarPinataCompetitor_meChooseRival(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  char anim[kAidName];
  char events[kAidName];
  entityAvatarPinataCompetitor_meGetAnimAids(inst, kRestAnimName, anim, events);
  entityAvatarPinataCompetitorPlayAnim(inst, anim, events);
  support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroup_meOpenForTag(part->tag);
  ds::dsList2_s* list = &group->tagGroup;
  avatarInst_s* rival = nullptr;
  uint32_t best = 0;
  for (uint32_t i = 0; i < kRacerSlots; ++i) {
    avatarInst_s* racer = TrackRacer(part, i);
    if (racer == nullptr) {
      continue;
    }
    const int32_t tag = CompetitorOf(racer)->tag;
    TagKey key{};
    key.cleared = 0;
    key.tag = tag;
    uint8_t* top = list->top;
    uint8_t* base = list->base;
    if (top > base && ds::dsList2BinarySearch(list, base, top - list->blockSize, support::meFindTagMatch, &key) != nullptr) {
      continue;
    }
    uint32_t score = rival == nullptr ? kRivalFirst : 0u;
    if (tag == part->tag) {
      score |= kRivalSameTag;
      if (part->mode == 1) {
        score |= kRivalOwnPad;
      }
    }
    if (CompetitorOf(racer)->mode == 1) {
      score |= kRivalPadDriven;
    }
    if (score > best || (score == best && static_cast<int32_t>(NextRandomSeed()) > 0)) {
      rival = inst;
      best = score;
    }
  }
  part->rival = rival;
  // The tag group's unit let go: its use count lowered.
  --group->referenceCount;
}
DETIP_NATIVE(sub_82322370, entityAvatarPinataCompetitor_meChooseRival);

// entityAvatarPinataCompetitor_meInitMoveAnims(inst) (name proposed): the seven move anims (walk to fight block out of
// it) set up from the racer's anim folder: each that exists gets its anim (with its blend when that exists too), its
// cycle time from the anim's length over its speed (the block out of it capped at 0.9 of the course's knock time), its
// move per cycle and per second. Walk and run, and swim slow and fast, are related by their speeds, and the racer swims
// (2) with a slow swim anim, else flies (1) with a fly anim, else walks (0).
void entityAvatarPinataCompetitor_meInitMoveAnims(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  // avatarAnimSetAnim's parameters: no events, the default influence, blend mode 34 and terminate mode 64.
  anim::animMixerStreamParams_s params{};
  params.duration = 0.0f;
  params.influence = kMinCycle;
  params.blendMode = kBlendMode;
  params.fadeTime = 0.0f;
  params.startCycle = 0.0f;
  params.playMode = 0;
  params.terminateMode = kTerminateMode;
  params.tweenTime = 0.0f;
  params.anim = nullptr;
  params.events = nullptr;
  params.dataPtr = nullptr;
  uint8_t blendAid[avatar::kAidSize];
  uint8_t checkAid[avatar::kAidSize];
  uint8_t aid[avatar::kAidSize];
  for (uint32_t k = 0; k < kCompetitorAnimStates; ++k) {
    competitorAnimState_s& state = part->animStates[k];
    entityAvatarPinataCompetitor_meGetAnimAids(inst, kMoveAnimNames[k], state.anim, state.blend);
    if (std::memcmp(state.blend, kAidPrefix, sizeof(kAidPrefix)) == 0) {
      asset::statsCommonGetStatsAidFromTag(state.blend, blendAid);
      if (asset::assetDbExists(blendAid) == 0) {
        state.blend[0] = 0;
      }
    }
    asset::statsCommonGetStatsAidFromTag(state.anim, checkAid);
    if (asset::assetDbExists(checkAid) == 0) {
      continue;
    }
    asset::statsCommonGetStatsAidFromTag(state.anim, aid);
    const uint32_t set = avatar::avatarAnimSetAnim(inst, 0u, &params, aid);
    state.used = set;
    if (set == 0) {
      continue;
    }
    float length = 0.0f;
    anim::animMixer_s* mixer = inst->_anim.mixer;
    if (mixer != nullptr && mixer->streamUnits[0].anCtrl != nullptr) {
      length = anim::animGetLength(&mixer->streamUnits[0].anCtrl->state.header);
    }
    state.cycleTime = length;
    const float speed = part->moveSpeeds.get()[k];
    const float cycle = (1.0f / speed) * length;
    state.cycleTime = cycle;
    if (static_cast<int32_t>(k) == kCompetitorAnimBlockOut) {
      const float cap = CourseOf(part)->knockTime * kBlockOutCap;
      if (cap < cycle) {
        state.cycleTime = cap;
      }
    }
    if (inst->_anim.mixer != nullptr) {
      avatar::animMixerSetStreamCycleTime(inst->_anim.mixer, 0u, state.cycleTime);
    }
    if (inst->_anim.mixer != nullptr && inst->_anim.mixer->streamUnits[0].anCtrl != nullptr) {
      anim::animUpdateMoveData(&inst->_anim.mixer->streamUnits[0].anCtrl->state.header);
    }
    ml::mlVec delta;
    if (avatar::avatarAnimGetTotalMoveDeltaForStream(inst, 0u, &delta) != 0) {
      const float move = delta.z;
      state.move = move;
      state.prevMove = 0.0f;
      const float perCycle = 1.0f / state.cycleTime;
      state.speed = perCycle * move;
    }
    state.minSpeed = 0.0f;
    state.ratio = 1.0f;
  }

  competitorAnimState_s& walk = part->animStates[kCompetitorAnimWalk];
  competitorAnimState_s& run = part->animStates[kCompetitorAnimRun];
  walk.ratio = walk.speed * (1.0f / run.speed);
  run.minSpeed = walk.ratio;
  run.prevMove = walk.speed;
  competitorAnimState_s& slow = part->animStates[kCompetitorAnimSwimSlow];
  competitorAnimState_s& fast = part->animStates[kCompetitorAnimSwimFast];
  if (slow.used != 0 && fast.used != 0) {
    slow.ratio = slow.speed * (1.0f / fast.speed);
    fast.minSpeed = slow.ratio;
    fast.prevMove = slow.speed;
  }
  if (slow.used != 0) {
    part->moveKind = 2;
  } else if (part->animStates[kCompetitorAnimFly].used != 0) {
    part->moveKind = 1;
  } else {
    part->moveKind = 0;
  }
}
DETIP_NATIVE(sub_823224E8, entityAvatarPinataCompetitor_meInitMoveAnims);

// entityAvatarPinataCompetitor_meTickTrackAnimState(inst, speed) (name proposed): the surface of the track cell just
// ahead of the racer (in the lane it moves to while changing lanes) decides its anim. On the ground (0) it walks or
// runs, swims slow or fast, or flies by its move kind and speed; landing starts the landing timer and runs callout 122
// with the trail started (111 for a flyer, without one). Off the ground (1 to 4) it runs when fast enough; taking off
// starts the take off timer from what is left of the landing and runs callout 123 with the trail ended (112 for a
// flyer). Unless knocked the anim state is set (state 0 for none), waiting for its cycle.
void entityAvatarPinataCompetitor_meTickTrackAnimState(avatarInst_s* inst, float speed) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t laneState = part->lane.state;
  const uint32_t lane = laneState > 0 && laneState <= 2 ? part->lane.targetLane : part->lane.lane;
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float ahead = IntToFloat(course->cellsAhead) + part->distance;
  uint32_t cell = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(ahead)));
  cell = WrapCell(course, cell);
  const uint32_t surface = GridCell(part, lane, cell);
  part->surface = surface;
  auto fastEnough = [&](int32_t state) { return part->animStates[state].used != 0 && !(speed < part->animStates[state].minSpeed); };
  int32_t state = kCompetitorAnimNone;
  if (surface >= 1) {
    if (surface < 5) {
      state = fastEnough(kCompetitorAnimRun) ? kCompetitorAnimRun : kCompetitorAnimNone;
      if (!(part->drive.onGround == 0.0f)) {
        const uint32_t kind = part->moveKind;
        const float left = part->drive.groundTimer;
        const float taken = MoveCurve(course, kind).time - left;
        part->drive.onGround = 0.0f;
        part->drive.groundTimer = taken;
        if (kind == 1) {
          PadCallout(inst, 112);
        } else {
          PadCallout(inst, 123);
          ReleaseTrail(inst);
        }
      }
    }
  } else {
    const uint32_t kind = part->moveKind;
    if (kind == 1) {
      state = fastEnough(kCompetitorAnimFly) ? kCompetitorAnimFly : kCompetitorAnimNone;
    } else if (kind == 2) {
      if (fastEnough(kCompetitorAnimSwimFast)) {
        state = kCompetitorAnimSwimFast;
      } else {
        state = fastEnough(kCompetitorAnimSwimSlow) ? kCompetitorAnimSwimSlow : kCompetitorAnimNone;
      }
    } else {
      state = fastEnough(kCompetitorAnimRun) ? kCompetitorAnimRun : kCompetitorAnimNone;
    }
    if (part->drive.onGround == 0.0f) {
      part->drive.groundTimer = MoveCurve(course, kind).time;
      part->drive.onGround = 1.0f;
      if (kind == 1) {
        PadCallout(inst, 111);
      } else {
        PadCallout(inst, 122);
        if (part->emitterRefs[kTrailSlot] == 0) {
          const float scale = part->emitterScales[kTrailSlot];
          part->emitterRefs[kTrailSlot] = avatar::avatarEmitterInsertFromAidLocator(inst, part->emitterAids[kTrailSlot], 0, part->emitterFlags[kTrailSlot], nullptr, scale);
        }
      }
    }
  }
  if (part->slip.state == 3) {
    return;
  }
  if (state == kCompetitorAnimNone) {
    state = 0;
  }
  entityAvatarPinataCompetitorSetAnimState(inst, state, 1);
}
DETIP_NATIVE(sub_823227D0, entityAvatarPinataCompetitor_meTickTrackAnimState);

// entityAvatarPinataCompetitor_meTickMoveAnim(inst, unused, speed): the track anim state ticked; then unless knocked or
// in race state 3 the current anim's cycle time follows the speed (straight from its start speed on, else through its
// speed ratio) and the anim's move delta gives the racer's lift and travel (never below 0); otherwise both are 0. The
// landing or take off timer runs down, and while it runs the course's curve for the move kind (Catmull Rom over 10
// keys, run backwards after a landing) sets the curve value.
void entityAvatarPinataCompetitor_meTickMoveAnim(avatarInst_s* inst, [[maybe_unused]] float unused, float speed) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  entityAvatarPinataCompetitor_meTickTrackAnimState(inst, speed);
  bool still = true;
  if (part->slip.state != 3 && part->state != 3) {
    const competitorAnimState_s& state = part->animStates[part->animState];
    float cycle;
    if (state.minSpeed > 0.0f) {
      cycle = (1.0f / speed) * state.cycleTime;
    } else {
      cycle = (1.0f / (speed / state.ratio)) * state.cycleTime;
    }
    if (inst->_anim.mixer != nullptr) {
      avatar::animMixerSetStreamCycleTime(inst->_anim.mixer, 0u, cycle);
    }
    ml::mlVec delta;
    if (avatar::avatarAnimGetMoveDeltaForStream(inst, 0u, &delta, 1) != 0) {
      still = false;
      const float travel = part->travel + delta.y;
      part->lift = delta.z;
      part->travel = travel;
      if (travel < 0.0f) {
        part->travel = 0.0f;
      }
    }
  }
  if (still) {
    part->lift = 0.0f;
    part->travel = 0.0f;
  }
  if (WordSet(part->drive.groundTimer)) {
    const float timer = TimerStep(inst, &part->drive.groundTimer);
    if (timer == 0.0f) {
      return;
    }
  }
  const uint32_t kind = part->moveKind;
  const float timer = part->drive.groundTimer;
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const scenecontrol::competitionRace2MoveTuning_s& curve = MoveCurve(course, kind);
  float t = timer / curve.time;
  if (!(part->drive.onGround == 0.0f)) {
    t = 1.0f - t;
  }
  const float value = CourseCurve(curve.keys, t);
  part->drive.groundCurve = value * curve.scale;
}
DETIP_NATIVE(sub_82322BF0, entityAvatarPinataCompetitor_meTickMoveAnim);

}  // namespace detip::native::entity
