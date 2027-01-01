// entity mind pinata animal message, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_message.cpp): the animal mind's messages, and forgetting an
// avatar that leaves.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_message.h"

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind.h"
#include "game/astar/astar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_stuck.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::entity {

namespace {

// objMsg_e (retail) of the messages the animal mind handles.
constexpr uint32_t kMsgPostSerialise = 7;
constexpr uint32_t kMsgAnimationEvent = 11;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgActorPostSerialise = 110;
constexpr uint32_t kMsgAvatarExchanged = 159;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgAvatarUnpacking = 316;
constexpr uint32_t kMsgAvatarUnpacked = 317;
constexpr uint32_t kMsgSetWillCrossExterior = 476;  // +4 zero: the animal may cross the exterior surfaces
constexpr uint32_t kMsgGetTrapNodes = 539;          // answered at +4

// 539: the trapped tracking's node list, answered at +4 (name proposed).
struct entityMsgTrapNodes_s {
  obj::objMsg_s msg;
  Ptr<astar::aStarNodeList_s> trapNodes;
};

// The gate anim events (75 and 76) tell the gates.
constexpr int32_t kAnimEventGateFirst = 75;
constexpr int32_t kAnimEventGateLast = 76;

// entityMindPinataAnimalGateInst_s.state, and the actions a gate is sent.
constexpr int32_t kGateStateClosed = 3;
constexpr int32_t kGateStateStandingOpen = 4;
constexpr int32_t kGateStateOpening = 5;
constexpr uint32_t kActionGateOpen = 24;   // the action that opens a closed gate
constexpr uint32_t kActionGateClose = 25;  // the action that closes an open one
constexpr uint32_t kActionFlagAll = 255;

// A fence avatar is of kind 13 (its pinata tag class); the avatar kinds that may stay out of the garden, 0 and 2.
constexpr uint32_t kKindFence = 13;
constexpr uint32_t kKindAnimal = 0;
constexpr uint32_t kKindNoMap = 2;

// pinataactorBody flag 80 (+0x460): the pinata wants to live in the garden.
constexpr uint32_t kFlagWantResident = 80;

// The scene's load balance contexts of the mind's two keys.
constexpr uint32_t kLoadBalanceTrapped = 1;
constexpr uint32_t kLoadBalanceMind = 17;

// The memory kinds (1 to 8) a removed avatar is forgotten from.
constexpr int32_t kMemoryKindFirst = 1;
constexpr int32_t kMemoryKindEnd = 9;

void GetNewLoadBalanceKeys(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* actor) {
  GetNewLoadBalanceKey(actor, &mind->_trapped.loadBalanceKey, kLoadBalanceTrapped);
  GetNewLoadBalanceKey(actor, &mind->loadBalanceKey, kLoadBalanceMind);
}

// entityMindPinataAnimalGatesSendMessages, inlined: every gate the mind holds that stands closed (3) or open (4) and is
// not a sub gate is sent the action that opens or closes it; each of them is then opening (5).
void meSendGateMessages(entityMindPinataAnimalInst_s* mind) {
  support::supportPinataActionExec_s action;
  const uint8_t* const end = mind->_gates.gateList.top;
  for (uint8_t* cursor = mind->_gates.gateList.base; cursor < end; cursor += sizeof(entityMindPinataAnimalGateInst_s)) {
    entityMindPinataAnimalGateInst_s* const gate = reinterpret_cast<entityMindPinataAnimalGateInst_s*>(cursor);
    action.action = 0;
    action.unknown_04 = 0;
    action.unknown_08 = 0;
    const int32_t state = gate->state;
    if (state != kGateStateClosed && state != kGateStateStandingOpen) {
      continue;
    }
    if (gate->isSub == 0) {
      action.action = state == kGateStateClosed ? kActionGateOpen : kActionGateClose;
      action.unknown_0C = 1;
      support::meSendActionExecuteMessageWithTrigger(gate->gate, &action, nullptr, 0, kActionFlagAll, 0u);
    }
    gate->state = kGateStateOpening;
  }
}

// entityMindPinataAnimalTrappedOnSceneInsert and the scene insert's set up, inlined: the trapped tracking's two node
// lists from the new scene's A*, the actor's path object given an A* search when it has none, the animal unwilling to
// cross reluctant surfaces, and its surface costs adjusted with no boundary crossing (and crossing the exterior only
// for an actor of kind 0 or 2 whose body flag 80 is clear). A missing path object makes the original write the search
// at guest address 32; natively it is skipped.
void meOnSceneInsert(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* actor, app::appScene_s* scene) {
  entityMindPinataAnimalIMapOnSceneInsert(mind);
  astar::aStarData_s* const aStar = scene->aStar.data;
  mind->_trapped.trapNodes = astar::aStarNodeListAlloc(aStar);
  mind->_trapped.overcrowdNodes = astar::aStarNodeListAlloc(aStar);
  scene::scenePathObject_s* const pathObject = actor->_pathObject.pathObject;
  if (pathObject == nullptr || pathObject->aStarInstance == nullptr) {
    app::appScene_s* const actorScene = actor->scene;
    astar::aStarData_s* const aStarData = actorScene->aStar.data;
    if (aStarData != nullptr) {
      const int32_t nodes = aStarData->numberOfNodes;
      astar::aStarNodeInst_s* const nodeInstances = actorScene->aStar.nodes;
      astar::aStarInst_s* const inst = static_cast<astar::aStarInst_s*>(gl::glMemAllocCleared(sizeof(astar::aStarInst_s)));
      if (inst != nullptr) {
        astar::aStarInstInitialiseForData(inst, nodeInstances, aStarData, nodes);
        if (pathObject != nullptr) {
          pathObject->aStarInstance = inst;
        }
      }
    }
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  avatar::avatarInst_s* const mindActor = AnimalActor(mind);
  uint32_t allowed = 1;
  const uint32_t kind = mindActor->_pinata.tagClass;
  if (kind == kKindAnimal || kind == kKindNoMap) {
    const actor::actorBodyInst_s* const body = ActorPart(mindActor)->body;
    if (body != nullptr) {
      allowed = PinataBodyFlag(EntityPinataBodyOf(body), kFlagWantResident);
    }
  }
  entityMindPinataAnimal_meAdjustSurfaceCosts(mind, mind->willCrossReluctantSurfaces, 0, allowed == 0 ? 1u : 0u);
}

// meAvatarRemoved(mind, avatar): an avatar leaving the scene is forgotten: no longer the animal's target
// (entityMindPinataAnimalInstSetTargetAvatar, inlined), its memories of every kind (1 to 8) unlinked and freed
// (supportPinataMemoryAvatarRemoved, inlined), and a gate fence taken out of the animal's gates
// (entityMindPinataAnimalGatesReleaseControlOfGate, inlined).
void meAvatarRemoved(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar) {
  if (mind->targetAvatar == avatar) {
    mind->targetAvatar = nullptr;
  }
  for (int32_t kind = kMemoryKindFirst; kind < kMemoryKindEnd; ++kind) {
    actor::actorMindPinataMemory_s* memory = support::supportPinataMemoryGetFirstMemory(MindOf(mind), kind);
    while (memory != nullptr) {
      if (memory->avatar != avatar) {
        memory = support::supportPinataMemoryGetNextMemory(memory, kind);
        continue;
      }
      actor::actorMindPinataMemory_s* const removed = memory;
      memory = support::supportPinataMemoryGetNextMemory(removed, kind);
      ds::dsLinkedListNode_s& link = removed->_memory.link;
      ds::dsLinkedListNode_s* const previous = link.prevPtr;
      if (previous != nullptr) {
        previous->nextPtr = link.nextPtr;
      }
      ds::dsLinkedListNode_s* const next = link.nextPtr;
      if (next != nullptr) {
        next->prevPtr = link.prevPtr;
      }
      link.prevPtr = nullptr;
      link.nextPtr = nullptr;
      gl::glMemFree(removed);
    }
  }
  if (avatar->_pinata.tagClass != kKindFence) {
    return;
  }
  // supportPinataFenceIsGate: the fence's stats say it is a gate.
  if (entityAvatarPinataFenceGetStatsIsGate(avatar) == 0) {
    return;
  }
  const uint8_t* const top = mind->_gates.gateList.top;
  for (uint8_t* cursor = mind->_gates.gateList.base; cursor < top; cursor += sizeof(entityMindPinataAnimalGateInst_s)) {
    if (reinterpret_cast<entityMindPinataAnimalGateInst_s*>(cursor)->gate == avatar) {
      ds::dsList2RemoveBlockQuick(&mind->_gates.gateList, cursor);
      return;
    }
  }
}
DETIP_NATIVE(sub_82397E80, meAvatarRemoved);

}  // namespace

// _entityMindPinataAnimalMessageHandler(mind, msg): the animal mind's messages, after its stuck tracking has seen them:
// load balance keys after a serialise or scene insert (which also sets up the trapped tracking and the path object's
// A*), the gates told on a gate anim event, the influence map set up again after the actor's serialise, the exchanged
// avatar forgotten as the target, a removed avatar forgotten everywhere, the exterior surfaces' costs, and the trap
// nodes handed out. Every message then goes on to the actor mind's handler; the original returns that handler's r3,
// which the native handler (a void function) has none of, so the answer is 0 as the actor mind's own slot gives.
uint32_t _entityMindPinataAnimalMessageHandler(actor::actorMindInst_s* mind, obj::objMsg_s* msg) {
  entityMindPinataAnimalInst_s* const animal = EntityAnimalMindOf(mind);
  avatar::avatarInst_s* const actor = mind->actor;
  _entityMindPinataAnimalStuckMessageHandler(animal, msg);
  switch (msg->id) {
    case kMsgPostSerialise:
      GetNewLoadBalanceKeys(animal, actor);
      break;

    case kMsgAnimationEvent: {
      const int32_t type = reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg)->event->eventId;
      if (type >= kAnimEventGateFirst && type <= kAnimEventGateLast) {
        meSendGateMessages(animal);
      }
      break;
    }

    case kMsgSceneInsert:
      meOnSceneInsert(animal, actor, reinterpret_cast<const actor::actorMsgScene_s*>(msg)->scene);
      GetNewLoadBalanceKeys(animal, actor);
      break;

    case kMsgActorPostSerialise:
      entityMindPinataAnimalIMapOnSceneInsert(animal);
      break;

    case kMsgAvatarExchanged:
      if (animal->targetAvatar == reinterpret_cast<const entityMsgAvatar_s*>(msg)->avatar) {
        animal->targetAvatar = nullptr;
      }
      break;

    case kMsgAvatarRemoved:
    case kMsgAvatarUnpacking:
    case kMsgAvatarUnpacked:
      meAvatarRemoved(animal, reinterpret_cast<const entityMsgAvatar_s*>(msg)->avatar);
      break;

    case kMsgSetWillCrossExterior: {
      // entityMindPinataAnimalInstSetWillCrossExteriorSurface, inlined.
      const uint32_t keepOff = reinterpret_cast<const actor::actorMsgAnswer_s*>(msg)->answer;
      const uint32_t boundary = entityMindPinataAnimalInstGetWillCrossBoundarySurface(animal);
      entityMindPinataAnimal_meAdjustSurfaceCosts(animal, animal->willCrossReluctantSurfaces, boundary, keepOff == 0 ? 1u : 0u);
      break;
    }

    case kMsgGetTrapNodes:
      reinterpret_cast<entityMsgTrapNodes_s*>(msg)->trapNodes = animal->_trapped.trapNodes;
      break;

    default:
      break;
  }
  actor::_actorMindMessageHandler(mind, msg);
  return 0;
}
DETIP_NATIVE(sub_823974B0, _entityMindPinataAnimalMessageHandler);

}  // namespace detip::native::entity
