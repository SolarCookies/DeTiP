// entity_scenecontrol_pinata_helpers, native: the pinata helpers scene controller. It keeps a helper type for every
// usable hired help tag, sends helpers out into the garden as the type's counts allow (new ones, or ones held back in
// the village), takes them back in when they return, counts the contracts made and taken back, and runs the contract
// check timer.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/stats/stats.h"
#include "game/tags/tags_save.h"

namespace detip::native::entity::scenecontrol {

namespace {

using HelperType = entitySceneControlPinataHelpersHelperTypeData_s;
using HelperList = entitySceneControlPinataHelpersHelperTypeList_s;
using HelperNode = entitySceneControlPinataHelpersIndividualData_s;

constexpr int32_t kFirstHelperTag = 382;
constexpr int32_t kHelperTagCount = 47;
constexpr int32_t kRetryTicks = 60;        // the controller's wait after a type sent a helper
constexpr int32_t kTypeRetryTicks = 47;    // a type's own wait
constexpr uint32_t kStrategyWalkOut = 1120;
constexpr uint32_t kStrategyInVillage = 1141;
constexpr int32_t kApproachModeOut = 3;    // the strategy's approach mode of a helper sent out
constexpr uint32_t kBodyStateWalkOut = 59;

// The pinata body's flag bytes the helpers set and read (their guest offsets less 0x410).
constexpr uint32_t kFlagHelperOut = 11;         // +1051
constexpr uint32_t kFlagForHire = 113;          // +1153
constexpr uint32_t kFlagContractRan = 117;      // +1157
constexpr uint32_t kFlagSentHomeEarly = 119;    // +1159
constexpr uint32_t kFlagSentHomeEarly2 = 145;   // +1185

// The interrupt mask the helpers' strategies handle (0x820E6D40).
constexpr interruptMask_s kInterruptMask{{0x1FFFFFFFu, 0x2FFFFFFFu}};

// The contract timer: 5 to 15 seconds, by a random seed (its float in [0, 1) times 10 plus 5).
constexpr float kTimerLeast = 5.0f;   // 0x820E6E90
constexpr float kTimerRange = 10.0f;  // 0x8210A9F4
float NextContractTimer(uint32_t seed) {
  return RandomUnitOf(seed, 1.0f) * kTimerRange + kTimerLeast;
}

// A zero rotation (0x8211A2EC).
constexpr ml::mlRot_s kZeroRot{};

// An avatar's strategy as the entity pinata animal strategy it is.
entityStrategyPinataAnimalInst_s* StrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

// An avatar's body as the pinata body it is.
pinataactor::pinataactorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
}

// The controller as the avatar the strategy's controller field takes.
avatar::avatarInst_s* AsController(entitySceneControlPinataHelpersInst_s* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

// A helper node taken out of its list (its neighbours joined, its links cleared) and freed.
void FreeHelperNode(HelperNode* node) {
  UnlinkNode(&node->listNode);
  gl::glMemFree(node);
}

// The type of an index in the lists.
HelperType* TypeAt(HelperList* lists, int32_t index) {
  return lists->type.get() + index;
}

// Whether an avatar's juice is in a state the counts follow (its owner 0, 8 or 9), the state handed back.
bool IsCountedHelper(const avatar::avatarInst_s* avatar, int32_t& state) {
  state = JuiceOf(avatar)->owner;
  return state == 0 || state == 8 || state == 9;
}

// Every node of a helper list holding the avatar freed. Whether one was.
bool FreeHelperNodesOf(ds::dsLinkedListNode_s* first, const avatar::avatarInst_s* avatar) {
  bool found = false;
  for (ds::dsLinkedListNode_s* link = first; link != nullptr;) {
    HelperNode* const current = NodeOf<HelperNode>(link);
    link = link->nextPtr;
    if (current->helper.get() == avatar) {
      FreeHelperNode(current);
      found = true;
    }
  }
  return found;
}

}  // namespace

// meGetSize(sizeInfo): an instance and its parameters (176 and 264 bytes on the guest).
namespace {
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataHelpersInst_s, entitySceneControlPinataHelpersParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823D8DB8, meGetSize);
}  // namespace

// entitySceneControlPinataHelpersIndividualData_Serialise(stream, data): the data (12 bytes on the guest): listNode,
// helper.
int32_t entitySceneControlPinataHelpersIndividualData_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersIndividualData_s* data) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHelpersIndividualData_s));
  serialise::RWStructure(stream, &data->listNode, "listNode", 1003, 1, ds::dsLinkedListNode_Serialise);
  serialise::RWPointer(stream, &data->helper, "helper");
  return 1;
}
DETIP_NATIVE(sub_823DA3D8, entitySceneControlPinataHelpersIndividualData_Serialise);

// entitySceneControlPinataHelpersWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// helpersControllerInst.
int32_t entitySceneControlPinataHelpersWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHelpersWorkspace_s));
  serialise::RWPointer(stream, &workspace->helpersControllerInst, "helpersControllerInst");
  return 1;
}
DETIP_NATIVE(sub_823DAF60, entitySceneControlPinataHelpersWorkspace_Serialise);

namespace {

// entitySceneControlPinataHelpers_meContractTimerTick(inst): the contract timer counts down with the scene's clock;
// when it runs out every object of the scene gets message 335 and the timer starts again.
void meContractTimerTick(entitySceneControlPinataHelpersInst_s* inst) {
  constexpr uint32_t kMsgContractCheck = 335;
  app::appScene_s* const scene = inst->base.scene;
  if (scene::sceneTimerCountDown(app::appSceneGetTime(scene), &inst->blowContractTimer) == 0) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgContractCheck);
  scene::sceneObjMsgSendToAllInScene(inst->base.scene, &msg);
  const uint32_t seed = NextRandomSeed();
  inst->blowContractTimer = NextContractTimer(seed);
}
DETIP_NATIVE(sub_823D96E8, meContractTimerTick);

// entitySceneControlPinataHelpers_meGetIndexFromContractTag(lists, contract): the index of the helper type of a
// contract's helper, -1 when it is no hired help or has no type.
int32_t meGetIndexFromContractTag(HelperList* lists, int32_t contract) {
  const int32_t helper = support::supportPinataContractGetHelperForContract(contract);
  if (support::supportPinataTagIsHiredHelp(helper) == 0) {
    return -1;
  }
  const int32_t count = lists->numberOfTypes;
  const HelperType* type = lists->type;
  for (int32_t i = 0; i < count; ++i, ++type) {
    if (type->tag == helper) {
      return i;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_823D9E08, meGetIndexFromContractTag);

}  // namespace

// entitySceneControlPinataHelpers_meGetIndexFromHelperTag(lists, tag): the index of a hired help tag's helper type,
// -1 for none.
int32_t meGetIndexFromHelperTag(HelperList* lists, int32_t tag) {
  if (support::supportPinataTagIsHiredHelp(tag) == 0) {
    return -1;
  }
  const int32_t count = lists->numberOfTypes;
  const HelperType* type = lists->type;
  for (int32_t i = 0; i < count; ++i, ++type) {
    if (type->tag == tag) {
      return i;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_823D9EA0, meGetIndexFromHelperTag);

namespace {

// entitySceneControlPinataHelpers_meHandleInterrupts(type): the interrupt mask handled by the strategy of every helper
// of a type, in the village or sent home early.
void meHandleInterrupts(HelperType* type) {
  for (ds::dsLinkedListNode_s* link = type->helpersInVillage_sentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    avatar::avatarInst_s* const avatar = NodeOf<HelperNode>(link)->helper;
    if (avatar != nullptr) {
      entity::entityStrategyPinataAnimalInterruptHandleMask(StrategyOf(avatar), &kInterruptMask);
    }
  }
  for (ds::dsLinkedListNode_s* link = type->helpersSentHomeEarly_sentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    avatar::avatarInst_s* const avatar = NodeOf<HelperNode>(link)->helper;
    if (avatar != nullptr) {
      entity::entityStrategyPinataAnimalInterruptHandleMask(StrategyOf(avatar), &kInterruptMask);
    }
  }
}
DETIP_NATIVE(sub_823DA150, meHandleInterrupts);

// entitySceneControlPinataHelpers_meWakeUpHelper(inst, tag, avatar, pos): the first helper in the village of a tag's
// type comes out: put in *avatar, warped to the position, its approach mode set to 3, its controller cleared and its
// selector asked for strategy 1120; one more of the type is in the garden hired, and its node is freed.
void meWakeUpHelper(entitySceneControlPinataHelpersInst_s* inst, int32_t tag, avatar::avatarInst_s** avatarOut, const ml::mlVec* pos) {
  HelperList* const lists = inst->helperTypeList;
  const int32_t index = meGetIndexFromHelperTag(lists, tag);
  if (index < 0) {
    return;
  }
  HelperType* const type = TypeAt(lists, index);
  ds::dsLinkedListNode_s* const link = type->helpersInVillage_sentinel.nextPtr;
  if (link == nullptr) {
    return;
  }
  HelperNode* const node = NodeOf<HelperNode>(link);
  avatar::avatarInst_s* const avatar = node->helper;
  *avatarOut = avatar;
  support::supportPinataActorPosWarp(avatar, pos);
  StrategyOf(*avatarOut)->_approachGarden.approachMode = kApproachModeOut;
  entity::entityStrategyPinataAnimalControllerSet(StrategyOf(node->helper), nullptr);
  entityStrategyPinataAnimalInst_s* const strategy = StrategyOf(node->helper);
  entity::entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(kStrategyWalkOut), &strategy->_selector);
  ++type->numberInGardenHired;
  FreeHelperNode(node);
}
DETIP_NATIVE(sub_823DA070, meWakeUpHelper);

}  // namespace

// entitySceneControlPinataHelpers_meCheckTotals(lists): every helper type's counts kept in range: none below 0, and
// the hired and the contracts not above the most allowed.
void meCheckTotals(HelperList* lists) {
  const int32_t count = lists->numberOfTypes;
  for (int32_t i = 0; i < count; ++i) {
    HelperType* const type = TypeAt(lists, i);
    const auto least = [](int32_t& field) {
      field = std::max(field, 0);
    };
    const auto most = [type](int32_t& field) {
      field = std::min(field, type->maxAllowed);
    };
    least(type->numberHired);
    most(type->numberHired);
    least(type->numberInGardenForHire);
    least(type->numberInGardenHired);
    least(type->numberOfContracts);
    most(type->numberOfContracts);
  }
}
DETIP_NATIVE(sub_823DA1E0, meCheckTotals);

// entitySceneControlPinataHelperArrivedAtVillage(inst, type, avatar): a helper back in the village: one fewer of its
// type in the garden hired, a node for it in the village list, or in the sent home early list when its body says it
// was (that flag then cleared with the one beside it, one more sent home early). Its controller becomes the helpers
// controller and its strategy 1141 (set as the initial one when its actor has no scene), and the totals are checked.
void entitySceneControlPinataHelperArrivedAtVillage(entitySceneControlPinataHelpersInst_s* inst, entitySceneControlPinataHelpersHelperTypeData_s* type, avatar::avatarInst_s* avatar) {
  --type->numberInGardenHired;
  auto* const node = static_cast<HelperNode*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(HelperNode))));
  node->helper = avatar;
  pinataactor::pinataactorBodyInst_s* const body = BodyOf(avatar);
  if (body->flags[kFlagSentHomeEarly] == 0) {
    scene::AppendForward(&type->helpersInVillage_sentinel, &node->listNode);
  } else {
    scene::AppendForward(&type->helpersSentHomeEarly_sentinel, &node->listNode);
    BodyOf(avatar)->flags[kFlagSentHomeEarly] = 0;
    BodyOf(avatar)->flags[kFlagSentHomeEarly2] = 0;
    ++type->numberSentHomeEarly;
  }
  entity::entityStrategyPinataAnimalControllerSet(StrategyOf(node->helper), AsController(inst));
  actor::actorStrategyInst_s* const strategy = actor::ActorOf(node->helper)->strategy;
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyInVillage);
  } else {
    strategy->initialStrategyId = kStrategyInVillage;
  }
  meCheckTotals(inst->helperTypeList);
}
DETIP_NATIVE(sub_823D9F30, entitySceneControlPinataHelperArrivedAtVillage);

namespace {

// entitySceneControlPinataHelpers_meDeleteHelpersLists(inst): every helper node freed, then the types, the time
// controls (each one's time line asset closed) and the lists themselves.
void meDeleteHelpersLists(entitySceneControlPinataHelpersInst_s* inst) {
  HelperList* const lists = inst->helperTypeList;
  if (lists == nullptr) {
    return;
  }
  if (lists->type != nullptr) {
    for (int32_t i = 0; i < lists->numberOfTypes; ++i) {
      for (ds::dsLinkedListNode_s* link = TypeAt(lists, i)->helpersInVillage_sentinel.nextPtr; link != nullptr;) {
        HelperNode* const helper = NodeOf<HelperNode>(link);
        link = link->nextPtr;
        FreeHelperNode(helper);
      }
      for (ds::dsLinkedListNode_s* link = TypeAt(lists, i)->helpersSentHomeEarly_sentinel.nextPtr; link != nullptr;) {
        HelperNode* const helper = NodeOf<HelperNode>(link);
        link = link->nextPtr;
        FreeHelperNode(helper);
      }
    }
    gl::glMemFree(lists->type);
    lists->type = nullptr;
  }
  if (lists->timeCtrl != nullptr) {
    for (int32_t i = 0; i < lists->numberOfTypes; ++i) {
      support::supportPinataTimeCtrl_s* const ctrl = lists->timeCtrl.get()[i];
      if (ctrl == nullptr) {
        continue;
      }
      const void* const data = ctrl->events.get();
      if (data != nullptr) {
        asset::assetManCloseData(data);
      }
      gl::glMemFree(ctrl);
    }
    gl::glMemFree(lists->timeCtrl);
  }
  gl::glMemFree(lists);
}
DETIP_NATIVE(sub_823D9C60, meDeleteHelpersLists);

// meInstDestruct(inst): the helpers' lists deleted and the pets' insert listener (0x83DBDC08) forgotten.
void meInstDestruct(entitySceneControlPinataHelpersInst_s* inst) {
  meDeleteHelpersLists(inst);
  support::supportPinataSetInsertListener(support::kInsertListenerSetPet, nullptr);
}
DETIP_NATIVE(sub_823D8F20, meInstDestruct);

// entitySceneControlPinataHelpers_meSetupHelpersLists(inst, params, isSerialising): a helper type for every usable
// hired help tag (382 to 428): its most from the params (one line a type), its counts cleared, its retry count 47,
// empty lists, and its time control (unless serialising, its time line asset opened from the tag's stats and the
// control allocated at 0; a read fills it later). 0 when there is no such tag, else 1.
int32_t meSetupHelpersLists(entitySceneControlPinataHelpersInst_s* inst, const entitySceneControlPinataHelpersParams_s* params, int32_t isSerialising) {
  constexpr const char* kTimelineAid = "aid_animevents_pinata_actor_helper_%s_timeline";  // 0x821310C4
  const auto isHelper = [](int32_t tag) { return support::supportPinataTagIsUsable(tag) != 0 && support::supportPinataTagIsHiredHelp(tag) != 0; };
  int32_t count = 0;
  for (int32_t tag = kFirstHelperTag; tag < kFirstHelperTag + kHelperTagCount; ++tag) {
    if (isHelper(tag)) {
      ++count;
    }
  }
  if (count == 0) {
    return 0;
  }
  auto* const lists = static_cast<HelperList*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(HelperList))));
  inst->helperTypeList = lists;
  lists->numberOfTypes = count;
  inst->helperTypeList->type = static_cast<HelperType*>(gl::glMemAlloc(static_cast<uint32_t>(inst->helperTypeList->numberOfTypes) * static_cast<uint32_t>(sizeof(HelperType))));
  inst->helperTypeList->timeCtrl = static_cast<Ptr<support::supportPinataTimeCtrl_s>*>(gl::glMemAlloc(static_cast<uint32_t>(inst->helperTypeList->numberOfTypes) * static_cast<uint32_t>(sizeof(Ptr<support::supportPinataTimeCtrl_s>))));
  // Retail quirk: the params' lines are read one per helper type found, past the six that fit if there are more.
  const entitySceneControlPinataHelpersParamsType_s* most = params->types;
  int32_t index = 0;
  for (int32_t tag = kFirstHelperTag; tag < kFirstHelperTag + kHelperTagCount; ++tag) {
    if (!isHelper(tag)) {
      continue;
    }
    stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
    const stats::statsCommon_s* const data = unit != nullptr ? unit->common.get() : nullptr;
    // Retail quirk: without a stats unit the use count is lowered through address 0; natively nothing happens.
    if (unit != nullptr) {
      --unit->refCount;
    }
    HelperType* const type = TypeAt(inst->helperTypeList, index);
    type->tag = tag;
    type->maxAllowed = most->maxAllowed;
    type->numberInGardenHired = 0;
    type->numberInGardenForHire = 0;
    type->numberHired = 0;
    type->numberOfContracts = 0;
    type->numberSentHomeEarly = 0;
    type->retryCount = kTypeRetryTicks;
    type->helpersInVillage_sentinel.prevPtr = nullptr;
    type->helpersInVillage_sentinel.nextPtr = nullptr;
    type->helpersSentHomeEarly_sentinel.prevPtr = nullptr;
    type->helpersSentHomeEarly_sentinel.nextPtr = nullptr;
    char aid[128];
    stats::statsCommonGetAid(data, aid, kTimelineAid);
    auto* const ctrl = static_cast<support::supportPinataTimeCtrl_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(support::supportPinataTimeCtrl_s))));
    if (isSerialising == 0) {
      gl::glMemClear1(ctrl, 0, static_cast<uint32_t>(sizeof(support::supportPinataTimeCtrl_s)));
      ctrl->events = static_cast<const anim::animEvent_Common_Structure_s*>(asset::assetManOpen(aid));
      ctrl->offset = 0.0f;
      ctrl->owner = nullptr;
      ctrl->lastCycle = 0.0f;
      support::supportPinataTimeCtrlAlloc(ctrl, 0.0f);
    }
    inst->helperTypeList->timeCtrl.get()[index] = ctrl;
    ++most;
    ++index;
  }
  return 1;
}
DETIP_NATIVE(sub_823D99D8, meSetupHelpersLists);

// meInstConstruct(inst, params, isSerialising): the helpers lists set up (0 when that fails), the most allowed taken
// from the params, the retry count at 60, the controller made the pets' insert listener and the contract timer
// started. 1 on success.
int32_t meInstConstruct(entitySceneControlPinataHelpersInst_s* inst, const entitySceneControlPinataHelpersParams_s* params, int32_t isSerialising) {
  if (meSetupHelpersLists(inst, params, isSerialising) == 0) {
    return 0;
  }
  inst->retryCount = kRetryTicks;
  inst->maxAllowed = params->maxAllowed;
  const uint32_t seed = NextRandomSeed();
  support::supportPinataSetInsertListener(support::kInsertListenerSetPet, &inst->base);
  inst->blowContractTimer = NextContractTimer(seed);
  return 1;
}
DETIP_NATIVE(sub_823D8E58, meInstConstruct);

// entitySceneControlPinataHelpers_meCreateHelper(inst, type, create, avatar): a helper of a type comes out at an
// unused spawn point among the hubs its tag's entry point allows: made there under a budget exception (its journal
// entry unlocked, its body and strategy set to walk out) when asked to create it, else the first one in the village
// comes out there. The spawn point's hub is then in use. 1 when *avatar has the helper.
int32_t meCreateHelper(entitySceneControlPinataHelpersInst_s* inst, HelperType* type, int32_t create, avatar::avatarInst_s** avatarOut) {
  *avatarOut = nullptr;
  app::appScene_s* const scene = inst->base.scene;
  const int32_t tag = type->tag;
  garden::gardenMain_s* const gardenData = SceneGarden(scene);
  uint8_t aid[obj::kAidSize];
  uint8_t usable[256];
  ml::mlVec pos;
  int32_t spawnPoint = 0;
  garden::meFindEntryPointAsset(aid, tag);
  if (!AllowedSpawnHubs(aid, usable)) {
    return *avatarOut != nullptr ? 1 : 0;
  }
  if (garden::gardenWayPointsGetUnusedSpawnPoint(gardenData, usable, &pos, &spawnPoint, 1, tag, 0) == 0) {
    return *avatarOut != nullptr ? 1 : 0;
  }
  if (create != 0) {
    garden::gardenBudgetSetException(type->tag, 2);
    *avatarOut = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &kZeroRot, type->tag, 0u, 0, 1.0f, 1.0f);
    support::supportPinataMsg_Send_JournalEntryUnlock(type->tag);
    garden::gardenBudgetSetException(1, 46);
    avatar::avatarInst_s* const avatar = *avatarOut;
    BodyOf(avatar)->actorBody._state.initialStateId = kBodyStateWalkOut;
    StrategyOf(avatar)->_approachGarden.approachMode = kApproachModeOut;
    BodyOf(avatar)->flags[kFlagForHire] = 1;
    BodyOf(avatar)->flags[kFlagHelperOut] = 1;
    actor::ActorOf(avatar)->strategy->initialStrategyId = kStrategyWalkOut;
  } else {
    meWakeUpHelper(inst, type->tag, avatarOut, &pos);
  }
  avatar::avatarInst_s* const avatar = *avatarOut;
  if (avatar != nullptr) {
    garden::gardenWayPointsSetHubInUse(gardenData, spawnPoint, avatar->objectInstance._id.complete.id, 1);
  }
  return *avatarOut != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_823D97B8, meCreateHelper);

// meInstTick(inst): every helper type's time control ticks by the garden clock's seconds of the day in days and its
// helpers handle their interrupts. While the controller's retry count runs it counts down; else each type whose
// control is not stopped (its first flag) waits out its own retry count, then, when its contracts and hired allow more
// than are out, a helper comes: a new one while it has more contracts than helpers for hire, else one from the village
// when more are hired than are sent home early and out; both retry counts start again (60, 47). A stopped control
// moves every helper sent home early back to the village list. The contract timer ticks either way.
void meInstTick(entitySceneControlPinataHelpersInst_s* inst) {
  const float kSecondsToDays = std::bit_cast<float>(0x37422E45u);  // 0x82161198: 1 / 86400
  HelperList* const lists = inst->helperTypeList;
  garden::gardenMain_s* const gardenData = ControllerGarden(&inst->base);
  const int32_t count = lists->numberOfTypes;
  const float step = pinata::pinataClockStateGetSecondsOfDay(garden::gardenMainGetClockState(gardenData)) * kSecondsToDays;
  for (int32_t i = 0; i < count; ++i) {
    support::supportPinataTimeCtrlTick(inst->helperTypeList->timeCtrl.get()[i], step);
    meHandleInterrupts(TypeAt(inst->helperTypeList, i));
  }
  // Frame rate fix: the original counts both waits down every tick, so above 30 fps the helpers came sooner. Counted per
  // console frame instead.
  const int32_t counted = frame_rate::ConsoleFrameDue() ? 1 : 0;
  const int32_t retry = inst->retryCount;
  if (retry > 0) {
    inst->retryCount = retry - counted;
    meContractTimerTick(inst);
    return;
  }
  for (int32_t i = 0; i < count; ++i) {
    HelperList* const helpers = inst->helperTypeList;
    support::supportPinataTimeCtrl_s* const ctrl = helpers->timeCtrl.get()[i];
    HelperType* const type = TypeAt(helpers, i);
    if (ctrl->flags[0] != 0) {
      for (ds::dsLinkedListNode_s* link = type->helpersSentHomeEarly_sentinel.nextPtr; link != nullptr;) {
        ds::dsLinkedListNode_s* const helper = link;
        link = link->nextPtr;
        UnlinkNode(helper);
        scene::AppendForward(&type->helpersInVillage_sentinel, helper);
        --type->numberSentHomeEarly;
      }
      continue;
    }
    const int32_t countdown = type->retryCount;
    if (countdown > 0) {
      type->retryCount = countdown - counted;
      continue;
    }
    const uint32_t contracts = static_cast<uint32_t>(type->numberOfContracts);
    const uint32_t sentHome = static_cast<uint32_t>(type->numberSentHomeEarly);
    const int32_t forHire = type->numberInGardenForHire;
    const uint32_t out = static_cast<uint32_t>(type->numberInGardenHired);
    const uint32_t hired = static_cast<uint32_t>(type->numberHired);
    if (static_cast<int32_t>(contracts - sentHome - static_cast<uint32_t>(forHire) - out + hired) <= 0) {
      continue;
    }
    avatar::avatarInst_s* avatar = nullptr;
    if (type->numberOfContracts > forHire) {
      meCreateHelper(inst, type, 1, &avatar);
    } else if (type->numberHired > static_cast<int32_t>(static_cast<uint32_t>(type->numberSentHomeEarly) + static_cast<uint32_t>(type->numberInGardenHired))) {
      meCreateHelper(inst, type, 0, &avatar);
    }
    inst->retryCount = kRetryTicks;
    type->retryCount = kTypeRetryTicks;
  }
  meContractTimerTick(inst);
}
DETIP_NATIVE(sub_823D94A8, meInstTick);

}  // namespace

// entitySceneControlPinataHelpersHelperTypeList_Serialise(stream, lists): the lists (12 bytes on the guest):
// numberOfTypes, then in a loop of the stream each type's timeCtrl and type.
int32_t entitySceneControlPinataHelpersHelperTypeList_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersHelperTypeList_s* lists) {
  constexpr uint32_t kNodeTimeCtrl = 4294947852u;  // supportPinataTimeCtrl_s
  constexpr uint32_t kNodeTypeData = 4294941779u;  // entitySceneControlPinataHelpersHelperTypeData_s
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHelpersHelperTypeList_s));
  serialise::RWInt(stream, &lists->numberOfTypes, "numberOfTypes");
  stream->isSerialisingLoop = 1;
  for (int32_t i = 0; i < lists->numberOfTypes; ++i) {
    serialise::RWStructure(stream, lists->timeCtrl.get()[i].get(), "timeCtrl", kNodeTimeCtrl, 1, support::supportPinataTimeCtrl_Serialise);
    serialise::RWStructure(stream, TypeAt(lists, i), "type", kNodeTypeData, 1, entitySceneControlPinataHelpersHelperTypeData_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_823DAC00, entitySceneControlPinataHelpersHelperTypeList_Serialise);

// entitySceneControlPinataHelpersInst_Serialise(stream, inst): the inst (176 bytes on the guest): maxAllowed, the
// HelperTypeList the instance points at (a read stream that cannot begin it loses it), retryCount, blowContractTimer.
int32_t entitySceneControlPinataHelpersInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersInst_s* inst) {
  constexpr uint32_t kNodeTypeList = 4294941780u;  // entitySceneControlPinataHelpersHelperTypeList_s
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHelpersInst_s));
  serialise::RWInt(stream, &inst->maxAllowed, "maxAllowed");
  if (serialise::serialiseStreamRW_BeginStructureX(stream, inst->helperTypeList, "HelperTypeList", kNodeTypeList, 1) != 0) {
    entitySceneControlPinataHelpersHelperTypeList_Serialise(stream, inst->helperTypeList);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    inst->helperTypeList = nullptr;
  }
  serialise::RWInt(stream, &inst->retryCount, "retryCount");
  serialise::RWFloat(stream, &inst->blowContractTimer, "blowContractTimer");
  return 1;
}
DETIP_NATIVE(sub_823DADD0, entitySceneControlPinataHelpersInst_Serialise);

// entitySceneControlPinataHelpersHelperTypeData_Serialise(stream, data): a helper type (48 bytes on the guest): tag
// (its result dropped), maxAllowed, numberInGardenHired, numberInGardenForHire, numberHired, numberOfContracts,
// numberSentHomeEarly, retryCount, then its two lists of helpers: helpersInVillage and helpersSentHomeEarly.
int32_t entitySceneControlPinataHelpersHelperTypeData_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHelpersHelperTypeData_s* data) {
  constexpr uint32_t kNodeIndividualData = 40021;  // entitySceneControlPinataHelpersIndividualData_s
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHelpersHelperTypeData_s));
  serialise::RWTagLeaveSuccess(stream, &data->tag, "tag");
  serialise::RWInt(stream, &data->maxAllowed, "maxAllowed");
  serialise::RWInt(stream, &data->numberInGardenHired, "numberInGardenHired");
  serialise::RWInt(stream, &data->numberInGardenForHire, "numberInGardenForHire");
  serialise::RWInt(stream, &data->numberHired, "numberHired");
  serialise::RWInt(stream, &data->numberOfContracts, "numberOfContracts");
  serialise::RWInt(stream, &data->numberSentHomeEarly, "numberSentHomeEarly");
  serialise::RWInt(stream, &data->retryCount, "retryCount");
  SerialiseNodeList(stream, &data->helpersInVillage_sentinel, "helpersInVillage_sentinel", "helpersInVillage", kNodeIndividualData, entitySceneControlPinataHelpersIndividualData_Serialise);
  SerialiseNodeList(stream, &data->helpersSentHomeEarly_sentinel, "helpersSentHomeEarly_sentinel", "helpersSentHomeEarly", kNodeIndividualData, entitySceneControlPinataHelpersIndividualData_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823DA4C0, entitySceneControlPinataHelpersHelperTypeData_Serialise);

namespace {

// Message 160, a helper avatar leaving: its nodes freed from both of its type's lists (or, when it had none, one fewer
// in the garden for hire or hired, by its body's for hire flag); then one fewer hired, or for a helper for hire whose
// contract ran one fewer contract. A helper whose juice is in state 9 and whose lifetime has no ticks yet changes
// nothing. Whether the totals are checked after.
bool HelperRemoved(entitySceneControlPinataHelpersInst_s* inst, avatar::avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) != 2) {
    return true;
  }
  pinataactor::pinataactorBodyInst_s* const body = BodyOf(avatar);
  int32_t state = 0;
  if (!IsCountedHelper(avatar, state)) {
    return true;
  }
  HelperList* const lists = inst->helperTypeList;
  const int32_t index = meGetIndexFromHelperTag(lists, avatar->_pinata.tag);
  if (state == 9 && avatar->_lifetime.ticks == 0) {
    return false;
  }
  if (index < 0) {
    return true;
  }
  bool found = FreeHelperNodesOf(TypeAt(lists, index)->helpersInVillage_sentinel.nextPtr, avatar);
  found = FreeHelperNodesOf(TypeAt(inst->helperTypeList, index)->helpersSentHomeEarly_sentinel.nextPtr, avatar) || found;
  if (!found) {
    HelperType* const type = TypeAt(inst->helperTypeList, index);
    int32_t& field = body->flags[kFlagForHire] != 0 ? type->numberInGardenForHire : type->numberInGardenHired;
    --field;
  }
  if (body->flags[kFlagForHire] == 0) {
    TypeAt(inst->helperTypeList, index)->numberHired -= 1;
    return true;
  }
  if (body->flags[kFlagContractRan] != 0) {
    TypeAt(inst->helperTypeList, index)->numberOfContracts -= 1;
  }
  return true;
}

// Message 253, a helper avatar arriving: one more in the garden hired and hired, or one more for hire (its body's for
// hire flag). Whether the totals are checked after.
bool HelperAdded(entitySceneControlPinataHelpersInst_s* inst, avatar::avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) != 2) {
    return false;
  }
  int32_t state = 0;
  if (!IsCountedHelper(avatar, state)) {
    return true;
  }
  const int32_t tag = avatar->_pinata.tag;
  const int32_t index = meGetIndexFromHelperTag(inst->helperTypeList, tag);
  if (index < 0) {
    return true;
  }
  const bool forHire = BodyOf(avatar)->flags[kFlagForHire] != 0;
  HelperType* const type = TypeAt(inst->helperTypeList, index);
  if (forHire) {
    type->numberInGardenForHire += 1;
    return true;
  }
  type->numberInGardenHired += 1;
  TypeAt(inst->helperTypeList, index)->numberHired += 1;
  return true;
}

// Message 675, a helper hired by contract: the hiring stat of the contract set (9085 to 9089) and one more contract
// for its type.
void HelperHired(entitySceneControlPinataHelpersInst_s* inst, const entityScenePinataMsgAvatar_s* msg) {
  const int32_t contract = msg->avatar->_pinata.tag;
  const int32_t index = meGetIndexFromContractTag(inst->helperTypeList, contract);
  static constexpr uint32_t kHireStats[] = {9087, 9088, 9086, 9089, 9085, 9086};  // contracts 1867 to 1872
  const uint32_t kind = static_cast<uint32_t>(contract - 1867);
  if (kind <= 5) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kHireStats[kind], 1);
  }
  if (index >= 0) {
    TypeAt(inst->helperTypeList, index)->numberOfContracts += 1;
  }
}

// Message 676, a contract taken back: a type with a helper for hire has one fewer contract and for hire, and one more
// in the garden hired and hired.
void HelperContractEnded(entitySceneControlPinataHelpersInst_s* inst, const entityScenePinataMsgAvatar_s* msg) {
  HelperList* const lists = inst->helperTypeList;
  const int32_t index = meGetIndexFromContractTag(lists, msg->avatar->_pinata.tag);
  if (index < 0 || !(TypeAt(lists, index)->numberInGardenForHire > 0)) {
    return;
  }
  TypeAt(lists, index)->numberOfContracts -= 1;
  TypeAt(inst->helperTypeList, index)->numberInGardenForHire -= 1;
  TypeAt(inst->helperTypeList, index)->numberInGardenHired += 1;
  TypeAt(inst->helperTypeList, index)->numberHired += 1;
}

// entitySceneControlPinataHelpers_meInstMessage(inst, msg): the helpers' messages: 163 (the scene begins) makes this
// the garden's helpers controller and handles each type's interrupts, 167 forgets it; 160 and 253 count a helper
// avatar leaving or arriving, 675 and 676 a contract made or taken back; the counts are checked after (except for 675
// and the cases noted). Then the scene controller's handling.
void meInstMessage(entitySceneControlPinataHelpersInst_s* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgAvatarRemoved = 160;
  constexpr uint32_t kMsgSceneBegin = 163;
  constexpr uint32_t kMsgSceneEnd = 167;
  constexpr uint32_t kMsgAvatarAdded = 253;
  constexpr uint32_t kMsgContractMade = 675;
  constexpr uint32_t kMsgContractEnded = 676;
  const auto* const payload = AsMsg<entityScenePinataMsgAvatar_s>(msg);
  bool checkTotals = false;
  switch (msg->id) {
    case kMsgSceneEnd:
      garden::gardenMainSetHelpersController(ControllerGarden(&inst->base), nullptr);
      break;
    case kMsgSceneBegin:
      garden::gardenMainSetHelpersController(ControllerGarden(&inst->base), &inst->base);
      for (int32_t i = 0; i < inst->helperTypeList->numberOfTypes; ++i) {
        meHandleInterrupts(TypeAt(inst->helperTypeList, i));
      }
      break;
    case kMsgAvatarRemoved:
      checkTotals = HelperRemoved(inst, payload->avatar);
      break;
    case kMsgAvatarAdded:
      checkTotals = HelperAdded(inst, payload->avatar);
      break;
    case kMsgContractMade:
      HelperHired(inst, payload);
      break;
    case kMsgContractEnded:
      HelperContractEnded(inst, payload);
      checkTotals = true;
      break;
    default:
      break;
  }
  if (checkTotals) {
    meCheckTotals(inst->helperTypeList);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823D8F50, meInstMessage);

}  // namespace

// entitySceneControlPinataHelpersClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataHelpersClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823D8DD0, entitySceneControlPinataHelpersClassFuncGet);

// The helpers' getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataHelpersInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHelpers, entitySceneControlPinataHelpersClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHelpers), serialise::SerialiseFuncOf<entitySceneControlPinataHelpersInst_s, entitySceneControlPinataHelpersInst_Serialise>);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(actor::actorBodyInst_s, _state) + offsetof(actor::actorBodyState_s, initialStateId) == 964);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _approachGarden) == 3800 && offsetof(entityStrategyPinataAnimalInst_s, _selector) == 128);
#endif

}  // namespace detip::native::entity::scenecontrol
