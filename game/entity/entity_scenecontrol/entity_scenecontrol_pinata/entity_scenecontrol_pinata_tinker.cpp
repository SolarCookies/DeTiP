// entity_scenecontrol_pinata_tinker, native: the pinata tinker scene controller. Fixit Tinker is called from the shop
// when an avatar needs fixing, jumps out of his hat by a spawn hub, works through his job list and jumps back in when
// it is done. The two sub garden leave functions the source map puts in this file are here too.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/game_live/game_live_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/tags/tags_save.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

constexpr int32_t kTagTinker = 388;  // Fixit Tinker: his tag, character and journal entry
constexpr uint32_t kServiceTinker = 6;

// The strategy states and selector entries.
constexpr int32_t kStateGoHome = 1096;
constexpr int32_t kStateWork = 1220;
constexpr int32_t kStrategyShow = 1120;
constexpr uint32_t kStrategyGoHome = 1141;
constexpr int32_t kSelectorTrapped = 1223;

constexpr uint32_t kStatTinkerMet = 4638;  // the player stat of having met him
constexpr uint32_t kCalloutTinker = 224;   // the callout kinds of his jobs (32, 64 and 128)
constexpr uint32_t kLineBusy = 180;
constexpr uint32_t kMsgNewJob = 605;
constexpr uint32_t kMsgJobFirst = 677;
constexpr uint32_t kBodyStateInHat = 91;  // the body's initial state when he is made

constexpr InterruptMask kInterruptsOwn = {0x1FFFFFFFu, 0x200007FFu};       // 0x820E7048: the interrupts he takes while he is the controller's
constexpr InterruptMask kInterruptsDirected = {0x10000040u, 0x20000000u};  // 0x820E7038: the interrupts that hand him a job
constexpr InterruptMask kInterruptsLeave = {0x10000408u, 0x20000000u};     // 0x820E7040: an interrupt of these makes him leave
constexpr float kReturnSeconds = 2.0f;   // 0x820E6F80
constexpr float kFaceYaw = std::bit_cast<float>(0xBFC90FDBu);  // 0x82161230: -pi/2

// The garden's tinker controller.
entitySceneControlPinataTinkerInst_s* GardenTinker(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetTinkerController(garden);
}

// A block of the job list as the job it is.
entitySceneControlPinataTinkerJob_s* JobBlock(void* block) {
  return static_cast<entitySceneControlPinataTinkerJob_s*>(block);
}

// meGetSize(sizeInfo): an instance is 1472 bytes on the guest, its parameters 984.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataTinkerInst_s, entitySceneControlPinataTinkerParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8240E8C0, meGetSize);

// meInstConstruct(inst, params, isSerialising): the bundles' unit set up. A new instance has no avatar, an empty job
// list, the give up time copied, the local user's session key and the six names of his lines; every instance has its
// return timer reset and starts in sub state 2. Always 1.
int32_t meInstConstruct(entitySceneControlPinataTinkerInst_s* inst, const entitySceneControlPinataTinkerParams_s* params, int32_t isSerialising) {
  asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
  if (isSerialising == 0) {
    inst->tinkerActor = nullptr;
    ds::dsList2ConstructX(&inst->tinkerList, static_cast<int32_t>(sizeof(entitySceneControlPinataTinkerJob_s)), 10, 0);
    inst->hasToldPlayerHowToDirectToTinker = 0;
    inst->tinkerGoingToFirstTinker = 0;
    inst->emergencyTinker = nullptr;
    inst->giveUpOnTinkerTime = params->giveUpOnTinkerTime;
    inst->user = static_cast<uint8_t>(LocalSessionKey());
    inst->controllerJob = 0;
    for (uint32_t i = 0; i < 3; ++i) {
      CopyName(inst->hitPhrases[i].text, params->hitPhrases[i].text);
    }
    for (uint32_t i = 0; i < 3; ++i) {
      CopyName(inst->waterPhrases[i].text, params->waterPhrases[i].text);
    }
  }
  inst->returned = 0;
  inst->returnTimer = kReturnSeconds;
  entitySceneControlPinataTinker_meSetSubState(inst, kTinkerLeave);
  return 1;
}
DETIP_NATIVE(sub_8240EAD0, meInstConstruct);

// meInstDestruct(inst): the tinker's list destructed and his bundles freed.
void meInstDestruct(entitySceneControlPinataTinkerInst_s* inst) {
  ds::dsList2Destruct(&inst->tinkerList);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
}
DETIP_NATIVE(sub_8240EBF8, meInstDestruct);

// Whether the tinker has a job: one he is on, or one in his list.
bool HasJob(const entitySceneControlPinataTinkerInst_s* inst) {
  return inst->emergencyTinker.get() != nullptr || inst->tinkerList.listSize != 0;
}

// meInstMessage(inst, msg): 163 makes this the garden's tinker and lets him go; 160 takes a removed avatar off his
// jobs, or for his own avatar sends him away (home when he was going there); 173 has the service in use or not; 128
// forgets the user who called him once that user leaves; 253 sets his speech bank up and brings him in once spawned;
// 316 takes an avatar off his jobs; 677 puts a job first in his list; 681 (service 6 called while he is gone) unlocks
// his journal entry and, with a job waiting, loads him for the calling user. Then the scene controller's handling.
void meInstMessage(entitySceneControlPinataTinkerInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgSceneBegin:
      *garden::gardenMainGetTinkerController(ControllerGarden(&inst->base)) = inst;
      entitySceneControlPinataTinker_meSetSubState(inst, kTinkerLeave);
      break;
    case kHelperMsgAvatarRemoved: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->tinkerActor.get() != avatar) {
        entitySceneControlPinataTinker_meRemoveFromTinkerList(inst, avatar);
        break;
      }
      const int32_t subState = inst->state;
      if (subState != kTinkerLeave) {
        entitySceneControlPinataTinker_meSetSubState(inst, subState == kTinkerGoHome ? kTinkerLeave : kTinkerAway);
      }
      break;
    }
    case kHelperMsgServiceToggle:
      if (inst->state == kTinkerLeave) {
        support::supportPinataServiceSetServiceInUse(0, kServiceTinker, 0xFFFFFFFEu);
      } else {
        support::supportPinataServiceSetServiceInUse(1, kServiceTinker, 4);
      }
      break;
    case kHelperMsgCallCancelled: {
      const auto* cancelled = AsMsg<entityScenePinataHelperMsgCallCancelled_s>(msg);
      if (cancelled->key == inst->user && cancelled->stays == 0) {
        inst->user = 0xFE;
      }
      break;
    }
    case kHelperMsgArrived:
      if (inst->state == kTinkerSpawned) {
        entitySceneControlPinataTinker_meInitTinkerSpeechbank(inst->tinkerActor);
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerArrive);
      }
      break;
    case kHelperMsgAvatarGone:
      entitySceneControlPinataTinker_meRemoveFromTinkerList(inst, AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgJobFirst: {
      const auto* job = AsMsg<entitySceneControlPinataTinkerMsgJob_s>(msg);
      entitySceneControlPinataTinkerJob_s* const entry = JobBlock(ds::dsList2InsertAt(&inst->tinkerList, 0));
      entry->avatar = job->avatar;
      entry->serviceLevel = job->job;
      break;
    }
    case kHelperMsgShopCall: {
      auto* const call = AsMsg<entityScenePinataHelperMsgShopCall_s>(msg);
      if (call->service == static_cast<int32_t>(kServiceTinker) && inst->state == kTinkerLeave) {
        support::supportPinataMsg_Send_JournalEntryUnlock(kTagTinker);
        if (HasJob(inst)) {
          entitySceneControlPinataTinker_meSetSubState(inst, kTinkerLoading);
          const int32_t subState = inst->state;
          inst->user = call->key;
          if (subState == kTinkerLoading) {
            call->coming = 1;
          }
        }
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_8240EC30, meInstMessage);

// meInstTick(inst): an interrupt of the leave set interrupts the tinker, then his interrupts are handled. The sub
// state ticks: he loads and is created, arrives, jumps out and in of his hat, shows himself and works while he has
// jobs, then goes home; once away the return timer brings him back. Then the clock and the net sync.
void meInstTick(entitySceneControlPinataTinkerInst_s* inst) {
  avatar::avatarInst_s* const tinkerAvatar = GardenTinker(ControllerGarden(&inst->base))->tinkerActor;
  if (tinkerAvatar != nullptr) {
    if (HasInterruptOf(AnimalStrategy(tinkerAvatar), kInterruptsLeave)) {
      entitySceneControlPinataTinker_meSetSubState(inst, kTinkerInterrupted);
    }
    entitySceneControlPinataTinker_meHandleInterrupts(inst);
  }
  const auto workIfBusy = [inst] {
    if (BodyFlag(BodyOf(inst->tinkerActor), kBodyWorkingA) != 0) {
      entitySceneControlPinataTinker_meSetSubState(inst, kTinkerWork);
    }
  };
  const auto doneWithGoals = [inst] { return MindHasNoGoals(MindOf(inst->tinkerActor)); };
  switch (inst->state) {
    case kTinkerLoading:
      if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) != 0) {
        entitySceneControlPinataTinker_meCreateTinker(inst);
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerSpawned);
        asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
      }
      break;
    case kTinkerArrive:
      entitySceneControlPinataTinker_meSetSubState(inst, kTinkerJumpOut);
      break;
    case kTinkerJumpOut:
      if (doneWithGoals()) {
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerShow);
      }
      break;
    case kTinkerJumpIn:
      if (doneWithGoals()) {
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerFinished);
      }
      break;
    case kTinkerShow:
      if (HasJob(inst)) {
        workIfBusy();
      } else {
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerGoHome);
      }
      break;
    case kTinkerWork: {
      entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->tinkerActor);
      if (!HasJob(inst) && StrategyId(strategy) != kStateWork) {
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerGoHome);
      }
      break;
    }
    case kTinkerGoHome:
      if (HasJob(inst)) {
        workIfBusy();
      }
      break;
    case kTinkerAway:
      if (CountDown(&inst->base, &inst->returnTimer) != 0) {
        entitySceneControlPinataTinker_meSetSubState(inst, kTinkerLoading);
        inst->returned = 1;
      }
      break;
    default:
      break;
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_8240EEE0, meInstTick);

// The local player's sub garden service slot (10 or 11, matched as a byte) let go, the sub garden controller's cursors
// marked set up first so its tick no longer sets them up.
void ReleaseSubGardenSlot(scene::sceneControlObjInst_s* inst) {
  constexpr uint32_t kSubGardenSlots = 10;
  constexpr uint32_t kSubGardenSlotEnd = 12;
  const uint32_t key = LocalSessionKey();
  reinterpret_cast<entitySceneControlPinataSubGardenInst_s*>(inst)->cursorSetUp = 1;
  const uint8_t* const keys = garden::gardenMainGetPlayerKeys();
  for (uint32_t slot = kSubGardenSlots; slot < kSubGardenSlotEnd; ++slot) {
    if (static_cast<int8_t>(keys[slot]) == static_cast<int8_t>(key)) {
      support::supportPinataService_meLeaveService(slot, 0, key);
      return;
    }
  }
}

}  // namespace

// entitySceneControlPinataTinkerClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataTinkerClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_8240E8D8, entitySceneControlPinataTinkerClassFuncGet);

// entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, job, wasCurrent): the tinker's current avatar and job
// (taken, *wasCurrent = 1), else the first of his job list (taken out, *wasCurrent = 0); null when there is none or
// the garden has no tinker.
avatar::avatarInst_s* entitySceneControlPinataTinkerGetNextAvatarToTinker(garden::gardenMain_s* garden, uint32_t* job, uint32_t* wasCurrent) {
  entitySceneControlPinataTinkerInst_s* const tinker = GardenTinker(garden);
  if (tinker == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* const current = tinker->emergencyTinker;
  if (current != nullptr) {
    tinker->emergencyTinker = nullptr;
    *wasCurrent = 1;
    *job = tinker->emergencyTinkerServiceLevel;
    return current;
  }
  if (tinker->tinkerList.listSize == 0) {
    return nullptr;
  }
  entitySceneControlPinataTinkerJob_s* const first = JobBlock(tinker->tinkerList.base);
  avatar::avatarInst_s* const avatar = first->avatar;
  const uint32_t firstJob = first->serviceLevel;
  ds::dsList2RemoveBlock(&tinker->tinkerList, first);
  *wasCurrent = 0;
  *job = firstJob;
  return avatar;
}
DETIP_NATIVE(sub_8240E960, entitySceneControlPinataTinkerGetNextAvatarToTinker);

// entitySceneControlTinkerAddToHeadOfTinkerList(garden, avatar, job, current): the avatar and its job become the
// garden's tinker's current pair, or go first in his list.
void entitySceneControlTinkerAddToHeadOfTinkerList(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar, uint32_t job, uint32_t current) {
  entitySceneControlPinataTinkerInst_s* const tinker = GardenTinker(garden);
  if (current != 0) {
    tinker->emergencyTinker = avatar;
    tinker->emergencyTinkerServiceLevel = job;
    return;
  }
  entitySceneControlPinataTinkerJob_s* const entry = JobBlock(ds::dsList2InsertAt(&tinker->tinkerList, 0));
  entry->avatar = avatar;
  entry->serviceLevel = job;
}
DETIP_NATIVE(sub_8240E9F0, entitySceneControlTinkerAddToHeadOfTinkerList);

// entitySceneControlTinkerTrappedHandler(garden): a trapped tinker avatar goes to sub state 11 (1), unless he is there
// already, or in states 1185 and 1186 outside sub state 5 (0).
int32_t entitySceneControlTinkerTrappedHandler(garden::gardenMain_s* garden) {
  entitySceneControlPinataTinkerInst_s* const tinker = GardenTinker(garden);
  avatar::avatarInst_s* const avatar = tinker->tinkerActor;
  if (avatar == nullptr || BodyFlag(BodyOf(avatar), kBodyTrapped) == 0) {
    return 0;
  }
  const int32_t subState = tinker->state;
  if (subState == kTinkerTrapped) {
    return 0;
  }
  const int32_t state = StrategyId(AnimalStrategy(avatar));
  if (state >= 1185 && state <= 1186 && subState != kTinkerGoHome) {
    return 0;
  }
  entitySceneControlPinataTinker_meSetSubState(tinker, kTinkerTrapped);
  return 1;
}
DETIP_NATIVE(sub_8240EA50, entitySceneControlTinkerTrappedHandler);

// entitySceneControlPinataTinker_meSetSubState(tinker, subState): nothing when he is in it already. Else it is set and
// entered: 1 loads his bundles, 2 lets his avatar go with all his jobs' callouts and frees the service, 3 shows him,
// 4 sets him to work (saying his busy line once to the local user who called him), 5 sends him home (or trapped, or
// removes him), 6 and 7 have him wait for his flag and jump out of and into his hat, 8 marks him met and lets him go,
// 9 and 11 put his interrupted job back first in line (11 traps him too), 12 sends him away for two seconds, 13 makes
// him the controller's and shows him.
void entitySceneControlPinataTinker_meSetSubState(entitySceneControlPinataTinkerInst_s* inst, int32_t subState) {
  avatar::avatarInst_s* const avatar = inst->tinkerActor;
  entityStrategyPinataAnimalInst_s* const strategy = avatar != nullptr ? AnimalStrategy(avatar) : nullptr;
  if (inst->state == subState) {
    return;
  }
  inst->state = subState;
  // Retail quirk: the sub states that reach the avatar's fields do so without a null test.
  const auto putInterruptedBack = [avatar](entityStrategyPinataAnimalInst_s* jobStrategy) {
    avatar::avatarInst_s* const interrupted = entity::entityStrategyPinataAnimalGetTinkerInterrupted(jobStrategy);
    if (interrupted == nullptr) {
      return;
    }
    entitySceneControlTinkerAddToHeadOfTinkerList(AvatarSceneGarden(avatar), interrupted, *entity::entityStrategyPinataAnimalTinkerJob(jobStrategy), *entity::entityStrategyPinataAnimalTinkerIsCurrent(jobStrategy));
    entity::entityStrategyPinataAnimalSetTinkerInterrupted(jobStrategy, nullptr);
  };
  switch (subState) {
    case kTinkerLoading:
      LoadHelperBundles(kTagTinker, &inst->bundles.unit, 1);
      inst->returned = 0;
      break;
    case kTinkerLeave: {
      if (avatar != nullptr) {
        entitySceneControlPinataTinker_meHandleInterrupts(inst);
        avatar::avatarInst_s* const current = inst->tinkerActor;
        if (current != nullptr) {
          RemoveAvatar(current);
          inst->tinkerActor = nullptr;
        }
      }
      app::appScene_s* const scene = inst->base.scene;
      if (scene != nullptr) {
        garden::gardenMain_s* const garden = SceneGarden(scene);
        uint32_t job = 0;
        uint32_t wasCurrent = 0;
        for (avatar::avatarInst_s* waiting = entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, &job, &wasCurrent); waiting != nullptr; waiting = entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, &job, &wasCurrent)) {
          support::supportPinataShopUnmarkAvatarForCallout(waiting, kCalloutTinker);
        }
      }
      support::supportPinataServiceSetServiceInUse(0, kServiceTinker, 0xFFFFFFFEu);
      break;
    }
    case kTinkerShow:
      entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
      PinataBodyOf(inst->tinkerActor)->urgency = kReturnSeconds;
      SelectorTryToDo(strategy, kStrategyShow);
      break;
    case kTinkerWork: {
      if (inst->hasToldPlayerHowToDirectToTinker == 0 && live::liveSessionInstIsUserLocal(0, inst->user) != 0) {
        game::gameEventSendCharacterFromTable(kTagTinker, kLineBusy, nullptr, ControllerObject(&inst->base), nullptr, 1);
        inst->hasToldPlayerHowToDirectToTinker = 1;
      }
      const bool hasJob = inst->emergencyTinker.get() != nullptr;
      SelectorTryToDo(strategy, kStateWork);
      if (hasJob) {
        *entity::entityStrategyPinataAnimalTinkerIsCurrent(strategy) = 1;
      }
      break;
    }
    case kTinkerGoHome: {
      actor::actorBodyInst_s* const body = BodyOf(avatar);
      garden::gardenMain_s* const garden = AvatarSceneGarden(avatar);
      BodyFlag(body, kBodyGoingHome) = 1;
      BodyFlag(body, kBodyTinkerHome) = 1;
      if (SelectorTryToDo(AnimalStrategy(inst->tinkerActor), kStateGoHome) == 0 && entitySceneControlTinkerTrappedHandler(garden) == 0) {
        scene::sceneAvatarRemoveInstX(inst->tinkerActor);
      }
      break;
    }
    case kTinkerJumpOut:
      AddWaitForStandingGoal(MindOf(avatar));
      break;
    case kTinkerJumpIn: {
      actor::actorMindInst_s* const mind = MindOf(avatar);
      AddTransitionGoal(mind, "supportPinataActorStateTransition_JumpInHat");
      AddWaitForStandingGoal(mind);
      AddTransitionGoal(mind, "supportPinataActorStateTransition_Hidden");
      break;
    }
    case kTinkerFinished: {
      entitySceneControlPinataTinkerInst_s* const tinker = GardenTinker(AvatarSceneGarden(avatar));
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTinkerMet, player::playerInstGetCurrentPlayer()) == 0) {
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatTinkerMet, 1);
      }
      entitySceneControlPinataTinker_meSetSubState(tinker, kTinkerLeave);
      break;
    }
    case kTinkerInterrupted:
      putInterruptedBack(strategy);
      break;
    case kTinkerTrapped:
      putInterruptedBack(strategy);
      SelectorTryToDo(strategy, kSelectorTrapped);
      break;
    case kTinkerAway:
      inst->tinkerActor = nullptr;
      inst->returnTimer = kReturnSeconds;
      break;
    case kTinkerArrive:
      entity::entityStrategyPinataAnimalControllerSet(strategy, ControllerObject(&inst->base));
      entitySceneControlPinataTinker_meShowTinker(inst);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8240F178, entitySceneControlPinataTinker_meSetSubState);

// entitySceneControlPinataTinker_meRemoveFromTinkerList(tinker, avatar): the avatar is no longer his job nor in his job
// list; each time it lets go of its callout. Retail quirk: the walk steps on past the job that moved down into a
// removed one's place.
void entitySceneControlPinataTinker_meRemoveFromTinkerList(entitySceneControlPinataTinkerInst_s* inst, avatar::avatarInst_s* avatar) {
  if (inst->emergencyTinker.get() == avatar) {
    inst->emergencyTinker = nullptr;
    support::supportPinataShopUnmarkAvatarForCallout(avatar, kCalloutTinker);
  }
  ds::dsList2_s* const list = &inst->tinkerList;
  for (uint8_t* entry = list->base; entry < list->top.get(); entry += sizeof(entitySceneControlPinataTinkerJob_s)) {
    if (JobBlock(entry)->avatar.get() == avatar) {
      support::supportPinataShopUnmarkAvatarForCallout(avatar, kCalloutTinker);
      List2RemoveBlock(list, entry);
    }
  }
}
DETIP_NATIVE(sub_8240F5D0, entitySceneControlPinataTinker_meRemoveFromTinkerList);

// entitySceneControlPinataTinker_meShowTinker(tinker): the tinker faces a quarter turn and is warped to an unused spawn
// point of the garden among the hubs his entry point asset allows, and that hub is marked in use by him.
void entitySceneControlPinataTinker_meShowTinker(entitySceneControlPinataTinkerInst_s* inst) {
  avatar::avatarInst_s* const avatar = inst->tinkerActor;
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  uint8_t entryPoint[obj::kAidSize];
  uint8_t allowed[256];
  ml::mlVec pos;
  int32_t hub = 0;
  garden::meFindEntryPointAsset(entryPoint, kTagTinker);
  if (!AllowedSpawnHubs(entryPoint, allowed)) {
    return;
  }
  if (garden::gardenWayPointsGetUnusedSpawnPoint(garden, allowed, &pos, &hub, 1, kTagTinker, 0) == 0) {
    return;
  }
  const ml::mlRot_s rot{0.0f, kFaceYaw, 0.0f};
  avatar::avatarRotSetPYR(avatar, &rot);
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  if (body != nullptr) {
    actor::actorBodyRotationClearWantedRotation(body);
  }
  support::supportPinataActorPosWarp(avatar, &pos);
  garden::gardenWayPointsSetHubInUse(garden, hub, AvatarIdNumber(avatar), 1);
}
DETIP_NATIVE(sub_8240F690, entitySceneControlPinataTinker_meShowTinker);

// entitySceneControlPinataTinker_meHandleInterrupts(tinker): while he is the controller's, his strategy takes the
// controller's interrupts. Else an interrupt that hands him a job is accepted: the old job leaves his lists, the
// directed avatar becomes his job with the job the player's cursor marker holds, and when it may be called out a
// tinker going home marks it (callout 32, 64 or 128 by the job, the tinker controller's own job when the player did
// not direct him) and turns back (to work when busy, else to show himself); any other tinker is told of it (message
// 605 with the avatar and the job). A trapped tinker goes to work.
void entitySceneControlPinataTinker_meHandleInterrupts(entitySceneControlPinataTinkerInst_s* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->tinkerActor);
  if (IsController(strategy, &inst->base)) {
    HandleInterrupts(strategy, kInterruptsOwn);
    return;
  }
  if (HandleInterrupts(strategy, kInterruptsDirected) == 0) {
    return;
  }
  entity::entityStrategyPinataAnimalDirectedAccept(strategy);
  if (inst->emergencyTinker.get() != nullptr) {
    entitySceneControlPinataTinker_meRemoveFromTinkerList(inst, inst->emergencyTinker);
  }
  avatar::avatarInst_s* const target = entity::entityStrategyPinataAnimalGetDirectedCurrentType(strategy) != 0 ? entity::entityStrategyPinataAnimalGetDirectedCurrentTarget(strategy) : nullptr;
  inst->emergencyTinker = target;
  if (target != nullptr && support::supportPinataShopCanItemReallyBeMarkedForCallout(target, kServiceTinker) != 0) {
    cursor::cursorInst_s* cursor = nullptr;
    app::appScene_s* const scene = inst->base.scene;
    if (scene != nullptr) {
      // The original also tests the cursor block's address (the pinata workspace +2280) against 0, which it never is.
      cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
    }
    // Retail quirk: with no cursor the marker is read from guest address 224; natively there is no job then.
    uint32_t job = cursor != nullptr ? cursor::cursorInstGetMarker(cursor)->gift.extra : 0;
    avatar::avatarInst_s* const tinkerAvatar = inst->tinkerActor;
    inst->emergencyTinkerServiceLevel = job;
    if (StrategyId(AnimalStrategy(tinkerAvatar)) == kStateGoHome) {
      if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(JuiceOf(tinkerAvatar)) == 0) {
        auto* const controller = reinterpret_cast<entitySceneControlPinataTinkerInst_s*>(support::supportPinataSceneGetTinkerController());
        job = controller != nullptr ? controller->controllerJob : 0u;
      }
      const uint32_t callout = job < 1 ? 32u : (job == 1 ? 64u : 128u);
      support::supportPinataShopMarkAvatarForCallout(inst->emergencyTinker, callout);
      const bool busy = BodyFlag(BodyOf(inst->tinkerActor), kBodyWorkingA) != 0;
      entitySceneControlPinataTinker_meSetSubState(inst, busy ? kTinkerWork : kTinkerShow);
    } else {
      entitySceneControlPinataTinkerMsgJob_s msg{};
      obj::objMsgInit(&msg.header, kMsgNewJob);
      msg.avatar = inst->emergencyTinker;
      msg.job = job;
      SendMsg(&tinkerAvatar->objectInstance, &msg.header);
    }
  }
  if (inst->state == kTinkerTrapped) {
    entitySceneControlPinataTinker_meSetSubState(inst, kTinkerWork);
  }
}
DETIP_NATIVE(sub_8240F820, entitySceneControlPinataTinker_meHandleInterrupts);

// entitySceneControlPinataTinker_meInitTinkerSpeechbank(avatar): the tinker's lines (the garden tinker controller's)
// whose names are aids of existing assets go into his speech bank: the asking lines for state 1185 (kind 1), the
// working lines for 1186 (kind 2).
void entitySceneControlPinataTinker_meInitTinkerSpeechbank(avatar::avatarInst_s* avatar) {
  entitySceneControlPinataTinkerInst_s* const tinker = GardenTinker(garden::gardenMainGetGarden());
  InitHelperSpeechbank(avatar, tinker->hitPhrases, tinker->waterPhrases);
}
DETIP_NATIVE(sub_8240F9D8, entitySceneControlPinataTinker_meInitTinkerSpeechbank);

// entitySceneControlPinataTinker_meCreateTinker(tinker): when he has no avatar, the tinker is spawned by the garden's
// entrance with his budget exception (class 2) set around it (then class 46 for tag 1), made the controller's own and
// not a resident, sent to go home (strategy 1141) and his body's initial state set to 91.
void entitySceneControlPinataTinker_meCreateTinker(entitySceneControlPinataTinkerInst_s* inst) {
  if (inst->tinkerActor.get() != nullptr) {
    return;
  }
  const ml::mlVec pos{kHelperSpawnX, kHelperSpawnY, kHelperSpawnZ};
  garden::gardenBudgetSetException(kTagTinker, 2);
  inst->tinkerActor = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &pos, &kZeroRot, kTagTinker, 0u, 0, 1.0f, 1.0f);
  garden::gardenBudgetSetException(1, 46);
  SetJuiceController(inst->tinkerActor, &inst->base);
  support::supportPinataMsg_Send_SetResident(inst->tinkerActor, 0, 1);
  AsActorStrategy(AnimalStrategy(inst->tinkerActor))->initialStrategyId = kStrategyGoHome;
  BodyOf(inst->tinkerActor)->_state.initialStateId = kBodyStateInHat;
}
DETIP_NATIVE(sub_8240FB08, entitySceneControlPinataTinker_meCreateTinker);

// entitySceneControlPinataTinkerInst_Serialise(stream, inst): the instance (1472 bytes on the guest): the sub state
// (dropped), the tinker actor, the jobs (an avatar and a service level each, dropped), the emergency job, the two
// flags and the give up time, his hit and water phrases (as a loop) and the last dino bone tinkered (dropped). A tinker
// read back while loading asks to start loading again, which does nothing as he is in that sub state already (as in
// the original). 1.
int32_t entitySceneControlPinataTinkerInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataTinkerInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataTinkerInst_s));
  RWIntLeaveSuccess(stream, &inst->state, "state");
  RWPointer(stream, &inst->tinkerActor, "tinkerActor");
  ds::dsList2_s* const list = &inst->tinkerList;
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(entitySceneControlPinataTinkerJob_s)), "tinkerList"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, list, entry)) {
    entitySceneControlPinataTinkerJob_s* const job = JobBlock(entry);
    RWPointer(stream, &job->avatar, "avatar");
    RWIntLeaveSuccess(stream, &job->serviceLevel, "serviceLevel");
  }
  RWPointer(stream, &inst->emergencyTinker, "emergencyTinker");
  RWIntLeaveSuccess(stream, &inst->emergencyTinkerServiceLevel, "emergencyTinkerServiceLevel");
  RWBool(stream, &inst->hasToldPlayerHowToDirectToTinker, "hasToldPlayerHowToDirectToTinker");
  RWBool(stream, &inst->tinkerGoingToFirstTinker, "tinkerGoingToFirstTinker");
  RWFloat(stream, &inst->giveUpOnTinkerTime, "giveUpOnTinkerTime");
  stream->isSerialisingLoop = 1;
  SerialisePhrases(stream, inst->hitPhrases, "hitPhrases");
  stream->isSerialisingLoop = 1;
  SerialisePhrases(stream, inst->waterPhrases, "waterPhrases");
  stream->isSerialisingLoop = 0;
  RWTagLeaveSuccess(stream, &inst->lastDinoBoneTinkered, "lastDinoBoneTinkered");
  if (stream->streamType == kStreamRead && inst->state == kTinkerLoading) {
    entitySceneControlPinataTinker_meSetSubState(inst, kTinkerLoading);
  }
  return 1;
}
DETIP_NATIVE(sub_8240FBE8, entitySceneControlPinataTinkerInst_Serialise);

// entitySceneControlPinataSubGarden_meLeaveCallback(inst, -, cancelled) (name proposed; the sub garden's message
// handler passes it, the source map put it here): leaving went ahead: the session properties' end requested, the local
// player's sub garden slot let go and every scene controller told (message 136 with the session properties' session
// key). Cancelled, running session properties are stopped (gameLiveSessionPropertiesSetMode(0)). The original returns what the last call left in r3 (inst when
// none ran); natively it returns nothing.
void entitySceneControlPinataSubGarden_meLeaveCallback(scene::sceneControlObjInst_s* inst, [[maybe_unused]] uint32_t unused, uint32_t cancelled) {
  constexpr uint32_t kMsgSubGardenLeft = 136;
  game::gameLiveSessionPropertiesState_s* const properties = game::gameLiveSessionPropertiesGetState();
  if (cancelled != 0) {
    if (properties->mode != 0) {
      game::gameLiveSessionPropertiesSetMode(0);
    }
    return;
  }
  properties->endRequested = 1;
  ReleaseSubGardenSlot(inst);
  struct {
    obj::objMsg_s header;
    uint8_t sessionKey;
    uint8_t unknown_05[3];
  } msg{};
  obj::objMsgInit(&msg.header, kMsgSubGardenLeft);
  msg.sessionKey = properties->sessionKey;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_8240E6D0, entitySceneControlPinataSubGarden_meLeaveCallback);

// entitySceneControlPinataSubGarden_meLeave(inst) (name proposed, as above): in a multiplayer game a client lets its
// sub garden slot go; the host says the system line 234.
void entitySceneControlPinataSubGarden_meLeave(scene::sceneControlObjInst_s* inst) {
  constexpr uint32_t kCharacterSystem = 383;
  constexpr uint32_t kLineSubGardenLeave = 234;
  if (live::liveSessionInstIsMultiplayerGame(0) == 0) {
    return;
  }
  if (IsClient()) {
    ReleaseSubGardenSlot(inst);
    return;
  }
  game::gameEventSendCharacterFromTable(kCharacterSystem, kLineSubGardenLeave, nullptr, nullptr, nullptr, 1);
}
DETIP_NATIVE(sub_8240E7C8, entitySceneControlPinataSubGarden_meLeave);

// entitySceneControlPinataTinkerWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// tinkerControllerInst.
int32_t entitySceneControlPinataTinkerWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataTinkerWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataTinkerWorkspace_s));
  RWPointer(stream, &workspace->tinkerControllerInst, "tinkerControllerInst");
  return 1;
}
DETIP_NATIVE(sub_82410088, entitySceneControlPinataTinkerWorkspace_Serialise);

// The tinker's getter handed to the class table and his serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataTinkerInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataTinker, entitySceneControlPinataTinkerClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataTinker), serialise::SerialiseFuncOf<entitySceneControlPinataTinkerInst_s, entitySceneControlPinataTinkerInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity::scenecontrol {

namespace {

entitySceneControlPinataTinkerInst_s* TinkerOf(scene::sceneControlObjInst_s* tinker) {
  return reinterpret_cast<entitySceneControlPinataTinkerInst_s*>(tinker);
}

}  // namespace

avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(const entitySceneControlPinataTinkerInst_s* inst) {  // +0xA4
  return inst->tinkerActor;
}

avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(scene::sceneControlObjInst_s* tinker) {
  return TinkerOf(tinker)->tinkerActor;
}

avatar::avatarInst_s* entitySceneControlPinataTinkerGetTarget(scene::sceneControlObjInst_s* tinker) {  // +0xBC
  return TinkerOf(tinker)->emergencyTinker;
}

uint16_t entitySceneControlPinataTinkerGetQueued(scene::sceneControlObjInst_s* tinker) {  // +0xB8, the job list's count
  return TinkerOf(tinker)->tinkerList.listSize;
}

int32_t* entitySceneControlPinataTinkerGetSentTag(entitySceneControlPinataTinkerInst_s* tinker) {  // +0x5BC
  return &tinker->lastDinoBoneTinkered;
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

avatar::avatarInst_s* entitySceneControlPinataTinkerGetHelper(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {
  return tinker->tinkerActor;
}

uint16_t entitySceneControlPinataTinkerGetMarkedCount(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {
  return tinker->tinkerList.listSize;
}

// The guest reads the job's word (the avatar he works on); its callers only test it against 0.
uint32_t entitySceneControlPinataTinkerGetJob(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {
  return tinker->emergencyTinker != nullptr ? 1u : 0u;
}

uint32_t entitySceneControlPinataTinkerGetKind(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {  // +0xC4
  return tinker->controllerJob;
}

uint32_t* entitySceneControlPinataTinkerGetBusy(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {  // +0xCC
  return &tinker->tinkerGoingToFirstTinker;
}

float entitySceneControlPinataTinkerGetWorkTime(scenecontrol::entitySceneControlPinataTinkerInst_s* tinker) {  // +0xD0
  return tinker->giveUpOnTinkerTime;
}

int32_t entitySceneControlPinataTinkerGetLastDinoBoneTinkered(const scene::sceneControlObjInst_s* tinker) {
  return reinterpret_cast<const scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker)->lastDinoBoneTinkered;
}

}  // namespace detip::native::entity
