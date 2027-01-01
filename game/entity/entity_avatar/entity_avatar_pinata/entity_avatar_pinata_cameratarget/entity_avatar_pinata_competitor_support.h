#pragma once

// entity_avatar_pinata_competitor_support, native: what the competitor's files share: the race's racers and track, a
// racer's cell, the lane rows, the course's curves, the timers that run down by the avatar's step, the callouts on its
// pad, the thread's random seed and its emitters.

#include <algorithm>
#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor.h"
#include "ml/ml_fpu.h"
#include "ml/ml_spline.h"
#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::entity::competitor {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// The racers of a race (its four slots).
inline constexpr uint32_t kRacerSlots = 4;

// The run time's pad given to a callout of a competitor without a pad of its own.
inline constexpr uint32_t kNoPad = 0xFFFFFFFEu;

// A signed integer as the original converts it (fcfid, then frsp).
inline float IntToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// The race a competitor runs in, and the racer in slot `i` of its four, null past them.
inline scenecontrol::entitySceneControlPinataCompetitionRace2Inst_s* RaceOf(const entityAvatarPinataCompetitorInst_s* part) {
  return part->track;
}

inline avatarInst_s* TrackRacer(const entityAvatarPinataCompetitorInst_s* part, uint32_t i) {
  return i < kRacerSlots ? RaceOf(part)->racers[i].avatar.get() : nullptr;
}

// A racer's distance along the track, in whole cells (fctidz, its low word).
inline int32_t RacerCell(const avatarInst_s* racer) {
  return static_cast<int32_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(CompetitorOf(racer)->distance)));
}

// The gap between two lanes (the difference made positive) as the original works it out in 32 bits (neg, so INT_MIN
// stays).
inline int32_t LaneGap(uint32_t a, uint32_t b) {
  const int32_t diff = static_cast<int32_t>(a - b);
  return diff < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(diff)) : diff;
}

// A cell wrapped at the lap's end when the course wraps (a course of no cells traps on the guest, twllei).
inline uint32_t WrapCell(const scenecontrol::competitionRace2Tuning_s* course, uint32_t cell) {
  if (course->wraps == 0) {
    return cell;
  }
  const uint32_t cells = course->cellsPerLap;
  if (cells == 0) {
    return cell;  // the guest traps here
  }
  return cell - (cell / cells) * cells;
}

// The surface (or rank) of a lane's cell in the race's grid.
inline uint32_t GridCell(const entityAvatarPinataCompetitorInst_s* part, uint32_t lane, uint32_t cell) {
  return RaceOf(part)->surfaceGrid.get()[lane].get()[cell];
}

// The lane row of `lane`.
inline competitorLaneRow_s* LaneRow(entityAvatarPinataCompetitorInst_s* part, uint32_t lane) {
  return &part->rows.get()[lane];
}

// mlSplineCatmullRom over one of the course's ten point curves.
inline float CourseCurve(const float* keys, float x) {
  return ml::mlSplineCatmullRom(scenecontrol::kRaceCurvePoints, x, keys, 0);
}

// A timer counted down by the avatar's step, never below 0 (fsel of the negated difference); its new value.
inline float TimerStep(const avatarInst_s* avatar, float* timer) {
  const float left = *timer - avatar->_timer.secs;
  const float value = std::max(left, 0.0f);
  *timer = value;
  return value;
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// The callout `id` run on the competitor with the shared run time holding only its pad (-2 when it has none of its
// own); the run time is emptied first.
inline void PadCallout(avatarInst_s* inst, int32_t id) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->flags = avatar::kRunTimeHasPad;
  runTime->pad = part->mode == 1 ? static_cast<uint32_t>(part->padIndex) : kNoPad;
  avatar::avatarCalloutExec(&inst->_callout, id, nullptr, runTime, inst, inst);
}

// An emitter of a slot released, when it has one.
inline void ReleaseEmitter(avatarInst_s* inst, uint32_t slot) {
  uint32_t* ref = &CompetitorOf(inst)->emitterRefs[slot];
  if (*ref == 0) {
    return;
  }
  avatar::avatarEmitterReleaseFromRef(inst, *ref);
  *ref = 0;
}

// An emitter made from the slot's aid at a locator unless the slot already has one.
inline void InsertEmitter(avatarInst_s* inst, uint32_t slot, int32_t locator) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (part->emitterRefs[slot] != 0) {
    return;
  }
  part->emitterRefs[slot] = avatar::avatarEmitterInsertFromAidLocator(inst, part->emitterAids[slot], locator, part->emitterFlags[slot], nullptr, part->emitterScales[slot]);
}

// The racing modes: driven on this box, by another box, by the AI; racing or finished keeps the state blocks copied.
inline bool IsRacing(const entityAvatarPinataCompetitorInst_s* part) {
  return part->mode == 1 || part->mode == 3;
}

// A stats unit let go (its use count lowered, as the original inlines the close).
inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

}  // namespace detip::native::entity::competitor
