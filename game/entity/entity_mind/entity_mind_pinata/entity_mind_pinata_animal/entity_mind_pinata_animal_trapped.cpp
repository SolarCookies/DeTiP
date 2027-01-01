// entity mind pinata animal trapped, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.cpp): whether an animal is trapped or overcrowded: the A*
// nodes it can still reach.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"

#include <algorithm>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/imap/imap.h"
#include "game/scene/scene_region.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

namespace {

constexpr int32_t kTrapCountDownStart = 3;

// The avatar kind (its pinata tag class) that crosses reluctant surfaces while its trap is tested.
constexpr uint32_t kKindNoMap = 2;

// pinataactorBody flags (a byte each from +0x410).
constexpr uint32_t kFlagTrapped = 54;         // +0x446: the animal is trapped
constexpr uint32_t kFlagTrapImmune = 87;      // +0x467
constexpr uint32_t kFlagTrapped2 = 86;        // +0x466
constexpr uint32_t kFlagCanBeTrapped = 99;    // +0x473: also keeps the trapped flags of an animal never trapped

// pinatajuiceRuntime_s.hasFlagsTo: the juice has the asset that turns the trap check off.
constexpr uint32_t kJuiceNoTrapCheck = 2;

// The tag that can never be trapped.
constexpr int32_t kTagWildcardBlocked = 402;

// The garden's region (kind 3), the share of the garden's nodes a trap may hold, and the surface units over what the
// animal needs that it is not overcrowded with.
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kSurfaceUnitsMargin = 50;

// The trapped test runs on the scene ticks whose low 7 bits match the mind's key.
constexpr uint32_t kLoadBalanceMask = 0x7F;

// aStarNodeData_s.flags2: the node is one of the trap's free nodes (its scratch bit).
constexpr uint8_t kNodeCounted = 1u << astar::kNodeScratchShift;

// The guest address saves give the count callback (serialise_functionaddress.cpp).
constexpr uint32_t kCountNodesCBAddress = 0x82399DA8;

// The free surface units the animal needs (its stats' +0x578), 0 without stats, what the original reads from low guest
// memory.
uint32_t RequiredFreeSurfaceUnits(avatar::avatarInst_s* actor) {
  const stats::statsActorAnimal_s* const stats = JuiceStats(JuiceOf(actor));
  return stats != nullptr ? stats::statsActorGetRequiredFreeSurfaceUnits(&stats->actorCommon) : 0u;
}

// The A* node of a node list entry (the node's index shifted left one) in the graph.
astar::aStarNodeData_s* EntryNode(const astar::aStarData_s* graph, const uint8_t* entry) {
  const uint32_t index = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(entry)) >> 1;
  return reinterpret_cast<astar::aStarNodeData_s*>(graph->nodes + index * graph->nodeStride);
}

// The handle's entry in the imap system's map table (its maps' data list): a use count and the map.
imap::imapSystemMapEntry_s* MapEntry(uint32_t handle) {
  const ds::dsList_s* const table = imap::imapSystemGetWorkspace()->maps->dataList;
  return reinterpret_cast<imap::imapSystemMapEntry_s*>(table->base + handle * table->blockSize);
}

// A node list emptied in place (its blocks kept).
void EmptyNodeList(astar::aStarNodeList_s* list) {
  list->nodeList.listSize = 0;
  list->nodeList.top = list->nodeList.base;
}

// The trapped flags of the body set or cleared.
void SetTrappedFlags(entityBodyPinataInst_s* body, uint8_t value) {
  PinataBodyFlag(body, kFlagTrapped) = value;
  PinataBodyFlag(body, kFlagTrapped2) = value;
}

// meCanEverBecomeTrapped(actor): whether the actor can be trapped at all: not a decoy, in an active garden that is not
// a sub garden, without the juice that turns the check off, able to be trapped and not immune, and not tag 402.
uint32_t meCanEverBecomeTrapped(avatar::avatarInst_s* actor) {
  garden::gardenMain_s* const garden = ActorJuice(actor)->garden;
  if (support::supportPinataObjIsDecoy(actor) != 0) {
    return 0;
  }
  if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetScene(garden)) != 0) {
    return 0;
  }
  if (!(static_cast<float>(garden::gardenMainGetSize(garden)) > 0.0f)) {
    return 0;
  }
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kJuiceNoTrapCheck) != 0) {
    return 0;
  }
  const entityBodyPinataInst_s* const body = EntityPinataBodyOf(ActorPart(actor)->body.get());
  if (PinataBodyFlag(body, kFlagCanBeTrapped) == 0 || PinataBodyFlag(body, kFlagTrapImmune) != 0) {
    return 0;
  }
  return actor->_pinata.tag != kTagWildcardBlocked ? 1u : 0u;
}
DETIP_NATIVE(sub_82399F70, meCanEverBecomeTrapped);

// meCalculateIsTrapped(mind): whether the animal is trapped (supportPinataTrappedCalculateIsTrapped) in the garden's
// region, around its position, with its path object's search, radius and needed surface, gates it can path through
// taken out first (at a quarter of the garden's nodes) and put back after; an animal of kind 2 crosses reluctant
// surfaces for the test. Without a path object the original reads the search from guest memory near 0; natively the
// search's graph and surfaces are null then.
uint32_t meCalculateIsTrapped(entityMindPinataAnimalInst_s* mind) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  app::appScene_s* const scene = actor->scene;
  const scene::scenePathObject_s* const pathObject = actor->_pathObject.pathObject;
  astar::aStarInst_s* const aStar = pathObject != nullptr ? pathObject->aStarInstance.get() : nullptr;
  const astar::aStarSurfaceTable_s* const surfaces = aStar != nullptr ? &aStar->surfaces : nullptr;
  garden::gardenMain_s* const garden = PinataGame(scene)->garden;
  const astar::aStarData_s* const graph = aStar != nullptr ? aStar->data.get() : nullptr;
  const uint32_t units = RequiredFreeSurfaceUnits(actor);
  const float radius = pathObject != nullptr ? pathObject->pathingRadius : 0.0f;
  const float gardenNodes = static_cast<float>(garden::gardenMainGetMaxSize(garden));
  const bool crossesReluctant = actor->_pinata.tagClass == kKindNoMap;
  uint32_t savedWillCross = 0;
  const uint32_t gatesRemoved = support::supportPinataAStarRemoveGatesIfPathable(actor, 1, static_cast<float>(static_cast<double>(gardenNodes) * 0.25));
  if (crossesReluctant) {
    savedWillCross = mind->willCrossReluctantSurfaces;
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1);
  }
  ml::mlVec position;
  ml::mlVec regionMin;
  ml::mlVec regionMax;
  avatar::avatarPosGet(actor, &position);
  scene::sceneRegionGetBoundingBoxXZ(&garden::gardenMainGetScene(garden)->region, kRegionGarden, &regionMin, &regionMax);
  Ptr<astar::aStarNodeList_s> trapNodes = mind->_trapped.trapNodes;
  const uint32_t trapped = support::supportPinataTrappedCalculateIsTrapped(graph, surfaces, units, &position, &regionMin, &regionMax, radius, &trapNodes);
  mind->_trapped.trapNodes = trapNodes;
  if (crossesReluctant) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, savedWillCross);
  }
  if (gatesRemoved != 0) {
    entityMindPinataAnimalPathIgnorePostTick(EntityAnimalMindOf(ActorPart(actor)->mind.get()));
  }
  return trapped;
}
DETIP_NATIVE(sub_82399E18, meCalculateIsTrapped);

// meCalculateIsOvercrowded(actor, scene, nodes, free, count, needed): unless the trap's count of nodes is the node
// list's own, the nodes of the trap are marked, the ones another actor stands on (but for decoys) unmarked, and the
// rest added to the free node list, unmarked again. Whether fewer than `needed` nodes are free: the animal is
// overcrowded.
uint32_t meCalculateIsOvercrowded(avatar::avatarInst_s* actor, app::appScene_s* scene, astar::aStarNodeList_s* nodes, Ptr<astar::aStarNodeList_s>* free, uint32_t count, uint32_t needed) {
  if (count == nodes->nodeList.listSize) {
    return 0;
  }
  const astar::aStarData_s* const listGraph = nodes->data;
  for (const uint8_t* entry = nodes->nodeList.base; entry < nodes->nodeList.top.get(); entry += sizeof(uint16_t)) {
    astar::aStarNodeData_s* const node = EntryNode(listGraph, entry);
    node->flags2 = static_cast<uint8_t>(node->flags2 | kNodeCounted);
  }
  const astar::aStarData_s* const graph = actor->_pathObject.pathObject->aStarInstance->data;
  for (ds::dsLinkedListNode_s* link = scene->obj.actorListSentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    avatar::avatarInst_s* const other = ActorOfPart(reinterpret_cast<actor::actorInst_s*>(link));
    if (other == actor || support::supportPinataObjIsDecoy(other) != 0) {
      continue;
    }
    const scene::scenePathObject_s* const pathObject = other->_pathObject.pathObject;
    const astar::aStarNodeList_s* const occupied = pathObject != nullptr ? pathObject->nodeList.get() : nullptr;
    if (occupied == nullptr) {
      continue;
    }
    for (const uint8_t* entry = occupied->nodeList.base; entry < occupied->nodeList.top.get(); entry += sizeof(uint16_t)) {
      astar::aStarNodeData_s* const node = EntryNode(graph, entry);
      if ((node->flags2 & kNodeCounted) != 0) {
        node->flags2 = static_cast<uint8_t>(node->flags2 & ~kNodeCounted);
      }
    }
  }
  const uint8_t* const end = nodes->nodeList.top;
  for (const uint8_t* entry = nodes->nodeList.base; entry < end; entry += sizeof(uint16_t)) {
    const uint32_t index = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(entry)) >> 1;
    if ((EntryNode(graph, entry)->flags2 & kNodeCounted) == 0) {
      continue;
    }
    uint16_t* const slot = static_cast<uint16_t*>(ds::dsList2Insert(&free->get()->nodeList));
    *slot = static_cast<uint16_t>((index << 1) & 0xFFFEu);
    astar::aStarNodeData_s* const node = EntryNode(graph, entry);
    node->flags2 = static_cast<uint8_t>(node->flags2 & ~kNodeCounted);
  }
  return needed > free->get()->nodeList.listSize ? 1u : 0u;
}
DETIP_NATIVE(sub_8239A030, meCalculateIsOvercrowded);

// The overcrowding test of the trapped tick and of the forced test: the needed free nodes and a margin of 50 more
// surface units, the result kept in the mind.
uint32_t CalculateOvercrowded(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* actor) {
  app::appScene_s* const scene = actor->scene;
  const uint32_t units = RequiredFreeSurfaceUnits(actor);
  const uint32_t nodes = support::supportPinataAStarConvertSurfaceUnitsToNodes(scene, units);
  const uint32_t marginNodes = support::supportPinataAStarConvertSurfaceUnitsToNodes(scene, units + kSurfaceUnitsMargin);
  const uint32_t overcrowded = meCalculateIsOvercrowded(actor, scene, mind->_trapped.trapNodes, &mind->_trapped.overcrowdNodes, marginNodes, nodes);
  mind->_trapped.isOvercrowded = overcrowded;
  return overcrowded;
}

}  // namespace

// entityMindPinataAnimalTrappedForceCalculateIsTrapped(mind): whether the animal is trapped now (its overcrowding node
// list emptied first): trapped, or else overcrowded on the surface it needs; a trapped animal's count down is cleared,
// any other restarts at 3.
uint32_t entityMindPinataAnimalTrappedForceCalculateIsTrapped(entityMindPinataAnimalInst_s* mind) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  if (meCanEverBecomeTrapped(actor) == 0) {
    return 0;
  }
  const uint32_t trapped = meCalculateIsTrapped(mind);
  EmptyNodeList(mind->_trapped.overcrowdNodes);
  if (trapped == 0 && CalculateOvercrowded(mind, actor) == 0) {
    mind->_trapped.trapCountDown = kTrapCountDownStart;
    return 0;
  }
  mind->_trapped.trapCountDown = 0;
  return 1;
}
DETIP_NATIVE(sub_82399BE0, entityMindPinataAnimalTrappedForceCalculateIsTrapped);

// entityMindPinataAnimalTrappedGetTightnessFraction(mind): how tight the trap is: 1 with no reachable node, falling to
// 0 at the number of nodes the animal needs (mlFloatClipRange and mlMap); 0 without a node list, nodes or a need.
float entityMindPinataAnimalTrappedGetTightnessFraction(entityMindPinataAnimalInst_s* mind) {
  const astar::aStarNodeList_s* const list = mind->_trapped.trapNodes;
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  if (list == nullptr || list->nodeList.listSize == 0) {
    return 0.0f;
  }
  const uint32_t count = list->nodeList.listSize;
  const uint32_t nodes = support::supportPinataAStarConvertSurfaceUnitsToNodes(actor->scene, RequiredFreeSurfaceUnits(actor));
  if (nodes == 0) {
    return 0.0f;
  }
  const float needed = static_cast<float>(nodes);
  const float reached = static_cast<float>(static_cast<int32_t>(count));
  const float clipped = std::min(std::max(0.0f, reached), needed);
  return ml::mlMap(clipped, 0.0f, needed, 1.0f, 0.0f);
}
DETIP_NATIVE(sub_82399CC0, entityMindPinataAnimalTrappedGetTightnessFraction);

// entityMindPinataAnimalTrappedCountNodesCB(node, previous, depth, context): one node reached by the flood fill: noted
// in the context's node list when it has one (aStarNodeListInsertNode, inlined: the node's index times two) and
// counted. Returns whether the count is still below the context's limit.
int32_t entityMindPinataAnimalTrappedCountNodesCB(int32_t node, [[maybe_unused]] int32_t previous, [[maybe_unused]] uint32_t depth, void* context) {
  entityMindPinataAnimalTrappedCountContext_s* const counter = static_cast<entityMindPinataAnimalTrappedCountContext_s*>(context);
  Ptr<astar::aStarNodeList_s>* const list = counter->list;
  if (list != nullptr) {
    uint16_t* const entry = static_cast<uint16_t*>(ds::dsList2Insert(&list->get()->nodeList));
    *entry = static_cast<uint16_t>((static_cast<uint32_t>(node) << 1) & 0xFFFEu);
  }
  ++counter->count;
  return counter->count < counter->limit ? 1 : 0;
}
DETIP_NATIVE(sub_82399DA8, entityMindPinataAnimalTrappedCountNodesCB);

// entityMindPinataAnimalTrappedTick(mind): the trapped test of one frame. With an influence map the map's data (the
// map held for the tick) learns about the animal: whether it can ever be trapped, its surface table, the free surface
// it needs, its position and path radius. An animal that can never be trapped has its trapped flags cleared (unless it
// keeps them). While the test is on and on this animal's scene ticks, the node lists are filled again (from the map's
// trap test, or by meCalculateIsTrapped) and, when the animal is not trapped, tested for overcrowding: not overcrowded
// clears the flags and restarts the count down at 3; otherwise the count down runs and the flags are set when it
// reaches 0. A handle whose map is gone stays held, as in the original. Without a path object the original reads the
// surface table from guest memory near 0; natively the copy is left out then.
void entityMindPinataAnimalTrappedTick(entityMindPinataAnimalInst_s* mind) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  entityBodyPinataInst_s* const body = AnimalBody(mind);
  const uint32_t canBeTrapped = meCanEverBecomeTrapped(actor);
  const uint32_t handle = mind->_imap.mapHandle;
  imap::imapInst_s* trap = nullptr;
  if (handle != 0xFFFFFFFFu) {
    imap::imapSystemMapEntry_s* const entry = MapEntry(handle);
    ++entry->userCount;
    trap = entry->inst;
    if (trap != nullptr) {
      ml::mlVec position;
      avatar::avatarPosGet(actor, &position);
      const scene::scenePathObject_s* const pathObject = actor->_pathObject.pathObject;
      const float radius = pathObject != nullptr ? pathObject->pathingRadius : 0.0f;
      imap::imapData_s* const record = trap->data;
      const astar::aStarInst_s* const aStar = pathObject != nullptr ? pathObject->aStarInstance.get() : nullptr;
      const uint32_t units = RequiredFreeSurfaceUnits(actor);
      record->trappedEnabled = canBeTrapped;
      if (aStar != nullptr) {
        astar::aStarSurfaceTableCopy(&record->trappedSurfaceTable, &aStar->surfaces);
      }
      record->trappedLayer = units;
      record->trappedPos = position;
      record->trappedRadius = radius;
    }
  }
  bool testing = mind->_trapped.enabledRefCount != 0;
  const uint32_t tick = PinataGame(actor->scene)->flagsScene->timer.elapsedTicks;
  if (((tick ^ mind->_trapped.loadBalanceKey) & kLoadBalanceMask) != 0) {
    testing = false;
  }
  if (canBeTrapped == 0) {
    if (PinataBodyFlag(EntityPinataBodyOf(ActorPart(actor)->body.get()), kFlagCanBeTrapped) == 0) {
      SetTrappedFlags(body, 0);
    }
  } else if (testing) {
    uint32_t trapped;
    if (trap != nullptr) {
      trapped = trap->data->isTrapped;
      EmptyNodeList(mind->_trapped.trapNodes);
      const astar::aStarNodeList_s* const nodes = trap->data->trappedNodeList;
      if (nodes != nullptr) {
        astar::aStarNodeListConcat(&mind->_trapped.trapNodes, nodes);
      }
    } else {
      trapped = meCalculateIsTrapped(mind);
    }
    EmptyNodeList(mind->_trapped.overcrowdNodes);
    bool countDown = trapped != 0;
    if (!countDown) {
      const uint32_t overcrowded = CalculateOvercrowded(mind, actor);
      if (overcrowded == 0) {
        SetTrappedFlags(body, 0);
        mind->_trapped.trapCountDown = kTrapCountDownStart;
      }
      countDown = overcrowded != 0;
    }
    if (countDown) {
      if (mind->_trapped.trapCountDown != 0) {
        --mind->_trapped.trapCountDown;
      }
      if (mind->_trapped.trapCountDown == 0) {
        SetTrappedFlags(body, 1);
      }
    }
  }
  if (trap != nullptr) {
    imap::imapSystemMapEntry_s* const entry = MapEntry(handle);
    --entry->userCount;
  }
}
DETIP_NATIVE(sub_82399928, entityMindPinataAnimalTrappedTick);

// entityMindPinataAnimalTrappedFunctionAddressInstall(): the count callback given its guest address, which saves
// store for it (native only).
void entityMindPinataAnimalTrappedFunctionAddressInstall() {
  serialise::serialiseFunctionAddressInstall(kCountNodesCBAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&entityMindPinataAnimalTrappedCountNodesCB));
}

// The animal mind's trapped test count (_trapped.enabledRefCount, +0x1C0): zero while the test is off. Written inline.
int32_t* entityMindPinataAnimalGetTrappedEnabledCount(actor::actorMindInst_s* mind) {
  return &EntityAnimalMindOf(mind)->_trapped.enabledRefCount;
}

avatar::avatarInst_s* entityMindPinataAnimalGetMemoryHome(const actor::actorMindInst_s* mind) {
  return EntityAnimalMindOf(mind)->memoryHome;
}

}  // namespace detip::native::entity
