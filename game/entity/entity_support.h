#pragma once

// entity, native: what the native entity files share (stage 1 game/entity/entity_support.h). The entity classes are
// actor classes, so their files use the actor and pinata actor helpers (game/actor/actor_support.h,
// game/pinataactor/pinataactor_support.h): the actor's and pinata actor's own parts of an avatar, the class table
// pattern, the message send through an object's class and the inlined random number. This header adds the ways from
// one entity part to another.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

// The body a state runs on, as the pinata body it is.
inline entityBodyPinataInst_s* StateBody(actor::actorStateInst_s* state) {
  return EntityPinataBodyOf(state->body.get());
}

// The actor (as its avatar) a body, mind, state or move controller belongs to.
inline avatar::avatarInst_s* BodyActor(const actor::actorBodyInst_s* body) {
  return body->actor;
}

inline avatar::avatarInst_s* BodyActor(const entityBodyPinataInst_s* body) {
  return body->pinataBody.actorBody.actor;
}

inline avatar::avatarInst_s* MindActor(const actor::actorMindInst_s* mind) {
  return mind->actor;
}

inline avatar::avatarInst_s* StateActor(const actor::actorStateInst_s* state) {
  return state->body->actor;
}

// The parts of an actor (its own part's body, mind and strategy pointers), as the entity parts they are.
inline entityBodyPinataInst_s* ActorEntityBody(avatar::avatarInst_s* actor) {
  return EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
}

inline entityBodyPinataAnimalInst_s* ActorAnimalBody(avatar::avatarInst_s* actor) {
  return EntityAnimalBodyOf(actor::ActorOf(actor)->body.get());
}

inline entityMindPinataAnimalInst_s* ActorAnimalMind(avatar::avatarInst_s* actor) {
  return EntityAnimalMindOf(actor::ActorOf(actor)->mind.get());
}

// A body flag byte of a pinata body (pinataactorBody's flags, one byte each from +1040).
inline uint8_t& BodyFlag(entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

inline uint8_t BodyFlag(const entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

// A state's own instance structure (an actorStateInst_s first) as the state object it is, and back.
template <typename StateInst>
inline StateInst* StateOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<StateInst*>(state);
}

template <typename StateInst>
inline StateInst* StateOf(obj::objInst_s* inst) {
  return reinterpret_cast<StateInst*>(inst);
}

}  // namespace detip::native::entity
