#pragma once

// entity scenecontrol pinata mate, native: what the mate, meet and house interior controllers (group 3) share beyond
// entity_scenecontrol_pinata_common.h: an actor's strategy, mind and body as the entity objects they are, the goal list
// pieces the original inlines, and the sub structure serialise step whose end is not checked.

#include <cstdint>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_pending.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

using AnimalStrategy = entity::entityStrategyPinataAnimalInst_s;

// An actor's strategy (+2408), mind (+2412) and body (+2416), and the strategy as the entity pinata animal strategy it
// is in the game.
inline actor::actorStrategyInst_s* StrategyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->strategy;
}

inline AnimalStrategy* AnimalStrategyOf(actor::actorStrategyInst_s* strategy) {
  return reinterpret_cast<AnimalStrategy*>(strategy);
}

inline AnimalStrategy* AnimalStrategyOf(avatar::avatarInst_s* actor) {
  return AnimalStrategyOf(StrategyOf(actor));
}

inline actor::actorStrategyInst_s* ActorStrategyOf(AnimalStrategy* strategy) {
  return reinterpret_cast<actor::actorStrategyInst_s*>(strategy);
}

inline actor::actorMindInst_s* MindOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->mind;
}

inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

inline entity::entityBodyPinataAnimalInst_s* EntityBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(body);
}

inline entity::entityMindPinataAnimalInst_s* AnimalMindOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(MindOf(actor));
}

inline pinataactor::pinataactorBodyInst_s* PinataBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

// The mating feeling (11) of an animal body cleared, networked (entityBodyPinataAnimalFeelingsClear(body, body +2592,
// 11, 1)).
inline void ClearMatingFeeling(actor::actorBodyInst_s* body) {
  entity::entityBodyPinataAnimalInst_s* const entityBody = EntityBodyOf(body);
  entity::entityBodyPinataAnimalFeelingsClear(entityBody, entity::entityBodyGetFeelings(entityBody), 11, 1);
}

// Whether a mind has goals left (its goal list's first goal, +168).
inline bool MindHasGoals(const actor::actorMindInst_s* mind) {
  return mind->_goal.sentinel.nextPtr.get() != nullptr;
}

// A goal linked in after the mind's current goal (+176), and made the current one, as the original inlines it.
inline void InsertGoalAfterCurrent(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  ds::dsLinkedListNode_s* const node = &goal->link;
  ds::dsLinkedListNode_s* const head = mind->_goal.current;
  ds::dsLinkedListNode_s* const next = head->nextPtr;
  head->nextPtr = node;
  node->prevPtr = head;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
  mind->_goal.current = node;
}

// A goal 38 at the end of the mind's goals that runs a state transition by name.
inline void AddTransition(actor::actorMindInst_s* mind, const char* transition) {
  auto* const goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, transition);
}

// A member structure whose end is not checked (the sub structure macro): only a failed begin fails it, clearing `size`
// bytes of a read.
template <typename T, typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure through its own serialiser, its end checked (stage 1 SerialiseMember), the serialiser's result
// ignored.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, int32_t (*serialiser)(serialise::serialiseStream_s*, T*)) {
  serialise::RWStructure(stream, member, name, nodeType, registerPointer, serialiser);
}

}  // namespace detip::native::entity::scenecontrol
