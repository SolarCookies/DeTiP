#pragma once

// entity mind pinata animal, native: what the animal mind's files share: the mind and its actor's parts, the stats the
// original reads through a juice, the timer step, random number and load balance keys it inlines, and the serialise
// steps of its _Serialise functions.
//
// The actor's own part of an actor and the pinata actor's part (game/actor/actor_support.h and
// game/pinataactor/pinataactor_support.h have them) are found here the same way: those headers bring in actor_pending.h
// and pinataactor_pending.h, whose forward declarations of the scene's workspaces clash with game/scene/scene_types.h,
// which these files need. When those pending headers drop them, these helpers can go back to the shared ones.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native_ptr.h"
#include "core/part_offset.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pending.h"
#include "game/entity/entity_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

// The actor's own part of an actor (guest +0x960, after the avatar part) and the pinata actor's (guest +0xAA0, after
// the actor's), as game/actor/actor_support.h and game/pinataactor/pinataactor_support.h find them.
inline uint32_t AnimalActorPartOffset() {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s sizes{};
    avatar::avatar_meGetSize(&sizes);
    return PartOffset<actor::actorInst_s>(sizes.instance);
  }();
  return offset;
}

inline actor::actorInst_s* ActorPart(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + AnimalActorPartOffset());
}

inline avatar::avatarInst_s* ActorOfPart(actor::actorInst_s* part) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(part) - AnimalActorPartOffset());
}

inline pinataactor::pinataactorInst_s* PinataActorPart(avatar::avatarInst_s* actor) {
  const uint32_t actorEnd = AnimalActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s));
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(actorEnd));
}

using avatar::IsLocal;

// A message sent through the avatar's class (its objFunc_s message slot), the handler's answer returned.
inline uint32_t SendAvatarMsg(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  obj::objInst_s* const inst = &avatar->objectInstance;
  return inst->func->message(inst, msg);
}

// The calling thread's global random number stepped once, as a float in [0, 1) (the original inlines the step).
inline float AnimalRandomUnit() {
  return ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
}

// The actor the mind belongs to (the mind's +104), its body as the pinata body it is, and its scene.
inline avatar::avatarInst_s* AnimalActor(const entityMindPinataAnimalInst_s* mind) {
  return mind->mind.actor;
}

inline entityBodyPinataInst_s* AnimalBody(const entityMindPinataAnimalInst_s* mind) {
  return EntityPinataBodyOf(ActorPart(mind->mind.actor)->body.get());
}

// A flag byte of a pinata body (the pinata actor body's flags, one byte each from +1040).
inline uint8_t& PinataBodyFlag(entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

inline uint8_t PinataBodyFlag(const entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

// The animal mind as the actor mind it starts with.
inline actor::actorMindInst_s* MindOf(entityMindPinataAnimalInst_s* mind) {
  return &mind->mind;
}

// The scene's pinata game workspace (the scene's +0x4A00).
inline scene::sceneMainPinataWorkspace_s* PinataGame(const app::appScene_s* scene) {
  return scene->game;
}

using pinatajuice::JuiceOf;

// A juice's stats (pinataobjGetStats and pinataactorGetStats, inlined): the stats unit's data, null when there is no
// juice, no stats unit or no data. An actor's are a statsActorAnimal_s.
inline const stats::statsActorAnimal_s* JuiceStats(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorAnimal_s>(juice->statsUnit->common.get());
}

// The actor's own juice (the pinata actor part's, the actor's +0xAA0) and its stats.
inline pinatajuice::pinatajuiceInst_s* ActorJuice(avatar::avatarInst_s* actor) {
  return &PinataActorPart(actor)->juice;
}

inline const stats::statsActorAnimal_s* ActorStats(avatar::avatarInst_s* actor) {
  return JuiceStats(ActorJuice(actor));
}

// Without stats the original reads its stats fields from guest memory near address 0, which holds zero: these read
// the field, or zero.
inline const stats::statsActorCommon_s* CommonStats(const stats::statsActorAnimal_s* stats) {
  return stats != nullptr ? &stats->actorCommon : nullptr;
}

template <typename Read>
inline auto StatOrZero(const stats::statsActorAnimal_s* stats, Read read) -> decltype(read(stats)) {
  return stats != nullptr ? read(stats) : decltype(read(stats)){};
}

// avatarTimerCountDown, inlined: the timer less the step, 0 once it would be at or below 0 (fsel: a NaN stays). The new
// value.
inline float CountDown(float& timer, float step) {
  const float remaining = timer - step;
  timer = std::max(remaining, 0.0f);
  return timer;
}

// The original's test of a float as a word: set unless its bits are all clear (-0.0 counts as set).
inline bool WordIsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// sceneMainPinataLoadBalanceGetNewKey, inlined: a key not given yet (0) takes the context's next key from the pinata
// game's counters (its flags), which run 1 to 127 and wrap to 1.
inline void GetNewLoadBalanceKey(avatar::avatarInst_s* actor, uint8_t* key, uint32_t context) {
  constexpr uint32_t kLastKey = 127;
  uint8_t* const counters = PinataGame(actor->scene)->flags;
  if (*key != 0) {
    return;
  }
  *key = counters[context];
  const uint32_t next = (static_cast<uint32_t>(counters[context]) + 1u) & 0xFFu;
  counters[context] = static_cast<uint8_t>(next);
  if (next > kLastKey) {
    counters[context] = 1u;
  }
}

// The serialise steps (stage 1 game/actor/actor_serialise.h): a member structure between a begin and an end, `body`
// in between (run only when the begin succeeds); a failed begin or end clears the member's `size` bytes on a read and
// fails the stream.
template <typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// The structure type id of an unregistered sub structure (the sub structure macro's).
inline constexpr uint32_t kNodeSubStructure = 19;

// A sub structure (node type 19, not registered) whose end is not checked: only a failed begin fails it.
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kNodeSubStructure, 0) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// The structure's size, unless it already has one: the native size of what is being serialised.
inline void SetSize(serialise::serialiseStream_s* stream, uint32_t size) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, size);
}

}  // namespace detip::native::entity
