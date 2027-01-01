// entity_avatar_pinata_competitor_ai, native: the AI racer's lane choice: its lane rows scored from its skill (the rank
// slots, the rivals, the drift, the clear run, the hazards, the items ahead, the shoves) and the lane of the highest
// total chosen.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity {

using namespace competitor;

namespace {

constexpr int32_t kMostRacersNearForItems = 3;
constexpr float kLaneWidthScale = 2.0f;                                     // 0x820E6F80
constexpr double kRoundBias = std::bit_cast<double>(0x3FDFFFFFF543388FULL);  // 0x821611A0: just under 0.5
constexpr float kSlotsPerLane = 2.0f;                                      // 0x820E6F80
constexpr float kNoRival = std::bit_cast<float>(0xC2C60000u);              // 0x82161808: -99
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);                // 0x821612D0
constexpr float kNoSpeedChange = -1.0f;                                    // 0x820F5ABC
constexpr float kNoLane = std::bit_cast<float>(0xC7C34F80u);               // 0x82161D58: -99999

// A word that is not zero, as the original tests a float's word.
bool WordSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// The course's lane tuning for the racer, blended between its easy and hard sets by the racer's weight. The ints go
// through fcfid and frsp before the blend, and back through fctiwz.
scenecontrol::competitionRace2LaneTuning_s BlendLaneTuning(const scenecontrol::competitionRace2Tuning_s* course, float weight) {
  const float rivalEasy = IntToFloat(course->laneEasy.rivalReach);
  const float rivalHard = IntToFloat(course->laneHard.rivalReach);
  const float itemEasy = IntToFloat(course->laneEasy.itemReach);
  const float itemHard = IntToFloat(course->laneHard.itemReach);
  auto blend = [weight](float low, float high) { return low + (high - low) * weight; };
  scenecontrol::competitionRace2LaneTuning_s tuning;
  tuning.slipstream = blend(course->laneEasy.slipstream, course->laneHard.slipstream);
  tuning.overtake = blend(course->laneEasy.overtake, course->laneHard.overtake);
  tuning.slipstreamKeep = blend(course->laneEasy.slipstreamKeep, course->laneHard.slipstreamKeep);
  tuning.item = blend(course->laneEasy.item, course->laneHard.item);
  tuning.shoveAvoid = blend(course->laneEasy.shoveAvoid, course->laneHard.shoveAvoid);
  tuning.shove = blend(course->laneEasy.shove, course->laneHard.shove);
  tuning.rivalReach = fpu::ConvertToInt32TowardZero(rivalEasy + (rivalHard - rivalEasy) * weight);
  tuning.itemReach = fpu::ConvertToInt32TowardZero(itemEasy + (itemHard - itemEasy) * weight);
  return tuning;
}

// The lane gap doubled as a float, converted back (fctidz, its low word): the cells an item or racer must be ahead.
uint32_t GapCells(int32_t gap) {
  return static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(IntToFloat(gap) * kLaneWidthScale)));
}

bool RollChance(float chance) {
  return ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance);
}

// A shove asked of the race (sideways or forwards), and the shove cooldown started.
void Shove(avatarInst_s* inst, uint32_t sideways) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  scenecontrol::competitionRace2CompetitorDrop(&part->race, sideways, 1u);
  part->shoveCooldown = 1.0f;
}

// A score towards `limit` kept between 0 and the limit (whichever side of 0 it is on), as meScoreLanes clamps the rival
// scores: a limit below 0 bounds it from below, any other from above.
float ClampToLimit(float value, float limit) {
  if (limit < 0.0f) {
    if (value > 0.0f) {
      return 0.0f;
    }
    return !(value < limit) ? value : limit;
  }
  if (value < 0.0f) {
    return 0.0f;
  }
  return !(value > limit) ? value : limit;
}

// The same clamp as the drift score does it: the upper bound for a limit above 0 tested first, then 0.
float ClampDriftToLimit(float value, float limit) {
  if (limit > 0.0f) {
    if (value > limit) {
      return limit;
    }
    return !(value < 0.0f) ? value : 0.0f;
  }
  if (value < limit) {
    return limit;
  }
  return !(value > 0.0f) ? value : 0.0f;
}

// The first rank slot the rows `distance` lanes away start from: two slots a lane, rounded (fctid of the sum with just
// under a half, then fcfid, frsp and fctidz, its low word).
uint32_t RankSlotStart(float slots) {
  const int64_t rounded = fpu::ConvertToInt64(static_cast<double>(slots) + kRoundBias);
  return static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(static_cast<float>(static_cast<double>(rounded)))));
}

// The rival scores of the racer's skill.
struct RivalScores {
  float slotWeight;  // added to the slots before a rival ahead
  float behind;
  float ahead;
};

// The rows a rival in the race scores (meScoreLanes' loop over the race's racers): one ahead raises its lane's slot
// weights up to the cells it is ahead (lane changes counted twice), sets its lane's nearest rival ahead, and when close
// (up to 3 cells) in another lane makes this lane's ahead score; one level and one lane over takes the slipstream away;
// one behind in this lane within reach makes the behind score.
void ScoreRival(avatarInst_s* inst, avatarInst_s* racer, uint32_t lane, uint32_t cell, const RivalScores& skill, bool* sawAhead, int32_t* nearestAhead) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const uint32_t racerLane = CompetitorOf(racer)->lane.lane;
  const int32_t ahead = static_cast<int32_t>(static_cast<uint32_t>(RacerCell(racer)) - cell);
  if (ahead > 0) {
    const int32_t gap = LaneGap(racerLane, lane);
    const float aheadF = IntToFloat(ahead);
    int32_t slots = static_cast<int32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(IntToFloat(gap) * kSlotsPerLane + aheadF)));
    slots = std::min(static_cast<int32_t>(part->columns), slots);
    const uint32_t last = static_cast<uint32_t>(slots) - 1u;
    if (slots != 0 && last > 2) {
      uint32_t index = 2;
      for (uint32_t n = last - 2; n != 0; --n, ++index) {
        float* weights = LaneRow(part, racerLane)->weights;
        weights[index] += skill.slotWeight;
      }
    }
    if (racerLane == lane) {
      if (!*sawAhead || !(*nearestAhead < ahead)) {
        *nearestAhead = ahead;
      }
      *sawAhead = true;
    } else if (!(ahead > 3)) {
      const float score = ClampToLimit(skill.ahead - aheadF * kThird * skill.ahead, skill.ahead);
      competitorLaneRow_s* row = LaneRow(part, lane);
      row->ahead += score;
    }
    competitorLaneRow_s* row = LaneRow(part, racerLane);
    if (row->used == 0) {
      row->nearest = ahead;
    } else {
      row->nearest = std::min(ahead, row->nearest);
    }
    LaneRow(part, racerLane)->used = 1;
    return;
  }
  if (ahead == 0 && LaneGap(racerLane, lane) == 1) {
    LaneRow(part, racerLane)->slipstream = kNoRival;
    return;
  }
  const float limit = CourseOf(part)->slipRange;
  if (!(IntToFloat(ahead) < -limit) || racerLane != lane) {
    return;
  }
  const float columns = IntToFloat(static_cast<int64_t>(part->columns));
  float score = 0.0f;
  if (!(columns == limit)) {
    const float span = columns - limit;
    const float behind = IntToFloat(static_cast<int32_t>(0u - static_cast<uint32_t>(ahead)));
    score = ClampToLimit(skill.behind - (behind - limit) / span * skill.behind, skill.behind);
  }
  competitorLaneRow_s* row = LaneRow(part, lane);
  row->behind += score;
}

}  // namespace

// entityAvatarPinataCompetitor_meAddToRankSlots(inst, lane, first, start, amount) (name proposed): from slot `start` of
// the racer's slots, each slot whose track cell (lane `lane`, cell first + slot, wrapped by the course's cells on a
// wrapping course) holds the racer's rank gets `amount` added to its weight.
void entityAvatarPinataCompetitor_meAddToRankSlots(avatarInst_s* inst, uint32_t lane, uint32_t first, uint32_t start, float amount) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  for (uint32_t slot = start; slot < part->columns; ++slot) {
    const uint32_t cell = WrapCell(CourseOf(part), first + slot);
    if (static_cast<int32_t>(GridCell(part, lane, cell)) != static_cast<int32_t>(part->rank)) {
      continue;
    }
    float* weights = part->rows.get()[lane].weights;
    weights[slot] += amount;
  }
}
DETIP_NATIVE(sub_82321308, entityAvatarPinataCompetitor_meAddToRankSlots);

// entityAvatarPinataCompetitor_meScoreLaneItemsAndRivals(inst, lane, cell) (name proposed): the AI racer's lane rows
// scored from where it stands (lane, cell). With few drops left (stage 1 reads the competitor's +0x28 as the racers
// near), each track item in reach adds the item score to the slot it lies ahead in. A racer free to shove may shove
// sideways when its lane's row is busy, or forwards at a rival just behind in its lane, each by the shove chance; when
// it shoves at nothing every row in use gets the shove score. Then each rival scores its lane: a faster one close ahead
// adds the overtake score, one right beside it (one lane over, level) turns the slipstream around and adds the
// slipstream score.
void entityAvatarPinataCompetitor_meScoreLaneItemsAndRivals(avatarInst_s* inst, uint32_t lane, uint32_t cell) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const float speed = entityAvatarPinataCompetitor_meGetSpeed(inst, lane);
  scenecontrol::entitySceneControlPinataCompetitionRace2Inst_s* track = RaceOf(part);
  const scenecontrol::competitionRace2LaneTuning_s tuning = BlendLaneTuning(CourseOf(part), part->weight);

  // The track items ahead.
  ds::dsList2_s* items = &track->items;
  if (tuning.item > 0.0f && part->race.laps < kMostRacersNearForItems) {
    const uint32_t count = items->listSize;
    for (uint32_t i = 0; i < count; ++i) {
      const auto* item = reinterpret_cast<const scenecontrol::competitionRace2TrackItem_s*>(items->base.get() + static_cast<int32_t>(items->blockSize) * static_cast<int32_t>(i));
      if (item->avatar == nullptr) {
        continue;
      }
      const uint32_t itemLane = item->lane;
      const int32_t gap = LaneGap(itemLane, lane);
      const uint32_t ahead = item->distance - cell - 1;
      const uint32_t needed = GapCells(gap);
      if (gap > tuning.itemReach || ahead == 0 || ahead >= part->columns || needed > ahead) {
        continue;
      }
      float* weights = LaneRow(part, itemLane)->weights;
      weights[ahead] += tuning.item;
    }
  }

  // A shove.
  if (tuning.shove > 0.0f && !(part->shoveCooldown > 0.0f) && part->race.laps > 0) {
    const competitorLaneRow_s* row = LaneRow(part, lane);
    if (row->used != 0 && row->nearest > 2 && RollChance(tuning.shove)) {
      Shove(inst, 1u);
    }
    if (!(part->shoveCooldown > 0.0f)) {
      for (uint32_t i = 0;; ++i) {
        avatarInst_s* racer = TrackRacer(part, i);
        bool shoved = false;
        if (racer != nullptr && racer != inst && CompetitorOf(racer)->lane.lane == lane) {
          if (static_cast<int32_t>(static_cast<uint32_t>(RacerCell(racer)) - cell) < 0 && RollChance(tuning.shove)) {
            Shove(inst, 0u);
            shoved = true;
          }
        }
        if (shoved) {
          break;
        }
        if (racer == nullptr) {
          for (uint32_t j = 0; j < part->rowCount; ++j) {
            competitorLaneRow_s* each = LaneRow(part, j);
            if (each->used != 0) {
              each->shove += tuning.shoveAvoid;
            }
          }
          break;
        }
      }
    }
  }

  // The rivals.
  for (uint32_t i = 0;; ++i) {
    avatarInst_s* racer = TrackRacer(part, i);
    if (racer == nullptr) {
      break;
    }
    if (racer == inst) {
      continue;
    }
    const uint32_t racerLane = CompetitorOf(racer)->lane.lane;
    const int32_t behind = static_cast<int32_t>(cell - static_cast<uint32_t>(RacerCell(racer)));
    const int32_t gap = LaneGap(racerLane, lane);
    const int32_t needed = fpu::ConvertToInt32TowardZero(static_cast<double>(IntToFloat(gap) * kLaneWidthScale));
    if (tuning.overtake > 0.0f && behind > 0 && gap <= tuning.rivalReach && behind - needed < 4 && needed <= behind) {
      // meGetSpeed's second argument only reaches the spline's segment search, which does not read it.
      const float rivalSpeed = entityAvatarPinataCompetitor_meGetSpeed(racer, 0u);
      if (rivalSpeed > speed) {
        competitorLaneRow_s* row = LaneRow(part, racerLane);
        row->overtake += tuning.overtake;
      }
      continue;
    }
    if (tuning.slipstream > 0.0f && behind == 0 && gap == 1) {
      competitorLaneRow_s* row = LaneRow(part, racerLane);
      row->slipstream = -(row->slipstream * tuning.slipstreamKeep);
      float* weights = LaneRow(part, racerLane)->weights;
      weights[0] += tuning.slipstream;
    }
  }
}
DETIP_NATIVE(sub_82320AF0, entityAvatarPinataCompetitor_meScoreLaneItemsAndRivals);

// entityAvatarPinataCompetitor_meGetAiSkillParams(inst, laneDistance, slotWeight, drift, rank, behind, clear, ahead,
// hazard) (name proposed): the AI racer's skill blended between the course's easy and hard sets by its scale: three
// counts (rank slots, slot weight, lane distance) as floats, and five floats (drift, behind, clear, ahead, hazard).
// Returns the hazard's slot, which the original leaves in r3.
float* entityAvatarPinataCompetitor_meGetAiSkillParams(avatarInst_s* inst, float* laneDistance, float* slotWeight, float* drift, float* rank, float* behind, float* clear, float* ahead, float* hazard) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float scale = part->scale;
  auto blend = [scale](float low, float high) { return low + (high - low) * scale; };
  auto blendCount = [scale](int32_t easy, int32_t hard) {
    const float low = IntToFloat(easy);
    return low + (IntToFloat(hard) - low) * scale;
  };
  *drift = blend(course->skillEasy.drift, course->skillHard.drift);
  *behind = blend(course->skillEasy.behind, course->skillHard.behind);
  *clear = blend(course->skillEasy.clear, course->skillHard.clear);
  *ahead = blend(course->skillEasy.ahead, course->skillHard.ahead);
  *hazard = blend(course->skillEasy.hazard, course->skillHard.hazard);
  *rank = blendCount(course->skillEasy.rankSlots, course->skillHard.rankSlots);
  *slotWeight = blendCount(course->skillEasy.slotWeight, course->skillHard.slotWeight);
  *laneDistance = blendCount(course->skillEasy.laneDistance, course->skillHard.laneDistance);
  return hazard;
}
DETIP_NATIVE(sub_82320110, entityAvatarPinataCompetitor_meGetAiSkillParams);

// entityAvatarPinataCompetitor_meScoreLaneHazards(inst, amount) (name proposed): for a hazard score at or below 0 (or
// NaN), each rival's drops add it to the ahead score of the lane they are in: one further along the track that has
// stopped, or one behind that still moves. The lane comes from the drop's x across the race's lane width.
void entityAvatarPinataCompetitor_meScoreLaneHazards(avatarInst_s* inst, float amount) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const float width = RaceOf(part)->mapScale;
  if (amount > 0.0f) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const float along = pos.z;
  for (uint32_t i = 0;; ++i) {
    avatarInst_s* racer = TrackRacer(part, i);
    if (racer == nullptr) {
      break;
    }
    if (racer == inst) {
      continue;
    }
    const ds::dsList2_s& dropped = CompetitorOf(racer)->race.dropped;
    const uint32_t count = dropped.listSize;
    for (uint32_t j = 0; j < count; ++j) {
      avatarInst_s* hazard = reinterpret_cast<const Ptr<avatarInst_s>*>(dropped.base.get() + static_cast<uint32_t>(dropped.blockSize) * j)->get();
      avatar::avatarPosGet(hazard, &pos);
      const float hazardAlong = pos.z;
      const bool still = hazard->velocity.x == 0.0f && hazard->velocity.y == 0.0f && hazard->velocity.z == 0.0f;
      const bool counts = hazardAlong > along ? still : (hazardAlong < along && !still);
      if (!counts) {
        continue;
      }
      const float across = pos.x;
      const int32_t lane = fpu::ConvertToInt32TowardZero(static_cast<double>(((across - width) / width) * 0.5f));
      competitorLaneRow_s* row = LaneRow(part, static_cast<uint32_t>(lane));
      row->ahead += amount;
    }
  }
}
DETIP_NATIVE(sub_82320948, entityAvatarPinataCompetitor_meScoreLaneHazards);

// entityAvatarPinataCompetitor_meScoreLanes(inst, lane, cell, next) (name proposed): the AI racer's lane rows scored
// from its skill: the rank slots of every lane (two slots further a lane away), the rivals of the race (ScoreRival),
// the drift towards the lanes beside it while it boosts, the clear run when the nearest rival ahead in its lane is more
// than 2 cells off and the ahead score when one is closer, the hazards, the clear run from its speed (or in full while
// hopping), and the lane distance penalty growing with every lane away.
void entityAvatarPinataCompetitor_meScoreLanes(avatarInst_s* inst, uint32_t lane, uint32_t cell, uint32_t next) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  float laneDistance;
  float slotWeight;
  float drift;
  float rank;
  float behindScore;
  float clear;
  float aheadScore;
  float hazard;
  entityAvatarPinataCompetitor_meGetAiSkillParams(inst, &laneDistance, &slotWeight, &drift, &rank, &behindScore, &clear, &aheadScore, &hazard);
  const RivalScores rivals{slotWeight, behindScore, aheadScore};

  // The rank slots: this lane's from slot 0, the others' further on by two slots a lane away.
  entityAvatarPinataCompetitor_meAddToRankSlots(inst, lane, next, 0u, rank);
  float slots = IntToFloat(static_cast<int64_t>(lane)) * kSlotsPerLane;
  for (uint32_t other = 0; other < lane; ++other) {
    entityAvatarPinataCompetitor_meAddToRankSlots(inst, other, next, RankSlotStart(slots), rank);
    slots -= kSlotsPerLane;
  }
  slots = kSlotsPerLane;
  for (uint32_t other = lane + 1; other < part->rowCount; ++other) {
    entityAvatarPinataCompetitor_meAddToRankSlots(inst, other, next, RankSlotStart(slots), rank);
    slots += kSlotsPerLane;
  }

  // The rivals.
  bool sawAhead = false;
  int32_t nearestAhead = 0;
  for (uint32_t i = 0;; ++i) {
    avatarInst_s* racer = TrackRacer(part, i);
    if (racer == nullptr) {
      break;
    }
    if (racer != inst) {
      ScoreRival(inst, racer, lane, cell, rivals, &sawAhead, &nearestAhead);
    }
  }

  // The drift and the rival ahead in this lane (the slipstream's charge and state; 2 boosting).
  const bool charged = part->slip.charge > 0.0f;
  if (charged && part->slip.state == 2) {
    if (lane != 0) {
      const competitorLaneRow_s* left = LaneRow(part, lane - 1);
      float score = drift;
      if (left->used != 0) {
        const float nearest = IntToFloat(left->nearest);
        score = ClampDriftToLimit((nearest * 0.125f) * drift, drift);
      }
      competitorLaneRow_s* row = LaneRow(part, lane - 1);
      row->drift += score;
    }
    if (lane + 1 < part->rowCount) {
      competitorLaneRow_s* row = LaneRow(part, lane + 1);
      row->drift += drift;
    }
  } else if (charged && sawAhead && nearestAhead > 2) {
    competitorLaneRow_s* row = LaneRow(part, lane);
    row->clear += clear;
  }
  if (sawAhead && !(nearestAhead > 2)) {
    competitorLaneRow_s* row = LaneRow(part, lane);
    row->ahead += rivals.ahead;
  }

  // The hazards, then the clear run: in full while hopping, else by how far its speed is above its drive speed (a
  // difference of exactly -1 reads the speed again, as the original does), against the course's top.
  entityAvatarPinataCompetitor_meScoreLaneHazards(inst, hazard);
  if (part->lane.hop != 0) {
    competitorLaneRow_s* row = LaneRow(part, lane);
    row->clear += clear;
  } else {
    // meGetSpeed's second argument only reaches the spline's segment search, which does not read it.
    const float speed = entityAvatarPinataCompetitor_meGetSpeed(inst, 0u);
    const float now = part->drive.speed;
    if (speed > now) {
      const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
      float gain = speed - now;
      const float base = course->baseSpeed;
      const float top = course->hopScale * base + base + course->coastScale * base;
      if (gain == kNoSpeedChange) {
        gain = entityAvatarPinataCompetitor_meGetSpeed(inst, 0u);
      }
      gain = std::max(0.0f, gain);
      competitorLaneRow_s* row = LaneRow(part, lane);
      const float capped = std::min(gain, top);
      row->clear += capped / top * clear;
    }
  }

  // The lane distance penalty: lanes to the left by how far they are, then this one and those to the right.
  for (uint32_t other = 0; other < lane; ++other) {
    float* weights = LaneRow(part, other)->weights;
    weights[0] += IntToFloat(static_cast<int64_t>(lane - other)) * laneDistance;
  }
  for (uint32_t away = 0; lane + away < part->rowCount; ++away) {
    float* weights = LaneRow(part, lane + away)->weights;
    weights[0] += IntToFloat(static_cast<int64_t>(away)) * laneDistance;
  }
}
DETIP_NATIVE(sub_82320258, entityAvatarPinataCompetitor_meScoreLanes);

// entityAvatarPinataCompetitor_meChooseAiLane(inst): the AI racer's lane choice. Its shove and lane choice timers run
// down to 0 by its step; every eighth frame (by its order) and unless knocked its lane rows are cleared, the last
// choice scored while its timer runs, and the lanes scored (meScoreLanes, then the items and rivals). Unless it is
// changing lanes already, the lane of the highest total wins: right of its lane returns 1, left 2 (and the choice is
// kept for the course's time); its own lane, or no thinking this frame, returns 0.
int32_t entityAvatarPinataCompetitor_meChooseAiLane(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const uint32_t cell = static_cast<uint32_t>(RacerCell(inst));
  const uint32_t next = WrapCell(course, cell + 1);
  const uint32_t lane = part->lane.lane;
  // The timers run down to 0 (fsel of the negated difference), each only when set.
  for (float* timer : {&part->shoveCooldown, &part->laneChoiceTimer}) {
    if (WordSet(*timer)) {
      TimerStep(inst, timer);
    }
  }
  const uint32_t frameCount = app::appSceneGetPinataSceneTick(inst->scene);
  if (((frameCount ^ part->order) & 7u) != 0 || part->slip.state == 3) {
    return 0;
  }

  // The rows cleared: the slot weights (memset inlined: a byte, half or word stored, else glMemClear1), the scores
  // and the nearest rival flag.
  const uint32_t bytes = part->columns << 2;
  const float keepTime = course->keepChoiceTime;
  const float keepScore = course->keepChoiceScore;
  for (uint32_t row = 0; row < part->rowCount; ++row) {
    competitorLaneRow_s* each = LaneRow(part, row);
    float* weights = each->weights;
    if (bytes == 1 || bytes == 2) {
      std::memset(weights, 0, bytes);
    } else if (bytes == 4) {
      weights[0] = 0.0f;
    } else {
      gl::glMemClear1(weights, 0, bytes);
    }
    each->behind = 0.0f;
    each->drift = 0.0f;
    each->clear = 0.0f;
    each->ahead = 0.0f;
    each->keep = 0.0f;
    each->slipstream = 0.0f;
    each->overtake = 0.0f;
    each->shove = 0.0f;
    each->used = 0;
  }

  // The last choice keeps scoring while its timer runs: the lanes on its side.
  if (part->laneChoiceTimer > 0.0f) {
    for (uint32_t row = 0; row < part->rowCount; ++row) {
      const bool onSide = row > lane ? part->laneChoice == 2 : (row < lane && part->laneChoice == 1);
      if (onSide) {
        competitorLaneRow_s* each = LaneRow(part, row);
        each->keep += keepScore;
      }
    }
  }

  entityAvatarPinataCompetitor_meScoreLanes(inst, lane, cell, next);
  entityAvatarPinataCompetitor_meScoreLaneItemsAndRivals(inst, lane, cell);
  if (part->lane.state != 0) {
    return 0;
  }

  // The lane of the highest total: its slot weights and its scores.
  const uint32_t rows = part->rowCount;
  if (rows == 0) {
    return 0;
  }
  const uint32_t columns = part->columns;
  float best = kNoLane;
  uint32_t bestLane = lane;
  for (uint32_t candidate = 0; candidate < rows; ++candidate) {
    const competitorLaneRow_s* row = LaneRow(part, candidate);
    float slotSum = 0.0f;
    if (columns != 0) {
      const float* weight = row->weights;
      for (uint32_t n = part->columns; n != 0; --n, ++weight) {
        slotSum += *weight;
      }
    }
    float total = row->drift + row->behind;
    total += row->clear;
    total += row->ahead;
    total += row->keep;
    total += row->slipstream;
    total += row->overtake;
    total += row->shove;
    total += slotSum;
    if (total > best) {
      best = total;
      bestLane = candidate;
    }
  }
  int32_t choice;
  if (bestLane > lane) {
    choice = 1;
  } else if (bestLane < lane) {
    choice = 2;
  } else {
    return 0;
  }
  part->laneChoiceTimer = keepTime;
  part->laneChoice = choice;
  return choice;
}
DETIP_NATIVE(sub_8231FDA8, entityAvatarPinataCompetitor_meChooseAiLane);

}  // namespace detip::native::entity
