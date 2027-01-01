// entity_strategy_pinata_animal_id_peek, native: the Peek strategy: a visitor peeks into the garden from an entry point
// and leaves again by walking through.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr uint32_t kStateApproach = 91;
constexpr uint32_t kStateWalkThrough = 95;
constexpr uint32_t kStateAtEntry = 146;
constexpr uint32_t kStateWait = 151;

// The sub states the approach ends in, by how it ends: 0 or 2, 3, or any other.
constexpr uint32_t kStateApproachedPeek = 145;
constexpr uint32_t kStateApproachedKind3 = 144;
constexpr uint32_t kStateApproachedOther = 147;

constexpr uint32_t kBodyLeaves = 1062;        // body flag: the visitor turns back
constexpr uint32_t kBodyInGarden = 1139;      // body flag
constexpr uint32_t kBodyRunning = 1140;       // body flag
constexpr uint32_t kBodyWalksThrough = 1133;  // body flag

constexpr uint32_t kStrategyIdPeekWait = 1146;
constexpr int32_t kStrategyIdWalkThrough = 1096;
constexpr uint32_t kInterruptMask = 0x10000080;

// The wait goal, as long as the Peek wait's parameters say.
void AddPeekWait(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  const auto* params = reinterpret_cast<const PeekWaitParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdPeekWait));
  const float longest = params->longest;
  const float shortest = params->shortest;
  AddWaitGoal(mind, shortest, longest);
}

}  // namespace

// entityStrategyPinataAnimalIdPeek_meSetSubState(strategy, state): the sub state, and for the walk through the entry
// point whose marker the tag's peek walkthrough names (-1 for none) offered to the walk through strategy; for the
// wait, the wait goal.
void entityStrategyPinataAnimalIdPeek_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = state;
  if (state == static_cast<int32_t>(kStateWalkThrough)) {
    int32_t marker = 0;
    garden::gardenEntryPointGetPeekWalkthroughMarkers(actor->_pinata.tag, &marker, nullptr, nullptr);
    const garden::gardenMain_s* garden = JuiceOf(actor)->garden;
    const int32_t count = garden::gardenMainGetEntryPointCount(garden);
    int32_t index = -1;
    for (int32_t i = 0; i < count; ++i) {
      if (garden::gardenMainGetEntryPointMarker(garden, i) == marker) {
        index = i;
        break;
      }
    }
    BodyFlag(ActorBody(actor), kBodyWalksThrough) = 1;
    strategy->_selectorTryToDoTargets.hubIdx = index;
    entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdWalkThrough, &strategy->_selector);
    strategy->_selectorTryToDoTargets.hubIdx = -1;
  } else if (state == static_cast<int32_t>(kStateWait)) {
    AddPeekWait(strategy, mind);
  }
}
DETIP_NATIVE(sub_824749D0, entityStrategyPinataAnimalIdPeek_meSetSubState);

// entityStrategyPinataAnimalIdPeekTick(strategy): the interrupts handled, then by sub state: approaching, the vertex
// path ticked toward the state its kind ends in; at the entry, turn back (walk through), vanish when neither in the
// garden nor running, else wait; waiting, walk through once interrupted or the wait ran out. Any other state starts
// the approach.
void entityStrategyPinataAnimalIdPeekTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateApproach: {
      const int32_t kind = strategy->_approachGarden.approachMode;
      uint32_t next = kStateApproachedOther;
      if (kind == 0 || kind == 2) {
        next = kStateApproachedPeek;
      } else if (kind == 3) {
        next = kStateApproachedKind3;
      }
      entityStrategyPinataAnimalVertexPathsTickApproach(strategy, next);
      return;
    }
    case kStateAtEntry: {
      actor::actorBodyInst_s* body = ActorBody(actor);
      if (BodyFlag(body, kBodyLeaves) != 0) {
        entityStrategyPinataAnimalIdPeek_meSetSubState(strategy, kStateWalkThrough);
        return;
      }
      if (BodyFlag(body, kBodyInGarden) == 0 && BodyFlag(body, kBodyRunning) == 0) {
        scene::sceneAvatarRemoveInstX(actor);
        return;
      }
      actor::actorMindInst_s* waitMind = Mind(strategy);
      strategy->subState = kStateWait;
      AddPeekWait(strategy, waitMind);
      return;
    }
    case kStateWait:
      if (interrupted == 0 && !GoalListEmpty(mind)) {
        return;
      }
      actor::actorMindGoalListClear(mind);
      entityStrategyPinataAnimalIdPeek_meSetSubState(strategy, kStateWalkThrough);
      return;
    default:
      entityStrategyPinataAnimalVertexPathsInitApproach(strategy);
      return;
  }
}
DETIP_NATIVE(sub_82474838, entityStrategyPinataAnimalIdPeekTick);

}  // namespace detip::native::entity
