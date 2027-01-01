// entity_scenecontrol_pinata_dastardos, native: the pinata Dastardos scene controller. Dastardos waits at home until an
// animal of the garden falls sick (or is poisoned), loads his bundles, comes into the garden to collect it, kills the
// flowers he is told of, earns rewards for pests, and is kept off by the actors that interrupt him. The garden holds
// his workspace (the controller and its runtime); the functions his strategies call take it as the lists.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/asset/asset.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/variants/variant_traits.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats.h"
#include "game/tags/tags_save.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using DastardosInst = entitySceneControlPinataDastardosInst_s;
using DastardosLists = entitySceneControlPinataDastardosWorkspace_s;
using DastardosNode = entitySceneControlPinataDastardosNode_s;
using SickAnimal = entitySceneControlPinataDastardosSickAnimal_s;
using Flower = entitySceneControlPinataDastardosFlowerToBeKilled_s;
using InteruptActor = entitySceneControlPinataDastardosInteruptActor_s;
using Pest = entitySceneControlPinataDastardosPest_s;

// The garden's doctor controller (gardenMainGetDoctorController) as the doctor's instance.
entitySceneControlPinataDoctorInst_s* DoctorOf(scene::sceneControl_s* control) {
  return reinterpret_cast<entitySceneControlPinataDoctorInst_s*>(control);
}

constexpr int32_t kTagDastardos = 402;
constexpr uint32_t kStatDoctor = 9080;          // the doctor is known to the player
constexpr uint32_t kCharacterAnnouncer = 383;   // the game event character of the alerts
constexpr uint32_t kLineDastardosAlert = 48;
constexpr uint32_t kBodyStateWalkOut = 59;

// The sub states: his bundles loading, at home, out on his way in, his alert waiting to be seen, in the garden.
constexpr int32_t kSubLoading = 0;
constexpr int32_t kSubAtHome = 1;
constexpr int32_t kSubOnHisWay = 2;
constexpr int32_t kSubAlert = 3;
constexpr int32_t kSubInGarden = 4;

// The strategy ids Dastardos' selector is asked for (actorStrategyId_e), named after the beta's enum, whose ids retail
// shifts by 4 in the Dastardos block and by 5 further on.
constexpr uint32_t kStrategyApproachSickAnimal = 1068;
constexpr uint32_t kStrategyAtHome = 1069;
constexpr uint32_t kStrategyCollectSickAnimal = 1070;
constexpr uint32_t kStrategyInterupted = 1072;
constexpr uint32_t kStrategyReturnHome = 1076;
constexpr uint32_t kStrategyWalkThroughObstacle = 1081;
constexpr uint32_t kStrategyExit = 1096;          // name proposed
constexpr uint32_t kStrategyEnterGarden = 1120;   // HelperEnterGarden, name proposed
constexpr uint32_t kStrategyNull = 1141;

// The path object flag of an extra cost zone.
constexpr uint32_t kPathObjectExtraCostZone = 0x10;

// A zero rotation (0x8211A2EC).
constexpr ml::mlRot_s kZeroRot{};

// The messages' payloads.
struct MsgSickState {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t sick;       // 0 healed
  uint32_t poisoned;
};

struct MsgFlower {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> flower;
  uint32_t atGrave;
  uint32_t inDedosGarden;
};

struct MsgActorInterupt {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> actor;
  float seconds;       // 0 for five
  float interruptDuration;
};

struct MsgPestRegion {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> pest;
  int32_t region;
};

struct MsgDoor {
  obj::objMsg_s header;
  int32_t door;        // 643 his, 644 Dedos'
};

entityStrategyPinataAnimalInst_s* StrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

pinataactor::pinataactorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
}

// The garden's Dastardos workspace (the lists), and its controller.
DastardosLists* ListsOf(garden::gardenMain_s* garden) {
  return garden::gardenMainGetDastardosWorkspace(garden);
}

DastardosInst* ControllerOf(garden::gardenMain_s* garden) {
  return ListsOf(garden)->dastardosControllerInst;
}

// The controller's Dastardos, null without a controller.
avatar::avatarInst_s* DastardosOf(const DastardosInst* controller) {
  return controller != nullptr ? controller->dastardosActor.get() : nullptr;
}

// A strategy's selector asked to do `id`: nonzero when it took it.
uint32_t SelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, uint32_t id) {
  return static_cast<uint32_t>(entity::entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(id), &strategy->_selector));
}

// Dastardos' strategy selector asked to do `id`.
uint32_t TryToDo(avatar::avatarInst_s* dastardos, uint32_t id) {
  return SelectorTryToDo(StrategyOf(dastardos), id);
}

// The node of `avatar` in the list of `sentinel` taken out (its links and avatar cleared) and freed: 1, or 0 when the
// avatar is not in it.
int32_t RemoveFromList(ds::dsLinkedListNode_s* sentinel, const avatar::avatarInst_s* avatar) {
  ds::dsLinkedListNode_s* link = sentinel->nextPtr;
  while (link != nullptr && NodeOf<DastardosNode>(link)->avatar.get() != avatar) {
    link = link->nextPtr;
  }
  if (link == nullptr) {
    return 0;
  }
  DastardosNode* const node = NodeOf<DastardosNode>(link);
  ds::dsLinkedListNode_s* const previous = link->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = link->nextPtr;
  }
  ds::dsLinkedListNode_s* const next = link->nextPtr;
  if (next != nullptr) {
    next->prevPtr = link->prevPtr;
  }
  link->prevPtr = nullptr;
  link->nextPtr = nullptr;
  node->avatar = nullptr;
  gl::glMemFree(node);
  return 1;
}

// The node of `avatar` in the list of `sentinel` unlinked and freed (its avatar left in it); false when it is not
// there.
bool RemoveNode(ds::dsLinkedListNode_s* sentinel, const avatar::avatarInst_s* avatar) {
  for (ds::dsLinkedListNode_s* link = sentinel->nextPtr; link != nullptr;) {
    ds::dsLinkedListNode_s* const entry = link;
    link = link->nextPtr;
    if (NodeOf<DastardosNode>(entry)->avatar.get() == avatar) {
      UnlinkNode(entry);
      gl::glMemFree(entry);
      return true;
    }
  }
  return false;
}

// The node of `avatar` in the list of `sentinel`, null when it is not there.
DastardosNode* FindNode(ds::dsLinkedListNode_s* sentinel, const avatar::avatarInst_s* avatar) {
  for (ds::dsLinkedListNode_s* link = sentinel->nextPtr; link != nullptr; link = link->nextPtr) {
    if (NodeOf<DastardosNode>(link)->avatar.get() == avatar) {
      return NodeOf<DastardosNode>(link);
    }
  }
  return nullptr;
}

// Whether the garden's doctor (of the animal's scene) has the animal: as her patient or in her heal list.
bool DoctorHasAnimal(const avatar::avatarInst_s* animal) {
  scene::sceneControl_s* const control = garden::gardenMainGetDoctorController(SceneGarden(animal->scene));
  entitySceneControlPinataDoctorInst_s* const doctor = DoctorOf(control);
  if (doctor->emergencyHeal == animal) {
    return true;
  }
  ds::dsList2_s* const healList = &doctor->healList;
  for (uint8_t* entry = healList->base; entry < healList->top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry)->get() == animal) {
      return true;
    }
  }
  return false;
}

// His bundles loaded into the controller's load unit: the stats aid of his tag, its bundle aid, the unit cleared, the
// bundles asked for.
void LoadBundles(DastardosInst* inst) {
  char statsAid[128];
  uint8_t bundleAid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(kTagDastardos, statsAid);
  asset::statsCommonGetStatsAidFromTag(statsAid, bundleAid);
  asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
  asset::assetDbPackageManagerLoadBundlesX(bundleAid, &inst->bundles.unit, 0, 1);
}

// The at home alert said (the announcer's line 48, its stack words 0, 0, 0, 0, 0, -1, 0, -1); its handle goes to the
// garden's runtime.
void SayAtHomeAlert() {
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  DastardosLists* const lists = ListsOf(garden::gardenMainGetGarden());
  lists->runtime.cutsceneHandle = game::gameEventSendCharacterFromTableEx(kCharacterAnnouncer, kLineDastardosAlert, kNone, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 0, kNone, 0, kNone);
}

// The radius Dastardos keeps from a sick animal's side: the room his body needs to stand.
float DastardosRadius(avatar::avatarInst_s* dastardos) {
  return pinataactor::StandSpace(&BodyOf(dastardos)->actorBody);
}

// The position of an A* node of the scene's graph.
const ml::mlVec& NodePosition(const astar::aStarData_s* graph, int32_t node) {
  return reinterpret_cast<const astar::aStarNodeData_s*>(graph->nodes.get() + graph->nodeStride * static_cast<uint32_t>(node))->position;
}

// The surfaces of an avatar's path object's search (the region the visibility test and the node test take).
const astar::aStarSurfaceTable_s* PathSurfaces(avatar::avatarInst_s* avatar) {
  return &scene::scenePathObjectGetAStarInstance(avatar->_pathObject.pathObject)->surfaces;
}

// A structure of node 1001 holding an asset id's text (128 bytes), through assetIdText_Serialise; a failed begin or end
// clears it on a read and fails the stream.
void SerialiseAidText(serialise::serialiseStream_s* stream, char* aid, const char* name) {
  constexpr uint32_t kNodeAssetName = 1001;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, aid, name, kNodeAssetName, 1) != 0) {
    audio::assetIdText_Serialise(stream, aid);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, aid, kDastardosAidTextBytes);
}

// meGetSize(sizeInfo): an instance and its parameters (968 and 416 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataDastardosInst_s, entitySceneControlPinataDastardosParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823BF550, meGetSize);

// meInstDestruct(inst): the bundles freed, the totem's insert listener and the word before it cleared.
void meInstDestruct(DastardosInst* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  support::supportPinataSetInsertListener(support::kInsertListenerSetTotem, nullptr);
  support::supportPinataClearInsertListenerHead();
}
DETIP_NATIVE(sub_823BF728, meInstDestruct);

}  // namespace

// entitySceneControlPinataDastardosRemoveAnimalFromLists(lists, animal): the animal out of both sick animal lists,
// and no longer the current one.
void entitySceneControlPinataDastardosRemoveAnimalFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal) {
  entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList(lists, animal);
  entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList(lists, animal);
  if (lists->runtime.currentSickAnimal.get() == animal) {
    lists->runtime.currentSickAnimal = nullptr;
  }
}
DETIP_NATIVE(sub_823C0600, entitySceneControlPinataDastardosRemoveAnimalFromLists);

// entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList(lists, animal): 1 when the animal was taken out.
int32_t entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal) {
  return RemoveFromList(&lists->dastardosControllerInst->listSickAnimalsNotYetTriggered, animal);
}
DETIP_NATIVE(sub_823C0658, entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList);

// entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(lists, pest): 1 when the pest was taken out.
int32_t entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* pest) {
  return RemoveFromList(&lists->dastardosControllerInst->listPestsWaitingForReward, pest);
}
DETIP_NATIVE(sub_823C06F8, entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList);

// entitySceneControlPinataDastardosRemovePestFromRewardedList(lists, pest): 1 when the pest was taken out.
int32_t entitySceneControlPinataDastardosRemovePestFromRewardedList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* pest) {
  return RemoveFromList(&lists->dastardosControllerInst->listRewardedPests, pest);
}
DETIP_NATIVE(sub_823C0798, entitySceneControlPinataDastardosRemovePestFromRewardedList);

// entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList(lists, animal): 1 when the animal was taken
// out.
int32_t entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal) {
  return RemoveFromList(&lists->dastardosControllerInst->listSickAnimalsWaitingForCollection, animal);
}
DETIP_NATIVE(sub_823C0838, entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList);

// entitySceneControlPinataDastardosGetNextPestWithinRange(lists): of the pests waiting for reward in region 3, the one
// with the smallest distance (a NaN distance wins), its avatar; null for none.
avatar::avatarInst_s* entitySceneControlPinataDastardosGetNextPestWithinRange(entitySceneControlPinataDastardosWorkspace_s* lists) {
  Pest* best = nullptr;
  ds::dsLinkedListNode_s* link = lists->dastardosControllerInst->listPestsWaitingForReward.nextPtr;
  while (link != nullptr) {
    Pest* const pest = NodeOf<Pest>(link);
    link = link->nextPtr;
    if (pest->region != 3) {
      continue;
    }
    if (best == nullptr || !(pest->distanceToDastardosSqr >= best->distanceToDastardosSqr)) {
      best = pest;
    }
  }
  return best != nullptr ? best->actor.get() : nullptr;
}
DETIP_NATIVE(sub_823C1170, entitySceneControlPinataDastardosGetNextPestWithinRange);

namespace {

// meEntitySceneControlPinataDastardosYoinkAvatar(inst, avatar): an avatar of an unclassified tag taken out of the
// garden's Dastardos lists, and out of the reward lists too when it is a pest.
void meEntitySceneControlPinataDastardosYoinkAvatar(DastardosInst* inst, avatar::avatarInst_s* avatar) {
  DastardosLists* const lists = ListsOf(ControllerGarden(&inst->base));
  const int32_t tag = avatar->_pinata.tag;
  if (support::supportPinataTagClassify(tag) != 0) {
    return;
  }
  entitySceneControlPinataDastardosRemoveAnimalFromLists(lists, avatar);
  if (support::supportPinataTagIsPest(tag) == 0) {
    return;
  }
  entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(lists, avatar);
  entitySceneControlPinataDastardosRemovePestFromRewardedList(lists, avatar);
}
DETIP_NATIVE(sub_823C1CE8, meEntitySceneControlPinataDastardosYoinkAvatar);

}  // namespace

// entitySceneControlPinataDastardosObstruction_Serialise(stream, obstruction): the obstruction (24 bytes): posInFront,
// posBehind.
int32_t entitySceneControlPinataDastardosObstruction_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosObstruction_s* obstruction) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosObstruction_s));
  RWStructure(stream, &obstruction->posInFront, "posInFront", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &obstruction->posBehind, "posBehind", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823C20F8, entitySceneControlPinataDastardosObstruction_Serialise);

// entitySceneControlPinataDastardosInstRuntime_Serialise(stream, runtime): the runtime (136 bytes on the guest):
// justLoaded, sendDoctorAlert, dastardosDoorHasBeenPainted, dedosDoorHasBeenPainted, currentEnterGardenTime,
// currentLeaveGardenTime, currentPest, currentSickAnimal, obstruction, destinationPos, destinationNode,
// canCollectWhilstInObstacle, homeAvatar, numObstructions, savedStrategyId, savedPosition, currentAlphaValue,
// wantedAlphaValue, startingAlphaValue, fadeDuration, currentFadeTime, concentrateIsActive.
int32_t entitySceneControlPinataDastardosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInstRuntime_s* runtime) {
  using namespace serialise;
  constexpr uint32_t kNodeObstruction = 4294941770u;  // entitySceneControlPinataDastardosObstruction_s
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosInstRuntime_s));
  RWBool(stream, &runtime->justLoaded, "justLoaded");
  RWBool(stream, &runtime->sendDoctorAlert, "sendDoctorAlert");
  RWBool(stream, &runtime->dastardosDoorHasBeenPainted, "dastardosDoorHasBeenPainted");
  RWBool(stream, &runtime->dedosDoorHasBeenPainted, "dedosDoorHasBeenPainted");
  RWFloat(stream, &runtime->currentEnterGardenTime, "currentEnterGardenTime");
  RWFloat(stream, &runtime->currentLeaveGardenTime, "currentLeaveGardenTime");
  RWPointer(stream, &runtime->currentPest, "currentPest");
  RWPointer(stream, &runtime->currentSickAnimal, "currentSickAnimal");
  RWStructure(stream, &runtime->obstruction, "obstruction", kNodeObstruction, 1, entitySceneControlPinataDastardosObstruction_Serialise);
  RWStructure(stream, &runtime->destinationPos, "destinationPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &runtime->destinationNode, "destinationNode");
  RWBool(stream, &runtime->canCollectWhilstInObstacle, "canCollectWhilstInObstacle");
  RWPointer(stream, &runtime->homeAvatar, "homeAvatar");
  RWInt(stream, &runtime->numObstructions, "numObstructions");
  RWIntLeaveSuccess(stream, &runtime->savedStrategyId, "savedStrategyId");
  RWStructure(stream, &runtime->savedPosition, "savedPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &runtime->currentAlphaValue, "currentAlphaValue");
  RWFloat(stream, &runtime->wantedAlphaValue, "wantedAlphaValue");
  RWFloat(stream, &runtime->startingAlphaValue, "startingAlphaValue");
  RWFloat(stream, &runtime->fadeDuration, "fadeDuration");
  RWFloat(stream, &runtime->currentFadeTime, "currentFadeTime");
  RWBool(stream, &runtime->concentrateIsActive, "concentrateIsActive");
  return 1;
}
DETIP_NATIVE(sub_823C2218, entitySceneControlPinataDastardosInstRuntime_Serialise);

// entitySceneControlPinataDastardosSickAnimal_Serialise(stream, animal): the animal (24 bytes on the guest): listNode,
// actor, timedelay, uniqueId, tag.
int32_t entitySceneControlPinataDastardosSickAnimal_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosSickAnimal_s* animal) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosSickAnimal_s));
  RWStructure(stream, &animal->listNode, "listNode", 1003, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &animal->actor, "actor");
  RWFloat(stream, &animal->timedelay, "timedelay");
  RWShort(stream, &animal->uniqueId, "uniqueId");
  RWTagLeaveSuccess(stream, &animal->tag, "tag");
  return 1;
}
DETIP_NATIVE(sub_823C28C0, entitySceneControlPinataDastardosSickAnimal_Serialise);

// entitySceneControlPinataDastardosPest_Serialise(stream, pest): the pest (32 bytes on the guest): listNode, actor,
// region, distanceToDastardosSqr, timeTilNextReward, uniqueId, tag.
int32_t entitySceneControlPinataDastardosPest_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosPest_s* pest) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosPest_s));
  RWStructure(stream, &pest->listNode, "listNode", 1003, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &pest->actor, "actor");
  RWInt(stream, &pest->region, "region");
  RWFloat(stream, &pest->distanceToDastardosSqr, "distanceToDastardosSqr");
  RWFloat(stream, &pest->timeTilNextReward, "timeTilNextReward");
  RWShort(stream, &pest->uniqueId, "uniqueId");
  RWTagLeaveSuccess(stream, &pest->tag, "tag");
  return 1;
}
DETIP_NATIVE(sub_823C2A80, entitySceneControlPinataDastardosPest_Serialise);

// entitySceneControlPinataDastardosFlowerToBeKilled_Serialise(stream, killed): the flower (24 bytes on the guest):
// listNode, avatar, location, uniqueId, tag.
int32_t entitySceneControlPinataDastardosFlowerToBeKilled_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosFlowerToBeKilled_s* killed) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosFlowerToBeKilled_s));
  RWStructure(stream, &killed->listNode, "listNode", 1003, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &killed->avatar, "avatar");
  RWIntLeaveSuccess(stream, &killed->location, "location");
  RWShort(stream, &killed->uniqueId, "uniqueId");
  RWTagLeaveSuccess(stream, &killed->tag, "tag");
  return 1;
}
DETIP_NATIVE(sub_823C2CD8, entitySceneControlPinataDastardosFlowerToBeKilled_Serialise);

// entitySceneControlPinataDastardosInteruptActor_Serialise(stream, actor): the actor (32 bytes on the guest): listNode,
// actor, handled, timeTilExpire, uniqueId, interruptDuration, tag.
int32_t entitySceneControlPinataDastardosInteruptActor_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInteruptActor_s* actor) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosInteruptActor_s));
  RWStructure(stream, &actor->listNode, "listNode", 1003, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &actor->actor, "actor");
  RWBool(stream, &actor->handled, "handled");
  RWFloat(stream, &actor->timeTilExpire, "timeTilExpire");
  RWShort(stream, &actor->uniqueId, "uniqueId");
  RWFloat(stream, &actor->interruptDuration, "interruptDuration");
  RWTagLeaveSuccess(stream, &actor->tag, "tag");
  return 1;
}
DETIP_NATIVE(sub_823C2E88, entitySceneControlPinataDastardosInteruptActor_Serialise);

// entitySceneControlPinataDastardosWorkspace_Serialise(stream, workspace): the workspace (140 bytes on the guest):
// dastardosControllerInst, runtime.
int32_t entitySceneControlPinataDastardosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosWorkspace_s* workspace) {
  using namespace serialise;
  constexpr uint32_t kNodeRuntime = 4294941768u;  // entitySceneControlPinataDastardosInstRuntime_s
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosWorkspace_s));
  RWPointer(stream, &workspace->dastardosControllerInst, "dastardosControllerInst");
  RWStructure(stream, &workspace->runtime, "runtime", kNodeRuntime, 1, entitySceneControlPinataDastardosInstRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823C30E0, entitySceneControlPinataDastardosWorkspace_Serialise);

namespace {

// entitySceneControlPinataDastardos_meInstConstruct(inst, params, isSerialising): Dastardos' tuning copied from his
// parameters (the times, distances, the path segment length as a float, the doctor trigger distance squared and the
// rest) and his sweet emitter's name; the controller becomes the totem's insert listener. Not made at all in just for
// fun mode (0).
int32_t meInstConstruct(DastardosInst* inst, const entitySceneControlPinataDastardosParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 0;
  }
  inst->dastardosActor = nullptr;
  inst->dastardosHouse = nullptr;
  inst->timeDelayBeforeCollectingSickPinata = params->timeDelayBeforeCollectingSickPinata;
  inst->timeDelayBeforeCollectingPoisonedPinata = params->timeDelayBeforeCollectingPoisonedPinata;
  inst->timing = params->timing;
  inst->stickHittingRange = params->stickHittingRange;
  inst->aStarSearchDepth = params->aStarSearchDepth;
  inst->maxLengthOfPathSegment = static_cast<float>(params->maxLengthOfPathSegment);
  inst->pestProximityRadius = params->pestProximityRadius;
  inst->timeTilNextReward = params->timeTilNextReward;
  inst->actorMoveAwayRadius = params->actorMoveAwayRadius;
  inst->ruffianProximityRadius = params->ruffianProximityRadius;
  inst->seedosLeaveHouseTimeRemaining = params->seedosLeaveHouseTimeRemaining;
  inst->lifespanOfHitOrWaterInterupt = params->lifespanOfHitOrWaterInterupt;
  const float range = params->doctorTriggerDistance;
  inst->doctorTriggerDistanceSqr = range * range;
  inst->delayBeforeCollectingSweets = params->delayBeforeCollectingSweets;
  inst->sweetAcceleration = params->sweetAcceleration;
  inst->ruffianTalkTime = params->ruffianTalkTime;
  CopyName(inst->collectSweetEmitterAid, params->collectSweetEmitterAid);
  support::supportPinataSetInsertListener(support::kInsertListenerSetTotem, &inst->base);
  return 1;
}
DETIP_NATIVE(sub_823BF5F0, meInstConstruct);

}  // namespace

// entitySceneControlPinataDastardosRemoveInteruptFromLists(lists, actor): the actor out of the interrupting actors (or,
// failing that, the processed ones): 1 when it was found.
int32_t entitySceneControlPinataDastardosRemoveInteruptFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* actor) {
  DastardosInst* const inst = lists->dastardosControllerInst;
  return RemoveNode(&inst->listInteruptActors, actor) || RemoveNode(&inst->listProcessedInteruptActors, actor) ? 1 : 0;
}
DETIP_NATIVE(sub_823C0A68, entitySceneControlPinataDastardosRemoveInteruptFromLists);

namespace {

// meGetDestinationPositionForSickAnimal(lists, animal, out): where Dastardos stands to collect a sick animal: of the
// path nodes nearest to the four points 16 to each side of the animal's node, the one closest to him that he may stand
// on and that sees the animal unobstructed; the animal's own position when none does.
void meGetDestinationPositionForSickAnimal(DastardosLists* lists, avatar::avatarInst_s* animal, ml::mlVec* out) {
  constexpr float kSide = 16.0f;  // 0x8200843C
  avatar::avatarInst_s* const dastardos = DastardosOf(lists->dastardosControllerInst);
  const astar::aStarSurfaceTable_s* const region = PathSurfaces(dastardos);
  app::appScene_s* const scene = animal->scene;
  const astar::aStarData_s* const aStar = app::appSceneGetAStarData(scene);
  int32_t animalNode = 0;
  ml::mlVec animalPos;
  ml::mlVec dastardosPos;
  avatar::avatarPosGet(dastardos, &dastardosPos);
  avatar::avatarPosGet(animal, &animalPos);
  astar::aStarDataPPGetClosestNodeToPosition(aStar, &animalPos, &animalNode);
  const astar::aStarData_s* const graph = app::appSceneGetAStarData(scene);
  const int32_t animalIndex = animalNode;
  const ml::mlVec& nodePos = NodePosition(graph, animalIndex);
  // The four probes (+x, -x, +z, -z) and the nodes nearest them.
  const ml::mlVec probes[4] = {{nodePos.x + kSide, nodePos.y, nodePos.z}, {nodePos.x - kSide, nodePos.y, nodePos.z}, {nodePos.x, nodePos.y, nodePos.z + kSide}, {nodePos.x, nodePos.y, nodePos.z - kSide}};
  int32_t nodes[4] = {};
  for (uint32_t i = 0; i < 4; ++i) {
    astar::aStarDataPPGetClosestNodeToPosition(graph, &probes[i], &nodes[i]);
  }
  ml::mlVec candidates[4];
  const ml::mlVec* best = nullptr;
  for (uint32_t i = 0; i < 4; ++i) {
    const int32_t node = nodes[i];
    ml::mlVec& candidate = candidates[i];
    const astar::aStarSurfaceTable_s* const ownRegion = PathSurfaces(dastardos);
    if (support::supportPinataAStarIsNodeBlocked(aStar, node, animalIndex, ownRegion, DastardosRadius(dastardos)) != 0) {
      continue;
    }
    candidate = NodePosition(aStar, node);
    if (scene::sceneVisibilityAStarCountObstructions(scene, &candidate, &animalPos, 1, 0, 0, 0, region) != 0) {
      continue;
    }
    if (best == nullptr || DistanceSq(candidate, dastardosPos) < DistanceSq(*best, dastardosPos)) {
      best = &candidate;
    }
  }
  const ml::mlVec& from = best != nullptr ? *best : animalPos;
  *out = from;
}
DETIP_NATIVE(sub_823C1A00, meGetDestinationPositionForSickAnimal);

}  // namespace

// entitySceneControlPinataDastardosSetDestinationSickAnimal(lists, animal): Dastardos (his mind's destination stack
// emptied) heads for a sick animal: it becomes the current one, the place to stand by it is worked out, and whether
// that place is on the animal's own path node is kept (canCollectWhilstInObstacle). The destination goes to the
// controller's path destination.
void entitySceneControlPinataDastardosSetDestinationSickAnimal(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* animal) {
  DastardosInst* const workspace = lists->dastardosControllerInst;
  const astar::aStarData_s* const aStar = app::appSceneGetAStarData(animal->scene);
  avatar::avatarInst_s* const dastardos = workspace != nullptr ? workspace->dastardosActor.get() : nullptr;
  actor::ActorOf(dastardos)->mind->destinationPositionIndex = 0;
  int32_t animalNode = 0;
  int32_t destinationNode = 0;
  ml::mlVec destination;
  ml::mlVec animalPos;
  avatar::avatarPosGet(animal, &animalPos);
  lists->runtime.currentSickAnimal = animal;
  meGetDestinationPositionForSickAnimal(lists, animal, &destination);
  astar::aStarDataPPGetClosestNodeToPosition(aStar, &animalPos, &animalNode);
  astar::aStarDataPPGetClosestNodeToPosition(aStar, &destination, &destinationNode);
  lists->runtime.canCollectWhilstInObstacle = destinationNode == animalNode ? 1u : 0u;
  DastardosInst* const target = lists->dastardosControllerInst;
  target->pathDestination = destination;
}
DETIP_NATIVE(sub_823C0D30, entitySceneControlPinataDastardosSetDestinationSickAnimal);

// entitySceneControlPinataDastardosNeedToTriggerDoctor(lists): with the doctor stat and a pending doctor alert, 1 when
// the first sick animal waiting to be collected stands within the controller's doctor trigger range (squared) of
// Dastardos.
int32_t entitySceneControlPinataDastardosNeedToTriggerDoctor(entitySceneControlPinataDastardosWorkspace_s* lists) {
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctor, player::playerInstGetCurrentPlayer()) == 0 || lists->runtime.sendDoctorAlert == 0) {
    return 0;
  }
  ml::mlVec waitingPos;
  ml::mlVec pos;
  // Stage 1 calls this node the doctor's controller: it is the first sick animal waiting to be collected.
  ds::dsLinkedListNode_s* const waiting = lists->dastardosControllerInst->listSickAnimalsWaitingForCollection.nextPtr;
  avatar::avatarPosGet(waiting != nullptr ? NodeOf<SickAnimal>(waiting)->actor.get() : nullptr, &waitingPos);
  avatar::avatarPosGet(lists->dastardosControllerInst->dastardosActor, &pos);
  const float squared = DistanceSq(waitingPos, pos);
  return squared < lists->dastardosControllerInst->doctorTriggerDistanceSqr ? 1 : 0;
}
DETIP_NATIVE(sub_823C1078, entitySceneControlPinataDastardosNeedToTriggerDoctor);

// entitySceneControlPinataDastardosAtHomeInit(strategy): Dastardos is home: his path object's extra cost zone cleared
// (its reach and flag too), his enter and leave times kept in the garden's runtime, his avatar removed, and the
// controller marked without him and at home.
void entitySceneControlPinataDastardosAtHomeInit(actor::actorStrategyInst_s* strategy) {
  avatar::avatarInst_s* const avatar = strategy->actor;
  scene::scenePathObject_s* const pathObject = avatar->_pathObject.pathObject;
  garden::gardenMain_s* const garden = JuiceGarden(avatar);
  *scene::scenePathObjectGetExtraCostRadius(pathObject) = 0.0f;
  scene::scenePathObjectClearExtraCostZone(pathObject);
  *scene::scenePathObjectGetFlags(pathObject) &= ~kPathObjectExtraCostZone;
  DastardosLists* const lists = ListsOf(garden);
  DastardosInst* const workspace = lists->dastardosControllerInst;
  lists->runtime.currentEnterGardenTime = workspace->timing.enterGardenTime;
  lists->runtime.currentLeaveGardenTime = workspace->timing.leaveGardenTime;
  RemoveAvatar(avatar);
  ControllerOf(garden)->dastardosActor = nullptr;
  ControllerOf(garden)->subState = kSubAtHome;
}
DETIP_NATIVE(sub_823C11D8, entitySceneControlPinataDastardosAtHomeInit);

// entitySceneControlPinataDastardosHitBySpade(strategy): Dastardos hit with the spade (while there is a player): an
// interruption (tag 1114, 10 seconds, duration 4) put at the front of the controller's interrupt list.
void entitySceneControlPinataDastardosHitBySpade(actor::actorStrategyInst_s* strategy) {
  constexpr int32_t kInterruptSpade = 1114;
  constexpr float kSpadeDuration = 4.0f;   // 0x8216118C
  constexpr float kSpadeSeconds = 10.0f;   // 0x8210A9F4
  garden::gardenMain_s* const garden = SceneGarden(strategy->actor->scene);
  if (player::playerInstGetCurrentPlayer() == nullptr) {
    return;
  }
  auto* const node = static_cast<InteruptActor*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(InteruptActor))));
  node->actor = nullptr;
  node->handled = 0;
  node->tag = kInterruptSpade;
  node->interruptDuration = kSpadeDuration;
  node->timeTilExpire = kSpadeSeconds;
  scene::AppendForward(&ControllerOf(garden)->listInteruptActors, &node->listNode);
}
DETIP_NATIVE(sub_823C1270, entitySceneControlPinataDastardosHitBySpade);

namespace {

// meTickStuckState(lists): a stuck Dastardos is asked to move off where he stands for 3 seconds (unless a move request
// is already accepted or his sub state is 77), and freed of the stuck state once his selector gets him doing 1139.
void meTickStuckState(DastardosLists* lists) {
  constexpr int32_t kHomeStateArrived = 77;
  constexpr uint32_t kSelectorUnstick = 1139;
  constexpr float kStepAsideSeconds = 3.0f;  // 0x8212B3DC
  DastardosInst* const workspace = lists->dastardosControllerInst;
  if (workspace->isStuck == 0) {
    return;
  }
  avatar::avatarInst_s* const dastardos = workspace != nullptr ? workspace->dastardosActor.get() : nullptr;
  ml::mlVec pos;
  avatar::avatarPosGet(dastardos, &pos);
  entityStrategyPinataAnimalInst_s* const strategy = StrategyOf(dastardos);
  entityStrategyPinataAnimalMoveRequestInst_s& stepAside = strategy->_moveRequest;
  if (stepAside.isAccepted == 0 && strategy->subState != kHomeStateArrived) {
    stepAside.sender = dastardos;
    stepAside.isAccepted = 0;
    stepAside.expireTimer = kStepAsideSeconds;
    stepAside.radius = 0.0f;
    stepAside.wp = pos;
  }
  if (SelectorTryToDo(StrategyOf(dastardos), kSelectorUnstick) == 0) {
    return;
  }
  ControllerOf(JuiceGarden(dastardos))->isStuck = 0;
}
DETIP_NATIVE(sub_823C1518, meTickStuckState);

// meTickDoctorProximity(lists): when the doctor comes within 100 of the first sick animal waiting to be collected that
// she already has (as her patient or on her list), she keeps Dastardos off for 3 seconds and the animal leaves his
// lists.
void meTickDoctorProximity(DastardosLists* lists) {
  constexpr float kNearSquared = 10000.0f;     // 0x82161140
  constexpr float kKeepOffSeconds = 3.0f;      // 0x8212B3DC
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  ds::dsLinkedListNode_s* const waiting = lists->dastardosControllerInst->listSickAnimalsWaitingForCollection.nextPtr;
  avatar::avatarInst_s* const animal = waiting != nullptr ? NodeOf<SickAnimal>(waiting)->actor.get() : nullptr;
  scene::sceneControl_s* const doctorControl = garden::gardenMainGetDoctorController(garden);
  avatar::avatarInst_s* const doctor = doctorControl != nullptr ? DoctorOf(doctorControl)->doctorActor.get() : nullptr;
  if (animal == nullptr || doctor == nullptr || !DoctorHasAnimal(animal)) {
    return;
  }
  ml::mlVec animalPos;
  ml::mlVec doctorPos;
  avatar::avatarPosGet(animal, &animalPos);
  avatar::avatarPosGet(doctor, &doctorPos);
  const float squared = DistanceSq(animalPos, doctorPos);
  if (!(squared < kNearSquared)) {
    return;
  }
  support::supportPinataMsg_Send_ActorInteruptDastardos(doctor, kKeepOffSeconds);
  entitySceneControlPinataDastardosRemoveAnimalFromLists(lists, animal);
}
DETIP_NATIVE(sub_823C1758, meTickDoctorProximity);

}  // namespace

// entitySceneControlPinataDastardosRemoveFlowerFromLists(lists, flower): the flower out of the first of his flower
// lists holding it (at the grave, in his garden, in Dedos' garden): 1 when it was found.
int32_t entitySceneControlPinataDastardosRemoveFlowerFromLists(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* flower) {
  DastardosInst* const inst = lists->dastardosControllerInst;
  return RemoveNode(&inst->listFlowersAtGrave, flower) || RemoveNode(&inst->listFlowersInDastardosGarden, flower) || RemoveNode(&inst->listFlowersInDedosGarden, flower) ? 1 : 0;
}
DETIP_NATIVE(sub_823C08D8, entitySceneControlPinataDastardosRemoveFlowerFromLists);

// entitySceneControlPinataDastardosWalkToFlower(lists, flower): Dastardos walks to a spot near the flower (within half
// to once his size, else half to twice), then turns to face it for five seconds and pops his state. The original
// returns what strncpy_s left in r3 (its 0), which the strategy inits that tail call it hand back.
uint32_t entitySceneControlPinataDastardosWalkToFlower(entitySceneControlPinataDastardosWorkspace_s* lists, avatar::avatarInst_s* flower) {
  constexpr float kNoRadius = -1.0f;   // 0x820F5ABC
  avatar::avatarInst_s* const dastardos = lists->dastardosControllerInst->dastardosActor;
  entityStrategyPinataAnimalInst_s* const strategy = StrategyOf(dastardos);
  ml::mlVec flowerPos;
  ml::mlVec nearPos;
  ml::mlVec spot;
  // The original passes the flower on twice: both positions are the flower's.
  avatar::avatarPosGet(flower, &flowerPos);
  const actor::actorBodyInst_s* const body = actor::ActorOf(lists->dastardosControllerInst->dastardosActor)->body;
  const float size = body->actor->scale.z * body->radius;
  avatar::avatarPosGet(flower, &nearPos);
  const float nearest = size * 0.5f;
  // The original passes exclusive 1, region 0 and enabled 1 in r8 to r10 and source 0 on the stack.
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &nearPos, 1, 0, 1, 0, nearest, size) == 0) {
    support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &nearPos, 1, 0, 1, 0, nearest, size * 2.0f);
  }
  entityStrategyPinataAnimalMoveContext_s move{};
  move.animalStrategy = strategy;
  move.moveMask = 1;
  move.urgency = 1.0f;
  move.decel = 1;
  move.isPlayerDirected = 0;
  move.allowClipping = 0;
  move.ignoreActorOccupancy = 0;
  move.radiusThreshold = kNoRadius;
  move.isWillingToCrossBoundaries = 1;
  move.startMovingQuickly = 1;
  move.forceGardenRegion = 0;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.makeDestinationSafe = 0;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  entity::meMoveToPosition(&move, &spot);
  actor::actorMindInst_s* const mind = actor::ActorOf(dastardos)->mind;
  auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_TurnToFacePoint));
  auto* const pop = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(pop->extra.transitionDb, "supportPinataActorStateTransition_PopState");
  turn->extra.tolerance = 5.0f;
  turn->extra.targetPosition = flowerPos;
  return 0;
}
DETIP_NATIVE(sub_823C0B80, entitySceneControlPinataDastardosWalkToFlower);

// entitySceneControlPinataDastardosDoSomething(lists): Dastardos picks his next job. With a sick animal waiting to be
// collected he heads for it (approaching it, or walking through the obstacle while he concentrates). Without one he
// goes home, unless he concentrates: then he heads for an unused spawn point among the hubs his entry point allows (his
// mind's destination stack and the current sick animal cleared) and walks through the obstacle there. Returns the
// selector's answer.
uint32_t entitySceneControlPinataDastardosDoSomething(entitySceneControlPinataDastardosWorkspace_s* lists) {
  DastardosInst* const inst = lists->dastardosControllerInst;
  garden::gardenMain_s* const gardenData = SceneGarden(DastardosOf(inst)->scene);
  ds::dsLinkedListNode_s* const waiting = inst->listSickAnimalsWaitingForCollection.nextPtr;
  if (waiting != nullptr && NodeOf<SickAnimal>(waiting)->actor != nullptr) {
    entitySceneControlPinataDastardosSetDestinationSickAnimal(lists, NodeOf<SickAnimal>(waiting)->actor);
    const uint32_t id = lists->runtime.concentrateIsActive != 0 ? kStrategyWalkThroughObstacle : kStrategyApproachSickAnimal;
    return TryToDo(DastardosOf(lists->dastardosControllerInst), id);
  }
  if (lists->runtime.concentrateIsActive == 0) {
    return TryToDo(DastardosOf(inst), kStrategyReturnHome);
  }
  // Retail quirk: when the entry point asset does not open, the destination is whatever the frame held; natively zero.
  ml::mlVec pos{};
  uint8_t entryPoint[obj::kAidSize];
  int32_t hub = 0;
  uint8_t allowed[256];
  garden::meFindEntryPointAsset(entryPoint, kTagDastardos);
  if (AllowedSpawnHubs(entryPoint, allowed)) {
    garden::gardenWayPointsGetUnusedSpawnPoint(gardenData, allowed, &pos, &hub, 2, kTagDastardos, 0);
  }
  actor::ActorOf(DastardosOf(lists->dastardosControllerInst))->mind->destinationPositionIndex = 0;
  lists->runtime.currentSickAnimal = nullptr;
  DastardosInst* const target = lists->dastardosControllerInst;
  target->pathDestination = pos;
  return TryToDo(DastardosOf(lists->dastardosControllerInst), kStrategyWalkThroughObstacle);
}
DETIP_NATIVE(sub_823C0E00, entitySceneControlPinataDastardosDoSomething);

namespace {

// meDastardosAtHomeTick(lists): while Dastardos is home with a sick animal waiting to be collected: an animal the doctor
// (when she is out) already has leaves his lists. Else, once the player knows the doctor, his bundles load (sub state
// 0); before that the at home alert is said and waits to be seen (sub state 3).
void meDastardosAtHomeTick(DastardosLists* lists) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  ds::dsLinkedListNode_s* const waiting = lists->dastardosControllerInst->listSickAnimalsWaitingForCollection.nextPtr;
  if (waiting == nullptr || NodeOf<SickAnimal>(waiting)->actor == nullptr) {
    return;
  }
  scene::sceneControl_s* const doctorControl = garden::gardenMainGetDoctorController(garden);
  if (doctorControl != nullptr && DoctorOf(doctorControl)->doctorActor != nullptr) {
    avatar::avatarInst_s* const animal = NodeOf<SickAnimal>(waiting)->actor;
    if (DoctorHasAnimal(animal)) {
      entitySceneControlPinataDastardosRemoveAnimalFromLists(lists, animal);
      return;
    }
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctor, player::playerInstGetCurrentPlayer()) != 0) {
    DastardosInst* const inst = lists->dastardosControllerInst;
    inst->subState = kSubLoading;
    LoadBundles(inst);
    return;
  }
  lists->dastardosControllerInst->subState = kSubAlert;
  SayAtHomeAlert();
}
DETIP_NATIVE(sub_823C1358, meDastardosAtHomeTick);

// meTickSickAnimalLists(lists): while the doctor drives to her first patient every animal not yet triggered waits 10
// seconds more. Else each one's delay runs down by the scene's step; one whose delay runs out moves to the end of the
// waiting to be collected list, and the walk goes on from the node before it (or from the list's start).
void meTickSickAnimalLists(DastardosLists* lists) {
  constexpr float kHeldDelay = 10.0f;  // 0x8210A9F4
  DastardosInst* const inst = lists->dastardosControllerInst;
  scene::sceneControl_s* const doctorControl = garden::gardenMainGetDoctorController(ControllerGarden(&inst->base));
  if (doctorControl != nullptr && DoctorOf(doctorControl)->doctorDrivingToFirstPatient != 0) {
    ds::dsLinkedListNode_s* link = inst->listSickAnimalsNotYetTriggered.nextPtr;
    if (link == nullptr) {
      return;
    }
    for (; link != nullptr; link = link->nextPtr) {
      NodeOf<SickAnimal>(link)->timedelay = kHeldDelay;
    }
    return;
  }
  ds::dsLinkedListNode_s* previous = nullptr;
  ds::dsLinkedListNode_s* link = inst->listSickAnimalsNotYetTriggered.nextPtr;
  while (link != nullptr) {
    SickAnimal* const node = NodeOf<SickAnimal>(link);
    const float step = SceneStep(lists->dastardosControllerInst->base.scene);
    const float delay = node->timedelay;
    if (delay > 0.0f) {
      const float left = delay - step;
      node->timedelay = left;
      if (!(left > 0.0f)) {
        node->timedelay = 0.0f;
        UnlinkNode(link);
        scene::SceneListAppend(&lists->dastardosControllerInst->listSickAnimalsWaitingForCollection, link);
        link = previous != nullptr ? previous->nextPtr.get() : lists->dastardosControllerInst->listSickAnimalsNotYetTriggered.nextPtr.get();
        continue;
      }
    }
    previous = link;
    link = link->nextPtr;
  }
}
DETIP_NATIVE(sub_823C15F8, meTickSickAnimalLists);

// meTickInteruptActorsList(lists): each interrupting actor's time runs down by the scene's step; one whose time runs
// out, or that was handled, is taken out and freed. The first one left interrupts Dastardos (his selector keeps the
// strategy it had as its priority next one and takes 1072), unless he has no avatar or is in a strategy that cannot
// be interrupted; it is then marked handled.
void meTickInteruptActorsList(DastardosLists* lists) {
  DastardosInst* const inst = lists->dastardosControllerInst;
  app::appScene_s* const scene = inst->base.scene;
  avatar::avatarInst_s* const dastardos = inst->dastardosActor;
  entityStrategyPinataAnimalInst_s* const strategy = dastardos != nullptr ? StrategyOf(dastardos) : nullptr;
  const uint32_t current = dastardos != nullptr ? strategy->_strategy.strategyId : kStrategyNull;
  InteruptActor* chosen = nullptr;
  for (ds::dsLinkedListNode_s* link = inst->listInteruptActors.nextPtr; link != nullptr;) {
    ds::dsLinkedListNode_s* const next = link->nextPtr;
    InteruptActor* const node = NodeOf<InteruptActor>(link);
    const float step = SceneStep(scene);
    bool remove = false;
    const float time = node->timeTilExpire;
    if (time > 0.0f) {
      const float left = time - step;
      node->timeTilExpire = left;
      if (!(left > 0.0f)) {
        node->timeTilExpire = 0.0f;
        remove = true;
      }
    }
    if (!remove && node->handled != 0) {
      remove = true;
    }
    if (remove) {
      UnlinkNode(link);
      gl::glMemFree(node);
    } else if (chosen == nullptr) {
      chosen = node;
    }
    link = next;
  }
  if (chosen == nullptr) {
    return;
  }
  static constexpr uint32_t kUninterruptible[] = {kStrategyAtHome, kStrategyEnterGarden, kStrategyWalkThroughObstacle, kStrategyCollectSickAnimal, kStrategyExit, kStrategyNull};
  for (const uint32_t id : kUninterruptible) {
    if (current == id) {
      return;
    }
  }
  strategy->_selector.priorityNextStrategy = static_cast<int32_t>(current);
  if (SelectorTryToDo(strategy, kStrategyInterupted) != 0) {
    chosen->handled = 1;
  }
}
DETIP_NATIVE(sub_823C1888, meTickInteruptActorsList);

// The in garden sub state begins: Dastardos (of the garden's controller) is told to enter, his abilities are set, and
// his path object takes the controller's move away radius as its extra cost zone unless it is 0.
void BeginInGarden(DastardosInst* inst) {
  static constexpr uint32_t kAbilities[][2] = {{3, 0}, {4, 1}, {17, 1}, {23, 0}, {5, 1}, {9, 0}, {122, 0}, {2, 1}};
  garden::gardenMain_s* const gardenData = JuiceGarden(inst->dastardosActor);
  TryToDo(DastardosOf(ControllerOf(gardenData)), kStrategyEnterGarden);
  for (const auto& ability : kAbilities) {
    support::supportPinataMsg_Send_AbilityModify(inst->dastardosActor, ability[0], ability[1]);
  }
  const DastardosInst* const controller = ControllerOf(gardenData);
  if (controller == nullptr) {
    return;
  }
  const float radius = controller->actorMoveAwayRadius;
  if (radius == 0.0f) {
    return;
  }
  scene::scenePathObject_s* const pathObject = inst->dastardosActor->_pathObject.pathObject;
  *scene::scenePathObjectGetExtraCostRadius(pathObject) = radius;
  *scene::scenePathObjectGetFlags(pathObject) |= kPathObjectExtraCostZone;
}

// entitySceneControlPinataDastardos_meSetSubState(inst, subState): the sub state set, and its start: the bundles load
// (0), the at home alert is said (3), or he enters the garden (4).
void entitySceneControlPinataDastardos_meSetSubState(DastardosInst* inst, int32_t subState) {
  inst->subState = subState;
  switch (subState) {
    case kSubLoading:
      LoadBundles(inst);
      break;
    case kSubAlert:
      SayAtHomeAlert();
      break;
    case kSubInGarden:
      BeginInGarden(inst);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823C1D58, entitySceneControlPinataDastardos_meSetSubState);

// meCreateDastardos(inst): without an avatar, Dastardos is spawned (under a budget exception for his tag) at an unused
// spawn point among the hubs his entry point allows, and that hub is marked in use by him; 0 when he could not be
// made. Then his strategy starts as entering the garden and his body's initial state is 59. 1.
int32_t meCreateDastardos(DastardosInst* inst) {
  if (cheats::cheatsNoPesters()) {  // native only: the cheat No Pesters (game/cheats)
    return 0;
  }
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const gardenData = SceneGarden(scene);
  if (inst->dastardosActor == nullptr) {
    int32_t hub = 0;
    uint8_t entryPoint[obj::kAidSize];
    // Retail quirk: when the entry point asset does not open, he is made at whatever the frame held; natively zero.
    ml::mlVec pos{};
    uint8_t allowed[256];
    garden::meFindEntryPointAsset(entryPoint, kTagDastardos);
    if (AllowedSpawnHubs(entryPoint, allowed)) {
      garden::gardenWayPointsGetUnusedSpawnPoint(gardenData, allowed, &pos, &hub, 1, kTagDastardos, 0);
    }
    garden::gardenBudgetSetException(kTagDastardos, 2);
    inst->dastardosActor = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &kZeroRot, kTagDastardos, 0u, 0, 1.0f, 1.0f);
    garden::gardenBudgetSetException(1, 46);
    avatar::avatarInst_s* const avatar = inst->dastardosActor;
    if (avatar == nullptr) {
      return 0;
    }
    garden::gardenWayPointsSetHubInUse(gardenData, hub, avatar->objectInstance._id.complete.id, 1);
  }
  actor::ActorOf(inst->dastardosActor)->strategy->initialStrategyId = kStrategyEnterGarden;
  BodyOf(inst->dastardosActor)->actorBody._state.initialStateId = kBodyStateWalkOut;
  return 1;
}
DETIP_NATIVE(sub_823C1F28, meCreateDastardos);

// The loading sub state: once his bundles are in and he is made, the bundles are let go, his journal entry unlocked,
// the doctor stat set for the player, and he is on his way (sub state 2).
void TickLoading(DastardosInst* inst) {
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) == 0 || meCreateDastardos(inst) == 0) {
    return;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  support::supportPinataMsg_Send_JournalEntryUnlock(kTagDastardos);
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatDoctor, 1);
  inst->subState = kSubOnHisWay;
}

// The alert sub state: once the at home alert (if any) was seen, the doctor alert is due and his bundles load.
void TickAlert(DastardosInst* inst, DastardosLists* lists) {
  const uint32_t alert = lists->runtime.cutsceneHandle;
  if (alert != 0 && ui::uiGameAlertCheckViewed(alert) == 0) {
    return;
  }
  lists->runtime.sendDoctorAlert = 1;
  inst->subState = kSubLoading;
  LoadBundles(inst);
}

// His alpha fades from the starting alpha to the wanted one over the fade duration (the fade time runs on unscaled
// frame seconds; a zero duration jumps there), and his juice's alpha comes down to it.
void TickFade(DastardosLists* lists) {
  const DastardosInst* const controller = lists->dastardosControllerInst;
  if (controller == nullptr || controller->dastardosActor == nullptr) {
    return;
  }
  entitySceneControlPinataDastardosInstRuntime_s& runtime = lists->runtime;
  const float wanted = runtime.wantedAlphaValue;
  float alpha = runtime.currentAlphaValue;
  if (alpha != wanted) {
    const float time = runtime.currentFadeTime + app::appGetDeltaTick();
    runtime.currentFadeTime = time;
    const float duration = runtime.fadeDuration;
    float share = 1.0f;
    if (duration != 0.0f) {
      const float ratio = time / duration;
      share = ratio > 1.0f ? 1.0f : std::max(0.0f, ratio);
    }
    const float start = runtime.startingAlphaValue;
    alpha = start + (wanted - start) * share;
    runtime.currentAlphaValue = alpha;
  }
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(controller->dastardosActor);
  if (juice != nullptr && alpha < juice->colour.alpha) {
    juice->colour.alpha = alpha;
  }
}

// The in garden sub state: his surface costs (exterior surfaces allowed while he may become a resident), kept to the
// garden, then the stuck state, the sick animal and interrupt lists, the doctor's proximity and his fade.
void TickInGarden(DastardosLists* lists) {
  avatar::avatarInst_s* const dastardos = DastardosOf(lists->dastardosControllerInst);
  actor::actorMindInst_s* const mind = actor::ActorOf(dastardos)->mind;
  avatar::avatarInst_s* const actor = mind->actor;
  auto* const animalMind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind);
  entity::entityMindPinataAnimal_meAdjustSurfaceCosts(animalMind, animalMind->willCrossReluctantSurfaces, 1, CanBecomeResident(actor) ? 1u : 0u);
  support::supportPinataHelperRestrictMovementToGarden(dastardos);
  meTickStuckState(lists);
  meTickSickAnimalLists(lists);
  meTickInteruptActorsList(lists);
  meTickDoctorProximity(lists);
  TickFade(lists);
}

// entitySceneControlPinataDastardos_meInstTick(inst): the clock steps on and the net sync ticks first; then the sub
// state of the garden's controller ticks: loading, at home (the sick animal lists and the home tick), the alert, in
// the garden.
void entitySceneControlPinataDastardos_meInstTick(DastardosInst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  DastardosLists* const lists = ListsOf(SceneGarden(scene));
  const float step = SceneStep(scene);
  inst->base.clock += step;
  obj::objNetSyncTick(&inst->base.objInstance, scene);
  switch (lists->dastardosControllerInst->subState) {
    case kSubLoading:
      TickLoading(inst);
      break;
    case kSubAtHome:
      meTickSickAnimalLists(lists);
      meDastardosAtHomeTick(lists);
      break;
    case kSubAlert:
      TickAlert(inst, lists);
      break;
    case kSubInGarden:
      TickInGarden(lists);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823C0358, entitySceneControlPinataDastardos_meInstTick);

// An avatar gone: it is no longer his avatar or his house, and an unclassified one leaves his lists (and the reward
// lists, for a pest).
void OnAvatarGone(DastardosInst* inst, avatar::avatarInst_s* avatar) {
  const int32_t tag = avatar->_pinata.tag;
  const int32_t classified = support::supportPinataTagClassify(tag);
  if (inst->dastardosActor.get() == avatar) {
    inst->dastardosActor = nullptr;
  } else if (inst->dastardosHouse.get() == avatar) {
    inst->dastardosHouse = nullptr;
  }
  if (classified != 0) {
    return;
  }
  entitySceneControlPinataDastardosRemoveAnimalFromLists(ListsOf(garden::gardenMainGetGarden()), avatar);
  if (support::supportPinataTagIsPest(tag) == 0) {
    return;
  }
  DastardosLists* const lists = ListsOf(garden::gardenMainGetGarden());
  entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(lists, avatar);
  entitySceneControlPinataDastardosRemovePestFromRewardedList(lists, avatar);
}

// The controller becomes the garden's, fully shown (current and wanted alpha 1) and at home.
void OnBegin(DastardosInst* inst) {
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  DastardosLists* const lists = ListsOf(garden);
  if (lists->dastardosControllerInst.get() != inst) {
    lists->dastardosControllerInst = inst;
  }
  DastardosInst* const controller = lists->dastardosControllerInst;
  lists->runtime.wantedAlphaValue = 1.0f;
  lists->runtime.currentAlphaValue = 1.0f;
  controller->subState = kSubAtHome;
}

// Every node of the controller's list taken out through `remove(lists, avatar)`, the controller's list read again each
// time. A node `remove` does not take out is met again.
using RemoveFunc = int32_t (*)(DastardosLists* lists, avatar::avatarInst_s* avatar);
void EmptyList(DastardosLists* lists, ds::dsLinkedListNode_s DastardosInst::* list, RemoveFunc remove) {
  for (ds::dsLinkedListNode_s* link = (lists->dastardosControllerInst.get()->*list).nextPtr; link != nullptr; link = (lists->dastardosControllerInst.get()->*list).nextPtr) {
    remove(lists, NodeOf<DastardosNode>(link)->avatar);
  }
}

// Every list emptied, his avatar removed, and the garden's lists left without a controller.
void OnShutdown(DastardosInst* inst) {
  DastardosLists* const lists = ListsOf(ControllerGarden(&inst->base));
  EmptyList(lists, &DastardosInst::listSickAnimalsNotYetTriggered, entitySceneControlPinataDastardosRemoveAnimalFromNotYetTriggeredList);
  EmptyList(lists, &DastardosInst::listSickAnimalsWaitingForCollection, entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList);
  EmptyList(lists, &DastardosInst::listPestsWaitingForReward, entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList);
  EmptyList(lists, &DastardosInst::listRewardedPests, entitySceneControlPinataDastardosRemovePestFromRewardedList);
  EmptyList(lists, &DastardosInst::listFlowersAtGrave, entitySceneControlPinataDastardosRemoveFlowerFromLists);
  EmptyList(lists, &DastardosInst::listFlowersInDedosGarden, entitySceneControlPinataDastardosRemoveFlowerFromLists);
  EmptyList(lists, &DastardosInst::listFlowersInDastardosGarden, entitySceneControlPinataDastardosRemoveFlowerFromLists);
  EmptyList(lists, &DastardosInst::listProcessedInteruptActors, entitySceneControlPinataDastardosRemoveInteruptFromLists);
  EmptyList(lists, &DastardosInst::listInteruptActors, entitySceneControlPinataDastardosRemoveInteruptFromLists);
  avatar::avatarInst_s* const avatar = inst->dastardosActor;
  if (avatar != nullptr) {
    scene::sceneAvatarRemoveInstX(avatar);
    inst->dastardosActor = nullptr;
  }
  lists->dastardosControllerInst = nullptr;
}

// A sick animal of his garden's requirements, not yet in his lists, that is not protected (no resident to be, no bonus
// 6, and of tag class 0 not flagged by its body) and stands in garden region 3 goes on the not yet triggered list with
// its delay (the poisoned one, or the sick one scaled by the garden's factor while its count is positive); a pest also
// leaves the reward lists. A healed one leaves his lists, and when it was his current one he drops his goals and picks
// his next job (retail: the removal already cleared the current one, so that only happens for none).
void OnSickStateNotify(DastardosInst* inst, const MsgSickState* msg) {
  constexpr uint32_t kBonusDastardosProof = 6;
  constexpr int32_t kRegionCollect = 3;
  avatar::avatarInst_s* const animal = msg->animal;
  if (requirements::requirementsMetFromTag(JuiceGarden(animal), kTagDastardos, 0, nullptr, nullptr) == 0) {
    return;
  }
  if (animal->_pinata.tagClass == 0 && reinterpret_cast<const entity::entityBodyPinataAnimalInst_s*>(actor::ActorOf(animal)->body.get())->isWildcard != 0) {
    return;
  }
  if (CanBecomeResident(animal) || pinataactor::pinataactorAccessoryGetBonus(animal, kBonusDastardosProof) != 0 || modding::variants::VariantImmune(animal, modding::variants::Immunity::kDastardos)) {  // the last native only: a mod's variant
    return;
  }
  DastardosLists* const lists = ListsOf(ControllerGarden(&inst->base));
  if (msg->sick == 0) {
    entitySceneControlPinataDastardosRemoveAnimalFromLists(lists, animal);
    if (lists->runtime.currentSickAnimal.get() != msg->animal.get()) {
      return;
    }
    lists->runtime.currentSickAnimal = nullptr;
    DastardosInst* const controller = lists->dastardosControllerInst;
    if (controller->dastardosActor != nullptr) {
      actor::actorMindGoalListClear(actor::ActorOf(DastardosOf(controller))->mind);
    }
    entitySceneControlPinataDastardosDoSomething(lists);
    return;
  }
  DastardosInst* const controller = lists->dastardosControllerInst;
  if (FindNode(&controller->listSickAnimalsNotYetTriggered, animal) != nullptr || FindNode(&controller->listSickAnimalsWaitingForCollection, animal) != nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarInst_s* const subject = msg->animal;
  garden::gardenMain_s* const gardenData = SceneGarden(subject->scene);
  avatar::avatarPosGet(subject, &pos);
  if (garden::gardenRegionGetRegionIdFromPosition(gardenData, &pos) != kRegionCollect) {
    return;
  }
  auto* const node = static_cast<SickAnimal*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(SickAnimal))));
  avatar::avatarInst_s* const sick = msg->animal;
  node->actor = sick;
  node->tag = sick->_pinata.tag;
  DastardosInst* const owner = lists->dastardosControllerInst;
  if (msg->poisoned != 0) {
    node->timedelay = owner->timeDelayBeforeCollectingPoisonedPinata;
  } else {
    float delay = owner->timeDelayBeforeCollectingSickPinata;
    garden::gardenMain_s* const ownerGarden = ControllerGarden(&owner->base);
    const float factor = garden::gardenMainGetSickDelayScale(ownerGarden);
    if (garden::gardenMainGetSickDelayCount(ownerGarden) > 0) {
      delay *= factor;
    }
    node->timedelay = delay;
  }
  scene::SceneListAppend(&lists->dastardosControllerInst->listSickAnimalsNotYetTriggered, &node->listNode);
  if (support::supportPinataTagIsPest(msg->animal->_pinata.tag) == 0) {
    return;
  }
  avatar::avatarInst_s* const pest = msg->animal;
  entitySceneControlPinataDastardosRemovePestFromWaitingForRewardList(lists, pest);
  entitySceneControlPinataDastardosRemovePestFromRewardedList(lists, pest);
}

// A flower to kill goes on the list of where it is (at the grave 2, in Dedos' garden 0, else in his garden 1), with
// its tag.
void OnFlowerNotify(DastardosInst* inst, const MsgFlower* msg) {
  auto* const node = static_cast<Flower*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(Flower))));
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  avatar::avatarInst_s* const flower = msg->flower;
  node->avatar = flower;
  node->tag = avatar::pinataActorGetClassTag(flower);
  ds::dsLinkedListNode_s DastardosInst::* list = &DastardosInst::listFlowersInDastardosGarden;
  int32_t location = 1;
  if (msg->atGrave != 0) {
    list = &DastardosInst::listFlowersAtGrave;
    location = 2;
  } else if (msg->inDedosGarden != 0) {
    list = &DastardosInst::listFlowersInDedosGarden;
    location = 0;
  }
  node->location = location;
  scene::SceneListAppend(&(ControllerOf(garden)->*list), &node->listNode);
}

// An actor interrupts Dastardos (unless he is at home): it goes on the interrupt list for its seconds (5 for 0; the
// controller's hit or water lifespan for tags 387 and 383), with its interrupt duration and tag.
void OnActorInterupt(DastardosInst* inst, const MsgActorInterupt* msg) {
  constexpr int32_t kTagLifespanA = 387;
  constexpr int32_t kTagLifespanB = 383;
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  if (ControllerOf(garden)->subState == kSubAtHome) {
    return;
  }
  auto* const node = static_cast<InteruptActor*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(InteruptActor))));
  node->interruptDuration = msg->interruptDuration;
  avatar::avatarInst_s* const actor = msg->actor;
  node->actor = actor;
  node->handled = 0;
  node->tag = actor->_pinata.tag;
  float seconds = msg->seconds;
  if (seconds == 0.0f) {
    seconds = 5.0f;
  }
  node->timeTilExpire = seconds;
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagLifespanA || tag == kTagLifespanB) {
    node->timeTilExpire = ControllerOf(garden)->lifespanOfHitOrWaterInterupt;
  }
  scene::SceneListAppend(&ControllerOf(garden)->listInteruptActors, &node->listNode);
}

// A pest (not a decoy) entered a region: its node in the rewarded or the waiting for reward list takes it.
void OnPestRegion(const MsgPestRegion* msg) {
  avatar::avatarInst_s* const pest = msg->pest;
  garden::gardenMain_s* const gardenData = SceneGarden(pest->scene);
  if (support::supportPinataObjIsDecoy(pest) != 0) {
    return;
  }
  DastardosInst* const controller = ControllerOf(gardenData);
  const int32_t region = msg->region;
  DastardosNode* node = FindNode(&controller->listRewardedPests, msg->pest);
  if (node == nullptr) {
    node = FindNode(&controller->listPestsWaitingForReward, msg->pest);
  }
  if (node != nullptr) {
    reinterpret_cast<Pest*>(node)->region = region;
  }
}

// entitySceneControlPinataDastardos_meInstMessage(inst, msg): the controller's messages: 160 an avatar gone, 163 the
// scene begins, 167 it ends (every list emptied), 173 the service freed (his bundles load again while loading), 253 he
// arrived (into the garden), 316 and 317 an avatar taken away, 455 he is stunned, 609 a sick state, 610 a flower to
// kill, 611 an actor interrupting him, 612 passed on to him, 613 a pest's region, 614 a door painted. Then the scene
// controller's handler.
void entitySceneControlPinataDastardos_meInstMessage(DastardosInst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgAvatarGone = 160;
  constexpr uint32_t kMsgBegin = 163;
  constexpr uint32_t kMsgShutdown = 167;
  constexpr uint32_t kMsgLoad = 173;
  constexpr uint32_t kMsgArrived = 253;
  constexpr uint32_t kMsgYoink = 316;
  constexpr uint32_t kMsgYoinkToo = 317;
  constexpr uint32_t kMsgStunned = 455;
  constexpr uint32_t kMsgSickStateNotify = 609;
  constexpr uint32_t kMsgFlowerNotify = 610;
  constexpr uint32_t kMsgActorInterupt = 611;
  constexpr uint32_t kMsgForward = 612;
  constexpr uint32_t kMsgPestRegion = 613;
  constexpr uint32_t kMsgDoorPainted = 614;
  constexpr int32_t kDoorDastardos = 643;
  constexpr int32_t kDoorDedos = 644;
  avatar::avatarInst_s* const msgAvatar = AsMsg<entityScenePinataMsgAvatar_s>(msg)->avatar;
  switch (msg->id) {
    case kMsgAvatarGone:
      OnAvatarGone(inst, msgAvatar);
      break;
    case kMsgBegin:
      OnBegin(inst);
      break;
    case kMsgShutdown:
      OnShutdown(inst);
      break;
    case kMsgLoad:
      if (inst->subState == kSubLoading) {
        inst->subState = kSubLoading;
        LoadBundles(inst);
      }
      break;
    case kMsgArrived: {
      DastardosInst* const controller = ControllerOf(ControllerGarden(&inst->base));
      if (controller->dastardosActor.get() == msgAvatar) {
        entitySceneControlPinataDastardos_meSetSubState(controller, kSubInGarden);
      }
      break;
    }
    case kMsgYoink:
    case kMsgYoinkToo:
      meEntitySceneControlPinataDastardosYoinkAvatar(inst, msgAvatar);
      break;
    case kMsgStunned: {
      avatar::avatarInst_s* const avatar = inst->dastardosActor;
      if (avatar != nullptr) {
        auto* const goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAddToHead(actor::ActorOf(avatar)->mind, actor::actorMindGoalId_GoToStateUsingButtons));
        CopyName(goal->extra.transitionDb, "supportPinataActorStateTransition_Stunned");
      }
      break;
    }
    case kMsgSickStateNotify:
      OnSickStateNotify(inst, AsMsg<MsgSickState>(msg));
      break;
    case kMsgFlowerNotify:
      OnFlowerNotify(inst, AsMsg<MsgFlower>(msg));
      break;
    case kMsgActorInterupt:
      OnActorInterupt(inst, AsMsg<MsgActorInterupt>(msg));
      break;
    case kMsgForward: {
      avatar::avatarInst_s* const dastardos = ControllerOf(ControllerGarden(&inst->base))->dastardosActor;
      if (dastardos != nullptr) {
        SendMsg(&dastardos->objectInstance, msg);
      }
      break;
    }
    case kMsgPestRegion:
      OnPestRegion(AsMsg<MsgPestRegion>(msg));
      break;
    case kMsgDoorPainted: {
      DastardosLists* const lists = ListsOf(ControllerGarden(&inst->base));
      const int32_t door = AsMsg<MsgDoor>(msg)->door;
      if (door == kDoorDastardos) {
        lists->runtime.dastardosDoorHasBeenPainted = 1;
      } else if (door == kDoorDedos) {
        // Retail quirk: Dedos' door clears its painted flag where Dastardos' sets his.
        lists->runtime.dedosDoorHasBeenPainted = 0;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823BF768, entitySceneControlPinataDastardos_meInstMessage);

// The timing sub structure's members (saved unregistered as "timing").
int32_t TimingSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosTiming_s* timing) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosTiming_s));
  serialise::RWFloat(stream, &timing->enterGardenTime, "enterGardenTime");
  serialise::RWFloat(stream, &timing->leaveGardenTime, "leaveGardenTime");
  serialise::RWFloat(stream, &timing->enterGardenRandomFactor, "enterGardenRandomFactor");
  serialise::RWFloat(stream, &timing->leaveGardenRandomFactor, "leaveGardenRandomFactor");
  return 1;
}

}  // namespace

// entitySceneControlPinataDastardosInst_Serialise(stream, inst): the controller (968 bytes on the guest):
// dastardosActor, dastardosHouse, timing (an unregistered sub structure), his tuning floats, aStarSearchDepth,
// pathDestination, intoHomeVertexPathStartPos and EndPos, sweetAcceleration, delayBeforeCollectingSweets,
// collectSweetEmitterAid, his nine lists (sick animals not yet triggered and waiting for collection, flowers in Dedos'
// garden, at the grave and in his garden, pests waiting for reward and rewarded, interrupting and processed
// interrupting actors), subState (its result not kept) and isStuck.
int32_t entitySceneControlPinataDastardosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDastardosInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeTiming = 19;
  constexpr uint32_t kNodeSickAnimal = 40012;
  constexpr uint32_t kNodeFlower = 40007;
  constexpr uint32_t kNodePest = 40011;
  constexpr uint32_t kNodeInterupt = 40009;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDastardosInst_s));
  RWPointer(stream, &inst->dastardosActor, "dastardosActor");
  RWPointer(stream, &inst->dastardosHouse, "dastardosHouse");
  RWStructure(stream, &inst->timing, "timing", kNodeTiming, 0, TimingSerialise);
  RWFloat(stream, &inst->stickHittingRange, "stickHittingRange");
  RWFloat(stream, &inst->timeDelayBeforeCollectingSickPinata, "timeDelayBeforeCollectingSickPinata");
  RWFloat(stream, &inst->timeDelayBeforeCollectingPoisonedPinata, "timeDelayBeforeCollectingPoisonedPinata");
  RWFloat(stream, &inst->maxLengthOfPathSegment, "maxLengthOfPathSegment");
  RWFloat(stream, &inst->walkSpeed, "walkSpeed");
  RWFloat(stream, &inst->ruffianProximityRadius, "ruffianProximityRadius");
  RWFloat(stream, &inst->pestProximityRadius, "pestProximityRadius");
  RWFloat(stream, &inst->timeTilNextReward, "timeTilNextReward");
  RWFloat(stream, &inst->actorMoveAwayRadius, "actorMoveAwayRadius");
  RWFloat(stream, &inst->seedosLeaveHouseTimeRemaining, "seedosLeaveHouseTimeRemaining");
  RWFloat(stream, &inst->doctorTriggerDistanceSqr, "doctorTriggerDistanceSqr");
  RWFloat(stream, &inst->lifespanOfHitOrWaterInterupt, "lifespanOfHitOrWaterInterupt");
  RWFloat(stream, &inst->ruffianTalkTime, "ruffianTalkTime");
  RWInt(stream, &inst->aStarSearchDepth, "aStarSearchDepth");
  RWStructure(stream, &inst->pathDestination, "pathDestination", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &inst->intoHomeVertexPathStartPos, "intoHomeVertexPathStartPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &inst->intoHomeVertexPathEndPos, "intoHomeVertexPathEndPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &inst->sweetAcceleration, "sweetAcceleration");
  RWFloat(stream, &inst->delayBeforeCollectingSweets, "delayBeforeCollectingSweets");
  SerialiseAidText(stream, inst->collectSweetEmitterAid, "collectSweetEmitterAid");
  SerialiseNodeList(stream, &inst->listSickAnimalsNotYetTriggered, "listSickAnimalsNotYetTriggered_sentinel", "listSickAnimalsNotYetTriggered", kNodeSickAnimal, entitySceneControlPinataDastardosSickAnimal_Serialise);
  SerialiseNodeList(stream, &inst->listSickAnimalsWaitingForCollection, "listSickAnimalsWaitingForCollection_sentinel", "listSickAnimalsWaitingForCollection", kNodeSickAnimal, entitySceneControlPinataDastardosSickAnimal_Serialise);
  SerialiseNodeList(stream, &inst->listFlowersInDedosGarden, "listFlowersInDedosGarden_sentinel", "listFlowersInDedosGarden", kNodeFlower, entitySceneControlPinataDastardosFlowerToBeKilled_Serialise);
  SerialiseNodeList(stream, &inst->listFlowersAtGrave, "listFlowersAtGrave_sentinel", "listFlowersAtGrave", kNodeFlower, entitySceneControlPinataDastardosFlowerToBeKilled_Serialise);
  SerialiseNodeList(stream, &inst->listFlowersInDastardosGarden, "listFlowersInDastardosGarden_sentinel", "listFlowersInDastardosGarden", kNodeFlower, entitySceneControlPinataDastardosFlowerToBeKilled_Serialise);
  SerialiseNodeList(stream, &inst->listPestsWaitingForReward, "listPestsWaitingForReward_sentinel", "listPestsWaitingForReward", kNodePest, entitySceneControlPinataDastardosPest_Serialise);
  SerialiseNodeList(stream, &inst->listRewardedPests, "listRewardedPests_sentinel", "listRewardedPests", kNodePest, entitySceneControlPinataDastardosPest_Serialise);
  SerialiseNodeList(stream, &inst->listInteruptActors, "listInteruptActors_sentinel", "listInteruptActors", kNodeInterupt, entitySceneControlPinataDastardosInteruptActor_Serialise);
  SerialiseNodeList(stream, &inst->listProcessedInteruptActors, "listProcessedInteruptActors_sentinel", "listProcessedInteruptActors", kNodeInterupt, entitySceneControlPinataDastardosInteruptActor_Serialise);
  RWIntLeaveSuccess(stream, &inst->subState, "subState");
  RWBool(stream, &inst->isStuck, "isStuck");
  return 1;
}
DETIP_NATIVE(sub_823C31C8, entitySceneControlPinataDastardosInst_Serialise);

// entitySceneControlPinataDastardosClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataDastardosClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataDastardos_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataDastardos_meInstTick>;
  });
}
DETIP_NATIVE(sub_823BF568, entitySceneControlPinataDastardosClassFuncGet);

// The Dastardos getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataDastardosInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataDastardos, entitySceneControlPinataDastardosClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataDastardos), serialise::SerialiseFuncOf<entitySceneControlPinataDastardosInst_s, entitySceneControlPinataDastardosInst_Serialise>);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(avatar::avatarInst_s, _mtx) + offsetof(avatar::avatarMtx_s, basis) == 656 && offsetof(pinataactor::pinataactorBodyInst_s, hit) + offsetof(pinataactor::pinataactorBodyHit_s, sphere) + offsetof(pinataactor::pinataactorBodyHitSphere_s, offset) == 1212);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _moveRequest) == 2848 && offsetof(entityStrategyPinataAnimalInst_s, subState) == 4904 && offsetof(entityStrategyPinataAnimalInst_s, _controller) == 1764);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _selector) + offsetof(entityStrategyPinataSelector_s, priorityNextStrategy) == 156);
static_assert(sizeof(MsgSickState) == 16 && sizeof(MsgFlower) == 16 && sizeof(MsgActorInterupt) == 16 && sizeof(MsgPestRegion) == 12);
#endif

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity::scenecontrol {

namespace {

entitySceneControlPinataDastardosInst_s* ControllerOf(scene::sceneControlObjInst_s* controller) {
  return reinterpret_cast<entitySceneControlPinataDastardosInst_s*>(controller);
}

entityStrategyDastardosNode_s* NodeOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<entityStrategyDastardosNode_s*>(node);
}

}  // namespace

scene::sceneControlObjInst_s* entitySceneControlPinataDastardosWorkspaceGetController(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(workspace->dastardosControllerInst.get());
}

uint32_t* entitySceneControlPinataDastardosWorkspaceGetDoorFlag(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.dastardosDoorHasBeenPainted;
}

int32_t* entitySceneControlPinataDastardosWorkspaceGetOrdersDue(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return reinterpret_cast<int32_t*>(&workspace->runtime.dedosDoorHasBeenPainted);
}

Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetRewardedPest(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.currentPest;
}

Ptr<avatar::avatarInst_s>* entitySceneControlPinataDastardosWorkspaceGetGrave(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.currentSickAnimal;
}

ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointA(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.obstruction.posInFront;
}

ml::mlVec* entitySceneControlPinataDastardosWorkspaceGetPointB(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.obstruction.posBehind;
}

int32_t* entitySceneControlPinataDastardosWorkspaceGetMode(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.pathMode;
}

int32_t* entitySceneControlPinataDastardosWorkspaceGetPreviousMode(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.pathModePrev;
}

float* entitySceneControlPinataDastardosWorkspaceGetAnimTime(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.currentAlphaValue;
}

float* entitySceneControlPinataDastardosWorkspaceGetAnimEnd(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.wantedAlphaValue;
}

float* entitySceneControlPinataDastardosWorkspaceGetAnimFrom(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.startingAlphaValue;
}

float* entitySceneControlPinataDastardosWorkspaceGetAnimSeconds(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.fadeDuration;
}

float* entitySceneControlPinataDastardosWorkspaceGetAnimElapsed(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.currentFadeTime;
}

uint32_t* entitySceneControlPinataDastardosWorkspaceGetHitsDisabled(entitySceneControlPinataDastardosWorkspace_s* workspace) {
  return &workspace->runtime.concentrateIsActive;
}

avatar::avatarInst_s* entitySceneControlPinataDastardosGetActor(const scene::sceneControlObjInst_s* controller) {
  return reinterpret_cast<const entitySceneControlPinataDastardosInst_s*>(controller)->dastardosActor;
}

float* entitySceneControlPinataDastardosGetTime(scene::sceneControlObjInst_s* controller) {
  return &ControllerOf(controller)->timeTilNextReward;
}

ml::mlVec* entitySceneControlPinataDastardosGetDestination(scene::sceneControlObjInst_s* controller) {
  return &ControllerOf(controller)->pathDestination;
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstSickAnimal(scene::sceneControlObjInst_s* controller) {
  return NodeOf(ControllerOf(controller)->listSickAnimalsWaitingForCollection.nextPtr);
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDedosGarden(scene::sceneControlObjInst_s* controller) {
  return NodeOf(ControllerOf(controller)->listFlowersInDedosGarden.nextPtr);
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstFlowerInDastardosGarden(scene::sceneControlObjInst_s* controller) {
  return NodeOf(ControllerOf(controller)->listFlowersInDastardosGarden.nextPtr);
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstPestToReward(scene::sceneControlObjInst_s* controller) {
  return NodeOf(ControllerOf(controller)->listPestsWaitingForReward.nextPtr);
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetFirstInterruption(scene::sceneControlObjInst_s* controller) {
  return NodeOf(ControllerOf(controller)->listInteruptActors.nextPtr);
}

entityStrategyDastardosNode_s* entitySceneControlPinataDastardosGetPestsRewardedSentinel(scene::sceneControlObjInst_s* controller) {
  return NodeOf(&ControllerOf(controller)->listRewardedPests);
}

}  // namespace detip::native::entity::scenecontrol
