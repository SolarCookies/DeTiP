#pragma once

// pinataactor, native: what the native pinata actor files share: the pinata actor's own part of an instance and of its
// parameters, found after the actor's (as the actor's follows the avatar's); the body and mind as the entity objects
// they are in the game; the local test of an object, the scenes of the scene workspace's units, the garden's triggers
// and the message word access the original inlines everywhere.

#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_message_support.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::pinataactor {

// Where the pinata actor's own part starts in its instance (guest +0xAA0) and in its parameters (guest +0x3E8).
inline uint32_t PinataActorPartOffset() {
  return PartOffset<pinataactorInst_s>(actor::ActorInstanceSize());
}

inline uint32_t PinataActorParamsPartOffset() {
  return PartOffset<pinataactorParams_s>(actor::ActorParamsSize());
}

// A pinata actor's instance and parameter sizes (4464 and 1288 bytes on the guest).
inline uint32_t PinataActorInstanceSize() {
  return PinataActorPartOffset() + static_cast<uint32_t>(sizeof(pinataactorInst_s));
}

inline uint32_t PinataActorParamsSize() {
  return PinataActorParamsPartOffset() + static_cast<uint32_t>(sizeof(pinataactorParams_s));
}

// The pinata actor's own part of an actor, and its own part of the actor's parameters.
inline pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PinataActorPartOffset());
}

inline const pinataactorInst_s* PinataActorOf(const avatar::avatarInst_s* actor) {
  return reinterpret_cast<const pinataactorInst_s*>(reinterpret_cast<const uint8_t*>(actor) + PinataActorPartOffset());
}

inline pinataactorParams_s* PinataActorParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<pinataactorParams_s*>(reinterpret_cast<uint8_t*>(params) + PinataActorParamsPartOffset());
}

inline const pinataactorParams_s* PinataActorParamsOf(const obj::objParams_s* params) {
  return reinterpret_cast<const pinataactorParams_s*>(reinterpret_cast<const uint8_t*>(params) + PinataActorParamsPartOffset());
}

// A body as the pinata body it is.
inline pinataactorBodyInst_s* PinataBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactorBodyInst_s*>(body);
}

// A pinata actor's body and mind as the entity objects they are in the game (an entity pinata body and mind, whose
// first parts are the actor's), for the entity module's accessors.
inline entity::entityBodyPinataInst_s* EntityBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

inline entity::entityMind_s* EntityMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entity::entityMind_s*>(mind);
}

// The stats data of the pinata actor's own juice (its stats unit, guest actor +0xAD0), null without a unit.
inline stats::statsCommon_s* OwnJuiceStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// objIdIsLocal on an object's game id (its key and save, guest +22 and +24): 0xFFFFFFFF when this box owns it. The
// original tests the answer's low byte.
inline uint32_t IdIsLocal(const avatar::avatarInst_s* inst) {
  const obj::gameIdComplete_s& id = actor::AsObj(inst)->_id.complete;
  return obj::objIdIsLocal(id.key, id.save);
}

using avatar::IsLocal;

// The scene of the first of the scene workspace's units in a state (its appSceneId_e), null when none is (the units'
// loop the original inlines). The active scene is the one in state 1.
inline constexpr uint32_t kSceneUnits = 5;
inline constexpr int32_t kSceneStateActive = 1;

using app::appSceneGetSceneInState;

inline app::appScene_s* ActiveScene() {
  return appSceneGetSceneInState(kSceneStateActive);
}

// The garden's trigger system of a scene: the pinata workspace's garden, and its triggers.
inline scene::scenePinataTriggerWorkspace_s* SceneTriggers(const app::appScene_s* scene) {
  return garden::gardenMainGetTriggers(scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene)));
}

// The words of a message after its id.
inline pinataactorMsgWords_s* AsWords(obj::objMsg_s* msg) {
  return reinterpret_cast<pinataactorMsgWords_s*>(msg);
}

// The pinata scene's tick counters (scenePinataGetTickCounters): the mate check's at +3, the tick slot's at +11.
inline constexpr uint32_t kSceneCounterMate = 3;
inline constexpr uint32_t kSceneCounterTick = 11;

// The bits of a game id at the start of a live message, and the state of a cursor's marker that lets it take a pinata.
inline constexpr uint32_t kGameIdBits = 21;
inline constexpr int32_t kMarkerReady = 4;

// The A* nodes a gate's panels give a path through it.
inline constexpr uint32_t kGatePathNodes = 4;

}  // namespace detip::native::pinataactor
