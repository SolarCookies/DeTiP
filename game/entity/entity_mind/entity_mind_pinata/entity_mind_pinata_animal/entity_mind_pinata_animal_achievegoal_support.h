#pragma once

// entity mind pinata animal achieve goal, native: what the animal mind's goal files share: the way from the mind to its
// actor, body, pad and stats, the mind's destination, the timers the goals count down and the floor a flyer keeps
// above, each inlined by the original.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/part_offset.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_pending.h"
#include "game/entity/entity_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"

namespace detip::native::entity::animalgoal {

namespace fpu = ml::fpu;

inline constexpr uint32_t kActorPartOffset = PartOffset<actor::actorInst_s>(static_cast<uint32_t>(sizeof(avatar::avatarInst_s)));
inline constexpr uint32_t kPinataActorPartOffset = PartOffset<pinataactor::pinataactorInst_s>(kActorPartOffset + static_cast<uint32_t>(sizeof(actor::actorInst_s)));

inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + kActorPartOffset);
}

inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + kPinataActorPartOffset);
}

using ml::RandomUnit;

// The actor a mind belongs to, its body as the pinata body it is, and the actor's virtual pad.
inline avatar::avatarInst_s* Actor(const actor::actorMindInst_s* mind) {
  return mind->actor;
}

inline avatar::avatarInst_s* Actor(const entityMindPinataAnimalInst_s* mind) {
  return mind->mind.actor;
}

inline entityBodyPinataInst_s* Body(avatar::avatarInst_s* actor) {
  return EntityPinataBodyOf(ActorOf(actor)->body.get());
}

inline pad::padInfo_s* Pad(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->_vpad.pad;
}

// The avatar of a body (its actor body's +0x68).
inline avatar::avatarInst_s* BodyAvatar(const entityBodyPinataInst_s* body) {
  return body->pinataBody.actorBody.actor;
}

// The top of the mind's destination stack (actorMindInstGet, inlined).
inline ml::mlVec* Destination(actor::actorMindInst_s* mind) {
  return &mind->destinationPositionStack[mind->destinationPositionIndex];
}

inline ml::mlVec* Destination(entityMindPinataAnimalInst_s* mind) {
  return Destination(&mind->mind);
}

// The actor's stats (the stats unit of its juice, +0xAD0, and the unit's data), null without a unit. A pinata actor's
// stats are an actor's.
inline stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(unit->common.get()) : nullptr;
}

// The fly around stats of an actor's stats.
inline stats::statsActorMovementFlyAround_s* FlyAroundStats(stats::statsActorCommon_s* stats) {
  return &stats->movement.db.fly.flyAround;
}

// The garden the actor lives in (its juice's, +0xAA8) and the region workspace of the garden's scene (+2824).
inline garden::gardenMain_s* Garden(avatar::avatarInst_s* actor) {
  return PinataActorOf(actor)->juice.garden;
}

inline scene::sceneRegionWorkspace_s* GardenRegions(avatar::avatarInst_s* actor) {
  return &garden::gardenMainGetScene(Garden(actor))->region;
}

// A timer counted down by step when its word is not zero (avatarTimerCountDown, inlined): never below 0, a NaN kept
// (fsel). The original tests the word, so a timer of -0 counts down too.
inline float CountDown(float& timer, float step) {
  if (std::bit_cast<uint32_t>(timer) != 0) {
    const float left = timer - step;
    timer = std::max(left, 0.0f);
  }
  return timer;
}

// The lowest a flyer goes: the floor the body's first hit result found (0 when it found none), never below -2.95.
inline constexpr float kLowestHeight = std::bit_cast<float>(0xC03CCCCDu);  // -2.95 (0x821611F0)

inline float BodyFloorY(const entityBodyPinataInst_s* body) {
  const hit::HitResult_s& floor = body->pinataBody.actorBody._hit.hitResults[0].result;
  return floor.isValid != 0 ? floor.point.y : 0.0f;
}

inline float FlightFloor(const entityBodyPinataInst_s* body) {
  const float ground = BodyFloorY(body);
  return std::max(ground, kLowestHeight);
}

// The pinata body's flag byte (one byte per flag from +1040).
inline uint8_t PinataFlag(const entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

// The actor body's flag bits 56 and 57 (actorBodyFlagIsSet, inlined: byte 7 of the flag bits).
inline uint8_t ActorBodyFlagByte7(const entityBodyPinataInst_s* body) {
  return body->pinataBody.actorBody._flag.bitArray.base[7];
}

// A goal as the goal type it is.
template <typename Goal>
inline Goal* As(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

}  // namespace detip::native::entity::animalgoal
