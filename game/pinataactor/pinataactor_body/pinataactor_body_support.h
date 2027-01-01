#pragma once

// pinataactor body, native: what the native pinata body files share: the constants they load, the body as the actor
// body it is, the actor's own parts, and the patterns the original inlines (the local test of an actor, a stats unit's
// data).

#include <cstdint>

#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_support.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_body_pending.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats_types.h"

namespace detip::native::pinataactor {

// The pinata body as the actor body it starts with, and an actor body as the pinata body it is (the classes that use
// these functions make pinata bodies).
inline actor::actorBodyInst_s* AsActorBody(pinataactorBodyInst_s* body) {
  return &body->actorBody;
}

inline pinataactorBodyInst_s* AsPinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactorBodyInst_s*>(body);
}

// The body's actor, and the actor body the actor has (its +0x970), null for none.
inline avatar::avatarInst_s* ActorOfBody(const pinataactorBodyInst_s* body) {
  return body->actorBody.actor;
}

inline actor::actorBodyInst_s* ActorBodyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

// The actor body's flag bits (its _flag.bitArray's base; the stage 1 files call it the hit record).
inline uint8_t* FlagBits(actor::actorBodyInst_s* body) {
  return body->_flag.bitArray.base;
}

// objIdIsLocal on an object's game id as the original leaves it (its low byte is -1 when this box owns the object).
inline uint32_t LocalAnswer(const obj::objInst_s* inst) {
  return obj::objIdIsLocal(inst->_id.complete.key, inst->_id.complete.save);
}

inline bool IsLocalAnswer(uint32_t answer) {
  return static_cast<int8_t>(answer) == -1;
}

// The stats data of the pinata actor's own juice (its stats unit at +0xAD0), null without one.
inline const stats::statsCommon_s* ActorStats(const avatar::avatarInst_s* actor) {
  const stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The stats data of the juice the avatar points at (its +120, then the juice's stats unit), null along the way.
inline const stats::statsCommon_s* JuiceStats(const avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice == nullptr) {
    return nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The body as the entity pinata body that extends it in the game (the happy and sweet and sour meters are its).
inline entity::entityBodyPinataInst_s* AsEntityBody(pinataactorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

}  // namespace detip::native::pinataactor
