// entity_strategy_pinata_animal_id_walkthrough, native: a visitor walks through the garden along its entry point
// markers, with the peek strategy's Release the linker placed here.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kStateWalk = 91;
constexpr int32_t kStateAtEntry = 146;
constexpr int32_t kStateWarped = 164;
constexpr uint32_t kInterruptMask = 0x10000080;
constexpr int32_t kStrategyLeave = 1096;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyStays = 1139;
constexpr uint32_t kBodyRunning = 1140;
constexpr uint32_t kBodyLeaving = 1133;

// meFinished(strategy): the walk is over: the actor leaves (strategy 1096) by the way point of its entry marker (-1
// when no way point has it).
void meFinished(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  int32_t marker = 0;
  garden::gardenEntryPointGetPeekWalkthroughMarkers(actor->_pinata.tag, 0, 0, &marker);
  garden::gardenMain_s* garden = ActorGarden(actor);
  const int32_t count = garden::gardenWayPointsGetCount(garden);
  int32_t index = -1;
  for (int32_t i = 0; i < count; ++i) {
    if (garden::gardenWayPointsGetMarker(garden, i) == marker) {
      index = i;
      break;
    }
  }
  ActorBodyFlag(actor, kBodyLeaving) = 1;
  strategy->_selectorTryToDoTargets.hubIdx = index;
  TryToDo(strategy, kStrategyLeave);
  strategy->_selectorTryToDoTargets.hubIdx = -1;
}
DETIP_NATIVE(sub_824A22D8, meFinished);

}  // namespace

// entityStrategyPinataAnimalIdWalkthroughStart(strategy) (name proposed, 824A2148 has none in IDA): onto the walk's
// vertex path; without one the actor leaves the scene (unless it is in the delete list already).
void entityStrategyPinataAnimalIdWalkthroughStart(entityStrategyPinataAnimalInst_s* strategy) {
  const Ptr<ds::dsHandleUnit_s> path = strategy->_approachGarden.handle;
  ds::dsHandleUnit_s* const handle = path;
  if (entityStrategyPinataAnimalVertexPathsGetOnSpecific(strategy, &handle, static_cast<uint32_t>(strategy->_approachGarden.approachMode), 1, &strategy->_approachGarden.finalDestination) != 0) {
    strategy->subState = kStateWalk;
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->deleteListNode.prevPtr != nullptr) {
    return;
  }
  scene::meRecursiveRemove(actor->tickTreeNode.childPtr, actor);
  scene::meRemoveInst(actor);
}
DETIP_NATIVE(sub_824A2148, entityStrategyPinataAnimalIdWalkthroughStart);

// entityStrategyPinataAnimalIdPeekRelease(strategy): sub state cleared and the way point hub released.
void entityStrategyPinataAnimalIdPeekRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = 0;
  garden::gardenWayPointsFinishedWithHub(ActorGarden(actor), actor->objectInstance._id.complete.id);
}
DETIP_NATIVE(sub_824A21D8, entityStrategyPinataAnimalIdPeekRelease);

// entityStrategyPinataAnimalIdWalkthroughTick(strategy): interrupts handled; the approach goes on to its end (145 for
// a path of kind 0 or 2, 144 for kind 3, else 147); at the entry a visitor that neither stays nor runs is warped to
// the path's end (164), and a finished walk leaves; any other sub state starts the approach.
void entityStrategyPinataAnimalIdWalkthroughTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  switch (strategy->subState) {
    case kStateWalk: {
      const int32_t kind = strategy->_approachGarden.approachMode;
      uint32_t next = 147;
      if (kind == 0 || kind == 2) {
        next = 145;
      } else if (kind == 3) {
        next = 144;
      }
      entityStrategyPinataAnimalVertexPathsTickApproach(strategy, next);
      return;
    }
    case kStateAtEntry: {
      actor::actorBodyInst_s* body = ActorBody(actor);
      if (BodyFlag(body, kBodyStays) == 0 && BodyFlag(body, kBodyRunning) == 0) {
        strategy->subState = kStateWarped;
        support::supportPinataActorPosWarp(Actor(strategy), &strategy->_approachGarden.finalDestination);
        return;
      }
      meFinished(strategy);
      return;
    }
    case kStateWarped:
      meFinished(strategy);
      return;
    default:
      entityStrategyPinataAnimalVertexPathsInitApproach(strategy);
      return;
  }
}
DETIP_NATIVE(sub_824A21F0, entityStrategyPinataAnimalIdWalkthroughTick);

}  // namespace detip::native::entity
