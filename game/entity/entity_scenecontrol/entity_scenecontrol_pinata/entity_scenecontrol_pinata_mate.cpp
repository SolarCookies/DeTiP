// entity_scenecontrol_pinata_mate, native: the pinata mate scene controller, the romance of two animals: the flirt and
// its camera, the walk to the stage or into a home, the mini game, the cut scene and the walk back out.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "game/tags/tags_save.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataMateInst_s;
using Params = entitySceneControlPinataMateParams_s;

// The home walk's states the mate scene drives (entityStrategyPinataAnimal's home state, +4904).
constexpr int32_t kHomeStateEntering = 56;
constexpr int32_t kHomeStateInside = 75;
constexpr int32_t kHomeStateFailed = 85;
constexpr uint32_t kHomeSubStateLeave = 83;

constexpr uint32_t kStrategyMate = 1141;
constexpr uint32_t kStageMate = 41;

constexpr uint32_t kStatFlirtCam = 9132;
constexpr uint32_t kStatWalkCam = 9169;

constexpr float kRetryMin = 2.0f;    // 0x820E6F80
constexpr float kRetryMax = 4.0f;    // 0x8216118C
constexpr float kEntranceReach = 1.5f;  // 0x820F5AA8

// The interrupt masks of the romance (guest constant data): the ones handled each tick (0x820E71E4) and the ones that
// end the mating (0x820E71DC).
constexpr uint32_t kInterruptsHandled[2] = {0x1BEFF8F1u, 0x200007FFu};
constexpr uint32_t kInterruptsEnding[2] = {0x1410070Eu, 0x20000000u};
constexpr uint32_t kInterruptMoveOutOfWay = 0x02000000u;

const entity::interruptMask_s* Mask(const uint32_t (&words)[2]) {
  return reinterpret_cast<const entity::interruptMask_s*>(words);
}

// The avatar of stage slot `index`.
avatar::avatarInst_s* SlotActor(const Inst* inst, uint32_t index) {
  return support::supportPinataStageGetActor(inst->stage, index);
}

void SetMode(Inst* inst, uint32_t mode) {
  entitySceneControlPinataMate_meSetMode(inst, mode);
}

// The goal an animal that failed to get home is given (a wait of 2 to 4 seconds), then it enters again.
void meInitEnter(Inst* inst, uint32_t index);

void RetryEnter(Inst* inst, uint32_t index, actor::actorMindGoal_s* goal) {
  auto* const wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(goal);
  wait->extra.timeMin = kRetryMin;
  wait->extra.timeMax = kRetryMax;
  meInitEnter(inst, index);
}

// The home walk of a strategy failed: HomeFailX, then the strategy told its home changed. Stage 1 hands
// HomeStrategyChanged what HomeFailX leaves in r3; natively that is the strategy.
void FailHomeWalk(AnimalStrategy* strategy) {
  entity::entityStrategyPinataAnimalHomeFailX(strategy);
  entity::entityStrategyPinataAnimalHomeStrategyChanged(strategy);
}

// The host player's romances of the controller's species: 0 until the host has romanced it. The species is read after
// the host is found, as the original does.
uint32_t HostRomancesOfSpecies(const Inst* inst) {
  player::playerInst_s* const host = player::playerMainGetHost();
  return player::playerInstGetSpeciesRomances(host, inst->speciesTag);
}

// The game id's instance (gameIdFindOwner(gameId, a, 1)), as the avatar it is.
avatar::avatarInst_s* FindOwner(const obj::gameIdComplete_s* gameId, uint32_t a) {
  return reinterpret_cast<avatar::avatarInst_s*>(game::gameIdFindOwner(gameId, a, 1));
}

// The ui told a message about an animal the cursor of this box directs (the cursor's game id local).
void TellUiOfDirectedAnimal(actor::actorStrategyInst_s* strategy, uint32_t id) {
  cursor::cursorInst_s* const cursor = cursor::cursorMainGetCursorDirectingActor(strategy->actor);
  if (cursor == nullptr) {
    return;
  }
  const obj::gameIdComplete_s& gameId = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(gameId.key, gameId.save)) != -1) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, id);
  ui::uiSystemMessageHandler(&msg);
}

// An animal's strategy taken by this controller (+1764, +2696 cleared), and when the cursor directing the animal is
// this box's its ui told (message 661).
void TakeControlledStrategy(Inst* inst, actor::actorStrategyInst_s* strategy) {
  constexpr uint32_t kMsgTaken = 661;
  entity::entityStrategyPinataAnimalTakeController(AnimalStrategyOf(strategy), inst);
  TellUiOfDirectedAnimal(strategy, kMsgTaken);
}

// The garden cursor of the controller's scene (the pinata workspace's ui game block, its +20), null when any step is
// missing. The original tests the block's address against 0, which natively is the pinata workspace.
cursor::cursorInst_s* GardenCursor(const Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  if (scene == nullptr) {
    return nullptr;
  }
  scene::sceneMainPinataWorkspace_s* const pinata = app::appSceneGetPinata(scene);
  if (pinata == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(pinata, 0);
}

// The cursor hijacked for the flirt cam, or its hijack count raised.
void HijackCursor(cursor::cursorInst_s* cursor) {
  uint32_t* const hijacks = cursor::cursorInstGetHijackCount(cursor);
  if (*hijacks == 0) {
    cursor::cursorInstHijack(cursor, 1, 0, 0, 0);
  } else {
    ++*hijacks;
  }
}

// Declared ahead for the clean up. (meStopMateTune and meCleanUpFlirtCam are the scene control's own, outside this
// file's unnamed namespace: entity_scenecontrol_pinata_mate_ida.h declares them for the other files.)
void meCleanUpActor(Inst* inst, uint32_t index);
void meHandleInterrupts(Inst* inst);
void meHandleAvatarRemoved(Inst* inst, avatar::avatarInst_s* removed);
void meTickActorEntering(Inst* inst, uint32_t index);
uint32_t meCheckForWalkCam(Inst* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, avatar::avatarInst_s* viewer);
void meSetUpFlirtCam(Inst* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second);
void meHandleMoveOutOfWay(Inst* inst, actor::actorStrategyInst_s* const (&movers)[2], avatar::avatarInst_s* const (&mates)[2]);
uint32_t meLeaveMatingFail(Inst* inst, avatar::avatarInst_s* const (&actors)[2], AnimalStrategy* const (&strategies)[2]);
void meInstTick(Inst* inst);

// meGetSize(sizeInfo): an instance is 336 bytes on the guest, its parameters 272.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823E8DA8, meGetSize);

// meInstConstruct(inst, params, netCreate): made here from the parameters: the first actor's species, the flirt
// timers, whether the host has romanced the species, the stage between the two actors, both actors' strategies taken
// (strategy 1141, abilities 3 and 4 off, reluctant surfaces crossed) and the box key. Both: no xui scene or flirt cam,
// the spawn list, and the mini game script by the species' name (zz1, zz2, else the generic one). Returns 1.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t netCreate) {
  // Retail quirk: a controller made from the net reads its species from a local the original never set; natively it
  // is 0.
  int32_t species = 0;
  if (netCreate == 0) {
    species = params->actors[0]->_pinata.tag;
    inst->speciesTag = species;
    inst->timeOutTime = params->timeOutTime;
    inst->alertTime = params->alertTime;
    inst->postMateWaitTime = params->postMateWaitTime;
    inst->_wildcard.probabilityOpportunityFromMinigame = params->probabilityOpportunityFromMinigame;
    inst->_wildcard.probabilityBothParentsWildcards = params->probabilityBothParentsWildcards;
    const uint32_t romances = HostRomancesOfSpecies(inst);
    inst->walkStates[0] = 0;
    inst->walkStates[1] = 0;
    inst->hasStartedSomethingElse[0] = 0;
    inst->hasStartedSomethingElse[1] = 0;
    inst->mateTunePlaying = 0;
    inst->_wildcard.ownersFixedWildcardId = romances == 0 ? 1 : 0;
    support::supportPinataStage_s* const stage = support::supportPinataStageAlloc(params->actors[0], params->actors[1], 1);
    inst->preFlirtDelayTimer = 0.0f;
    inst->stage = stage;
    inst->unknown_A4 = -1;
    inst->unknown_A8 = -1;
    for (uint32_t index = 0; index < 2; ++index) {
      avatar::avatarInst_s* const actor = params->actors[index];
      TakeControlledStrategy(inst, StrategyOf(actor));
      actor::actorStrategyInst_s* const strategy = StrategyOf(actor);
      if (strategy->actor->scene.get() != nullptr) {
        actor::actorStrategyInstSetStrategyId(strategy, kStrategyMate);
      } else {
        strategy->initialStrategyId = kStrategyMate;
      }
      support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
      support::supportPinataMsg_Send_AbilityModify(actor, 4, 0);
      entity::entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMindOf(actor), 1);
    }
    inst->unknown_11C = 0;
    inst->interruptReason = 0;
    inst->owner = params->owner;
  }
  inst->alertHandle = 0xFFFFFFFFu;
  inst->flirtCamHandle = 0xFFFFFFFFu;
  ds::dsList2ConstructX(&inst->houseBusyList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 4, 0);
  const uint8_t* script = params->scriptAid;
  if (tags::RegionOf(species) == tags::Region::kPinarctic) {
    script = params->scriptAidArctic;
  } else if (tags::RegionOf(species) == tags::Region::kDessertDesert) {
    script = params->scriptAidDesert;
  }
  std::memcpy(inst->_mmg.scriptAid, script, obj::kAidSize);
  return 1;
}
DETIP_NATIVE(sub_823E8E48, meInstConstruct);

// Whether a romance that was saved with both its animals and their home has lost one to a missing mod
// (game/tags/tags_dormant.h). An animal that was let go is not missed. Native only.
bool SomeoneIsMissing(const Inst* inst) {
  if (!tags::GardenDormant().Any() || inst->stage.get() == nullptr) {
    return false;
  }
  for (uint32_t index = 0; index < 2; ++index) {
    if (support::supportPinataStageGetActor(inst->stage, index) == nullptr && inst->hasStartedSomethingElse[index] == 0) {
      return true;
    }
  }
  return inst->mode == kMateModeWalkIn && inst->mateHouse.get() == nullptr;
}

// meInstMessage(inst, msg): the mate controller's messages, then the scene controller's.
//   128  a box left: the romance for it is removed (mode 23)
//   159  an avatar replaced in either stage slot
//   160, 316, 321  an avatar removed
//   163  started: mode 0 when the player has the flirt cam stat (9132), else 1, then the interrupts handled
//   167  both actors' mating feelings cleared
//   169  the mini game won; 171 it failed
//   173  restored: the box key filled in when unset; for another box the romance is removed, else the cursor hijacked
//        again, the flirt cam reopened and the stage's path rebuilt
//   534  whether an avatar is one of the two once the scene is past mode 8
//   536  the home asked for; 643 whether the home is in a romance
//   685  the box key asked for
//   707, 708  mode 19
//   715  the result from the net: on success both actors remember the romance (event 23), the player's romance stat
//        (9272) is set, and the romances of the species are raised (stat 9311, then 9312)
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kStatRomanced = 9272;
  constexpr uint32_t kStatRomances = 9311;
  constexpr uint32_t kStatRomancedSpecies = 9312;
  constexpr uint32_t kStatAutoSpeciesRomances = 5;
  constexpr uint32_t kEventRomance = 23;
  constexpr uint32_t kUnsetHandle = 0xEEEEEEEEu;  // a handle the serialiser left to be made again
  support::supportPinataStage_s* const stage = inst->stage;
  switch (msg->id) {
    case kMateMsgBoxLeft: {
      const auto* box = AsMsg<entitySceneControlPinataMateMsgBox_s>(msg);
      if (inst->owner == box->key && box->clear == 0) {
        SetMode(inst, kMateModeRemoved);
      }
      break;
    }
    case kMateMsgAvatarReplaced: {
      const auto* replaced = AsMsg<entitySceneControlPinataMateMsgReplaced_s>(msg);
      if (support::supportPinataStageGetActor(stage, 0) == replaced->oldAvatar.get()) {
        support::supportPinataStageSetActor(stage, 0, replaced->newAvatar);
      }
      if (support::supportPinataStageGetActor(inst->stage, 1) == replaced->oldAvatar.get()) {
        support::supportPinataStageSetActor(inst->stage, 1, replaced->newAvatar);
      }
      break;
    }
    case kMateMsgAvatarRemoved:
    case kMateMsgAvatarRemoved316:
    case kMateMsgAvatarRemoved321:
      meHandleAvatarRemoved(inst, AsMsg<entitySceneControlPinataMateMsgAvatar_s>(msg)->avatar);
      break;
    case kMateMsgSceneBegin:
      SetMode(inst, support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFlirtCam, player::playerInstGetCurrentPlayer()) != 0 ? 0 : 1);
      meHandleInterrupts(inst);
      break;
    case kMateMsgSceneEnd:
      for (uint32_t index = 0; index < 2; ++index) {
        avatar::avatarInst_s* const actor = SlotActor(inst, index);
        if (actor != nullptr) {
          ClearMatingFeeling(BodyOf(actor));
        }
      }
      break;
    case kMateMsgMinigameWon: {
      const uint32_t romances = HostRomancesOfSpecies(inst);
      entitySceneControlPinataMateHandleMinigameResult(inst, 1, AsMsg<entitySceneControlPinataMateMsgResult_s>(msg)->success, romances == 0 ? 1 : 0, 0);
      break;
    }
    case kMateMsgMinigameFailed:
      entitySceneControlPinataMateHandleMinigameResult(inst, 0, 0, 0, 0);
      break;
    case kMateMsgRestored: {
      if (SomeoneIsMissing(inst)) {
        inst->cursorHijacked = 0;
        inst->flirtCamHandle = 0xFFFFFFFFu;
        SetMode(inst, kMateModeRemoved);
        break;
      }
      if (static_cast<int8_t>(inst->owner) <= 0) {
        inst->owner = static_cast<uint8_t>(LocalSessionKey());
      }
      if (static_cast<int8_t>(inst->owner) != static_cast<int8_t>(LocalSessionKey())) {
        SetMode(inst, kMateModeRemoved);
        break;
      }
      if (inst->cursorHijacked != 0) {
        cursor::cursorInst_s* const cursor = GardenCursor(inst);
        if (cursor != nullptr && cursor::cursorInstGetMarker(cursor) != nullptr) {
          HijackCursor(cursor);
        }
      }
      if (inst->alertHandle == kUnsetHandle) {
        inst->alertHandle = 0xFFFFFFFFu;
      }
      if (inst->flirtCamHandle == kUnsetHandle) {
        inst->flirtCamHandle = ui::uiGameShowFightRemoteCamera(inst, SlotActor(inst, 0), SlotActor(inst, 1));
      }
      if (inst->stage.get() != nullptr) {
        support::supportPinataStageRebuildPath(inst->stage);
      }
      break;
    }
    case kMateMsgIsInRomance: {
      auto* query = AsMsg<entitySceneControlPinataMateMsgQuery_s>(msg);
      avatar::avatarInst_s* const avatar = query->avatar;
      if (support::supportPinataStageGetActor(stage, 0) == avatar && static_cast<int32_t>(inst->mode) >= 8) {
        query->answer = 1;
      }
      if (support::supportPinataStageGetActor(inst->stage, 1) == avatar && static_cast<int32_t>(inst->mode) >= 8) {
        query->answer = 1;
      }
      break;
    }
    case kMateMsgGetHome:
      AsMsg<entitySceneControlPinataMateMsgAvatar_s>(msg)->avatar = inst->mateHouse;
      break;
    case kMateMsgIsHomeInRomance: {
      auto* query = AsMsg<entitySceneControlPinataMateMsgQuery_s>(msg);
      if (query->avatar.get() == inst->mateHouse.get() && inst->eggDeliveryRef != 0) {
        query->answer = 1;
      }
      break;
    }
    case kMateMsgGetBoxKey:
      AsMsg<entitySceneControlPinataMateMsgBoxKey_s>(msg)->key = inst->owner;
      break;
    case kMateMsgRestore707:
    case kMateMsgRestore708:
      SetMode(inst, kMateModeRestored);
      break;
    case kMateMsgNetResult: {
      const auto* result = AsMsg<entitySceneControlPinataMateMsgResult_s>(msg);
      const uint32_t romances = HostRomancesOfSpecies(inst);
      entitySceneControlPinataMateHandleMinigameResult(inst, result->success, result->a, romances == 0 ? 1 : 0, result->b);
      if (result->success == 0) {
        break;
      }
      avatar::avatarInst_s* const first = SlotActor(inst, 0);
      avatar::avatarInst_s* const second = SlotActor(inst, 1);
      requirements::requirementsMemoryRememberEvent(kEventRomance, first, second, 1);
      requirements::requirementsMemoryRememberEvent(kEventRomance, second, first, 1);
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRomanced);
      const uint32_t romanced = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatAutoSpeciesRomances, inst->speciesTag, player::playerInstGetCurrentPlayer());
      if (support::supportPinataMsg_RaisePlayerStat(kStatRomances, romanced + 1) != 0) {
        support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatRomancedSpecies, inst->speciesTag);
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823E90F0, meInstMessage);

// meHandleInterrupts(inst): both actors' handled interrupts cleared and the mating ending ones taken. When one came
// and the mini game is not on, the romance is removed (mode 23), unless an actor's body is busy (its flag byte 52) or
// in state 26, 53, 59 or 125.
void meHandleInterrupts(Inst* inst) {
  bool interrupted = false;
  for (uint32_t index = 0; index < 2; ++index) {
    avatar::avatarInst_s* const actor = SlotActor(inst, index);
    if (actor == nullptr) {
      continue;
    }
    AnimalStrategy* const strategy = AnimalStrategyOf(actor);
    entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, Mask(kInterruptsHandled));
    if (entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, Mask(kInterruptsEnding)) != 0) {
      interrupted = true;
    }
  }
  if (!interrupted || inst->mode == kMateModeMinigame) {
    return;
  }
  for (uint32_t index = 0; index < 2; ++index) {
    avatar::avatarInst_s* const actor = SlotActor(inst, index);
    if (actor == nullptr) {
      continue;
    }
    actor::actorBodyInst_s* const body = BodyOf(StrategyOf(actor)->actor);
    if (PinataBodyOf(body)->flags[pinataactor::kFlagUseOldFloor] != 0) {
      return;
    }
    switch (static_cast<int32_t>(body->_state.id)) {
      case 26:
      case 53:
      case 59:
      case 125:
        return;
      default:
        break;
    }
  }
  SetMode(inst, kMateModeRemoved);
}
DETIP_NATIVE(sub_823EBBF8, meHandleInterrupts);

}  // namespace

// meCleanUpFlirtCam(inst, clearFlirtCamStat, clearWalkCamStat): the flirt cam's scene closed, the stats asked for
// cleared (9132 and 9169), and the garden cursor's hijack given back (the whole hijack undone when it was the last).
void meCleanUpFlirtCam(Inst* inst, uint32_t clearFlirtCamStat, uint32_t clearWalkCamStat) {
  uint32_t* const cam = &inst->flirtCamHandle;
  if (static_cast<int32_t>(*cam) == -1) {
    return;
  }
  ui::uiXuiSystem_s* const system = ui::uiGetXuiSystem();
  if (system != nullptr) {
    ui::uiXuiSystemSceneClose(system, cam);  // r5 (the controller) is left over
    *cam = 0xFFFFFFFFu;
  }
  if (clearFlirtCamStat != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatFlirtCam, 0);
  }
  if (clearWalkCamStat != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatWalkCam, 0);
  }
  cursor::cursorInst_s* const cursor = GardenCursor(inst);
  if (cursor == nullptr) {
    return;
  }
  uint32_t* const hijacks = cursor::cursorInstGetHijackCount(cursor);
  if (*hijacks == 1) {
    cursor::cursorInstUnhijackInlined(cursor);
  }
  --*hijacks;
  inst->cursorHijacked = 0;
}
DETIP_NATIVE(sub_823EC718, meCleanUpFlirtCam);

// meStopMateTune(inst): a playing mate tune is stopped: event 11 of the ambient tune, here or through the net sync to
// the romance's box.
void meStopMateTune(Inst* inst) {
  constexpr uint32_t kTuneEventStop = 11;
  if (inst->mateTunePlaying == 0) {
    return;
  }
  const uint32_t box = inst->owner;
  if (live::liveSessionInstIsUserLocal(0, box) != 0) {
    entitySceneControlPinataAmbientTuneSetEvent(kTuneEventStop);
  } else {
    support::supportPinataAudioNetSyncSendAmbientTuneSet(box, kTuneEventStop);
  }
  inst->mateTunePlaying = 0;
}
DETIP_NATIVE(sub_823ECBF0, meStopMateTune);

namespace {

// meInstDestruct(inst): the stage freed, the spawn list destroyed, and the home given back to the ui (message 674)
// with its mating marks cleared.
void meInstDestruct(Inst* inst) {
  constexpr uint32_t kMsgHomeFree = 674;
  support::supportPinataStageFree(inst->stage, kStageMate);
  ds::dsList2Destruct(&inst->houseBusyList);
  avatar::avatarInst_s* const home = inst->mateHouse;
  if (home == nullptr) {
    return;
  }
  entity::entityAvatarPinataHomeClearMatingMarks(home);
  entitySceneControlPinataMateMsgAvatar_s msg;
  obj::objMsgInit(&msg.header, kMsgHomeFree);
  msg.avatar = home;
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_823E9070, meInstDestruct);

// meCleanUpActor(inst, index): the actor of a slot let go once: its abilities 3 and 4 back, its interaction icon's
// pulse stopped, interactions possible again (sent unless the session forbids it), reluctant surfaces avoided again,
// no longer deflected around the home, its mating feelings cleared and its strategy free of the controller (the
// selector picking something to do when it was in strategy 1141). The slot is emptied. The original is called with a
// third argument it never reads.
void meCleanUpActor(Inst* inst, uint32_t index) {
  constexpr float kNoInteractionPulse = -2.3f;  // 0x821611C4
  uint32_t* const cleaned = &inst->hasStartedSomethingElse[index];
  if (*cleaned != 0) {
    return;
  }
  avatar::avatarInst_s* const actor = SlotActor(inst, index);
  if (actor == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
  actor::actorStrategyInst_s* const strategy = StrategyOf(actor);
  if (juice->floaticons.pulseActive != 0) {
    juice->floaticons.pulseActive = 0;
    juice->floaticons.fadesHaveCompleted = 0;
    juice->floaticons.pulseSpeed = kNoInteractionPulse;
  }
  juice->interactionPossible = 1;
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
  }
  entity::entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMindOf(actor), 0);
  avatar::avatarInst_s* const home = inst->mateHouse;
  if (home != nullptr) {
    avatar::avatarDeflectRemoveIgnoreAvatar(actor, home);
  }
  ClearMatingFeeling(BodyOf(actor));
  const uint32_t kind = strategy->strategyId;
  AnimalStrategy* const animal = AnimalStrategyOf(strategy);
  entity::entityStrategyPinataAnimalControllerSet(animal, nullptr);
  if (kind == kStrategyMate) {
    entity::entityStrategyPinataSelectorDoSomething(animal, entity::entityStrategyPinataAnimalGetSelector(animal));
  }
  *cleaned = 1;
  support::supportPinataStageSetActor(inst->stage, index, nullptr);
}
DETIP_NATIVE(sub_823EA578, meCleanUpActor);

}  // namespace

// entitySceneControlPinataMateClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataMateClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823E8DC0, entitySceneControlPinataMateClassFuncGet);

// entitySceneControlPinataMateStartMinigame(): the mate mini game's script scene pushed onto the active scene for the
// romance of the mini game's id. On the host the controller gives the actors and the script; on a client the mating
// does, and when its actors are gone the mini game is reported failed. 1 when pushed, else 0.
uint32_t entitySceneControlPinataMateStartMinigame() {
  constexpr int32_t kScenePushId = 4;
  obj::gameIdComplete_s uid{};
  uint8_t script[obj::kAidSize] = {};
  obj::gameIdComplete_s firstId{};
  obj::gameIdComplete_s secondId{};
  char label[128] = {};
  support::supportPinataSceneGetUidForMateMinigame(&uid);
  avatar::avatarInst_s* first = nullptr;
  avatar::avatarInst_s* second = nullptr;
  if (!IsClient()) {
    // Retail quirk: without a controller for the id its fields are read at guest address 0; natively nothing starts.
    Inst* const inst = reinterpret_cast<Inst*>(support::supportPinataSceneGetMateControllerForUser(&uid));
    if (inst == nullptr) {
      return 0;
    }
    first = SlotActor(inst, 0);
    second = SlotActor(inst, 1);
    std::memcpy(script, inst->_mmg.scriptAid, obj::kAidSize);
  } else {
    entitySceneControlPinataMateNetSyncGetActorIdsToMate(&uid, &firstId, &secondId, script);
    first = FindOwner(&firstId, 0);
    second = FindOwner(&secondId, 0);
    if (first == nullptr || second == nullptr) {
      entitySceneControlPinataMateNetSyncSendCompletedMinigame(&uid, 0, 0, 0, 0);
      return 0;
    }
  }
  if (first == nullptr || second == nullptr) {
    return 0;
  }
  app::appScene_s* const scene = app::appSceneGetSceneById(1);
  asset::assetDbFindByHash(label, script);
  app::appScenePush(scene, label, kScenePushId, 1, 0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_823EC138, entitySceneControlPinataMateStartMinigame);

// meIsMateFree(inst, animal): 1 when the home has no romance going on (+0xEF8 is 0).
int32_t meIsMateFree([[maybe_unused]] Inst* inst, avatar::avatarInst_s* animal) {
  return *entity::entityAvatarPinataHomeGetMating(animal) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823EC128, meIsMateFree);

// meResetFlirtDelayTimer(timer): a new random delay before the next flirt, 0.2 to 0.5 seconds.
void meResetFlirtDelayTimer(float* timer) {
  constexpr float kDelayRange = 0.3f;    // 0x8210AA10
  constexpr float kDelayMinimum = 0.2f;  // 0x820C92DC
  const float unit = actor::RandomUnit();
  *timer = unit * kDelayRange + kDelayMinimum;
}
DETIP_NATIVE(sub_823EBE78, meResetFlirtDelayTimer);

// entitySceneControlPinataMateCleanUp(inst): the tune stopped where it plays here, the home free of its mate, both
// actors and the flirt cam let go, and the controller removed.
void entitySceneControlPinataMateCleanUp(Inst* inst) {
  if (live::liveSessionInstIsUserLocal(0, inst->owner) != 0) {
    meStopMateTune(inst);
  }
  avatar::avatarInst_s* const home = inst->mateHouse;
  if (home != nullptr) {
    *entity::entityAvatarPinataHomeGetMating(home) = 0;
  }
  for (uint32_t index = 0; index < 2; ++index) {
    meCleanUpActor(inst, index);
  }
  meCleanUpFlirtCam(inst, 1, 1);
  scene::sceneControlRemoveInst(&inst->base);
}
DETIP_NATIVE(sub_823EA4E0, entitySceneControlPinataMateCleanUp);

namespace {

// meTickActorEntering(inst, index): an actor walking into the home. Once it stands at the door (state 56) it goes in
// when its body allows (its flag byte 11: the walk state 3, the mating feelings cleared, the home state 75) or fails
// and tries again; a failed one (85) tries again while there is a home, else the romance fails; otherwise the walk
// ticks on.
void meTickActorEntering(Inst* inst, uint32_t index) {
  avatar::avatarInst_s* const actor = SlotActor(inst, index);
  AnimalStrategy* const strategy = AnimalStrategyOf(actor);
  const int32_t state = entity::entityStrategyPinataAnimalGetHomeState(strategy);
  if (state == kHomeStateEntering) {
    if (PinataBodyOf(BodyOf(actor))->flags[11] != 0) {
      inst->walkStates[index] = 3;
      avatar::avatarInst_s* const entered = SlotActor(inst, index);
      if (entered != nullptr) {
        ClearMatingFeeling(BodyOf(entered));
      }
      avatar::avatarInst_s* const home = entity::entityStrategyPinataAnimalGetHome(strategy);
      entity::entityStrategyPinataAnimalSetHomeState(strategy, kHomeStateInside);
      entity::entityStrategyPinataAnimalSetHomeTarget(strategy, home);
      return;
    }
    actor::actorMindInst_s* const mind = MindOf(actor);
    FailHomeWalk(strategy);
    RetryEnter(inst, index, actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_Wait));
    return;
  }
  if (state == kHomeStateFailed) {
    if (inst->mateHouse.get() == nullptr) {
      SetMode(inst, kMateModeFailed);
      return;
    }
    RetryEnter(inst, index, actor::actorMindGoalAdd(MindOf(actor), actor::actorMindGoalId_Wait));
    return;
  }
  entity::entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
}
DETIP_NATIVE(sub_823EBF08, meTickActorEntering);

// meInitEnter(inst, index): an actor sent into the home: the home ignored by its deflection, the home walk reset (a
// garden family helper does not wait), a home target reserved unless it holds a live one, and the walk begun.
void meInitEnter(Inst* inst, uint32_t index) {
  avatar::avatarInst_s* const actor = SlotActor(inst, index);
  AnimalStrategy* const strategy = AnimalStrategyOf(actor);
  entity::entityStrategyPinataAnimalSetHome(strategy, inst->mateHouse);
  avatar::avatarDeflectAddIgnoreAvatar(actor, inst->mateHouse);
  avatar::avatarInst_s* const avatar = ActorStrategyOf(strategy)->actor;
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  scene::sceneMainPinataWorkspace_s* const pinata = app::appSceneGetPinata(avatar->scene);
  entity::entityStrategyPinataAnimalSetHomeTarget(strategy, entity::entityStrategyPinataAnimalGetHome(strategy));
  scene::scenePinataTargetWorkspace_s* const group = scene::scenePinataGetTargetGroups(pinata);
  entity::entityStrategyPinataAnimalResetHomeWalk(strategy);
  *entity::entityBodyPinataAnimalGetHomeWalkSpeed(EntityBodyOf(body)) = 1.0f;
  entity::entityStrategyPinataAnimalSetHomeWalkToFreeSpaceOnExit(strategy, 1);
  if (support::supportPinataTagIsGardenFamilyHelper(avatar->_pinata.tag) != 0) {
    entity::entityStrategyPinataAnimalSetHomeWalkToFreeSpaceOnExit(strategy, 0);
  }
  Ptr<ds::dsHandleUnit_s>* const handle = entity::entityStrategyPinataAnimalGetHomeHandle(strategy);
  ds::dsHandleUnit_s* const held = *handle;
  if (held != nullptr) {
    if (held->object.get() != nullptr) {
      entity::meApproachOrLoiter(strategy);
      return;
    }
    ds::dsHandleUnit_s* unit = held;
    ds::dsHandleCompare(scene::scenePinataTargetGroupsGetHandles(group), &unit);
    *handle = unit;
  }
  ds::dsHandleUnit_s* const target = entity::meGetAndReserveHomeTarget(strategy, entity::entityStrategyPinataAnimalGetHomeTarget(strategy), 1);
  if (target != nullptr) {
    const scene::scenePinataTargetHandle_s local = target;
    scene::scenePinataTargetGroupHandleCopy(group, &local, handle);
  }
  entity::meApproachOrLoiter(strategy);
}
DETIP_NATIVE(sub_823EC030, meInitEnter);

// meHandleAvatarRemoved(inst, avatar): an avatar leaving the scene. When it is the home, the actors still walking are
// told it left; an actor that is it fails its home walk, sets the scene to mode 23 and lets go of its strategy.
void meHandleAvatarRemoved(Inst* inst, avatar::avatarInst_s* removed) {
  avatar::avatarInst_s* actors[2];
  AnimalStrategy* strategies[2];
  for (uint32_t index = 0; index < 2; ++index) {
    actors[index] = SlotActor(inst, index);
    strategies[index] = actors[index] != nullptr ? AnimalStrategyOf(actors[index]) : nullptr;
  }
  if (removed == inst->mateHouse.get()) {
    inst->mateHouse = nullptr;
    inst->interruptReason = 1;
    for (uint32_t index = 0; index < 2; ++index) {
      AnimalStrategy* const strategy = strategies[index];
      if (strategy == nullptr) {
        continue;
      }
      if (entity::entityStrategyPinataAnimalGetHomeState(strategy) == kHomeStateFailed || entity::entityStrategyPinataAnimalHomeAtHomeTickX(strategy) == 0) {
        // Retail quirk: the home was cleared above, so the message names home 0.
        entity::entityAvatarPinataHomeNetSyncSendAnimalLeft(inst->mateHouse, actors[index]);
      }
    }
  }
  for (uint32_t index = 0; index < 2; ++index) {
    if (support::supportPinataStageGetActor(inst->stage, index) != removed) {
      continue;
    }
    support::supportPinataStageSetActor(inst->stage, index, nullptr);
    inst->interruptReason = 0;
    SetMode(inst, kMateModeRemoved);
    if (strategies[index] != nullptr) {
      FailHomeWalk(strategies[index]);
    }
    ReleaseControlledStrategy(StrategyOf(actors[index]));
  }
}
DETIP_NATIVE(sub_823EC3E0, meHandleAvatarRemoved);

// meLeaveMatingFail(inst, actors, strategies): the actors of a failed mating walked out of the home, a step a frame.
// 1 once both are out (or let go), 0 while one is still leaving. The original is called with a fourth argument it
// never reads.
uint32_t meLeaveMatingFail(Inst* inst, avatar::avatarInst_s* const (&actors)[2], AnimalStrategy* const (&strategies)[2]) {
  uint32_t done = 1;
  for (uint32_t index = 0; index < 2; ++index) {
    int32_t* const state = &inst->walkStates[index];
    if (actors[index] == nullptr || inst->hasStartedSomethingElse[index] != 0) {
      continue;
    }
    AnimalStrategy* strategy = strategies[index];
    if (entity::entityStrategyPinataAnimalGetHomeState(strategy) == kHomeStateFailed) {
      *state = 0;
      meCleanUpActor(inst, index);
      continue;
    }
    bool leave = false;
    switch (*state) {
      case 2:
        if (entity::entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) == 0) {
          done = 0;
          continue;
        }
        strategy = strategies[index];
        leave = entity::entityStrategyPinataAnimalGetHomeState(strategy) == kHomeStateEntering;
        break;
      case 3:
        leave = inst->mateHouse.get() != nullptr;
        break;
      case 4:
        if (entity::entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) == 0) {
          done = 0;
        } else {
          *state = 0;
        }
        continue;
      default:
        FailHomeWalk(strategy);
        meCleanUpActor(inst, index);
        continue;
    }
    if (!leave) {
      FailHomeWalk(strategy);
      continue;
    }
    *state = 4;
    avatar::avatarInst_s* const home = inst->mateHouse;
    entity::entityStrategyPinataAnimalSetHome(strategy, home);
    entity::entityStrategyPinataAnimalSetHomeTarget(strategy, home);
    entity::entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateLeave);
    done = 0;
  }
  return done;
}
DETIP_NATIVE(sub_823EC548, meLeaveMatingFail);

// meSetUpFlirtCam(inst, first, second): the fight camera on the two flirting animals, and the garden cursor hijacked
// (or its hijack count raised).
void meSetUpFlirtCam(Inst* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second) {
  inst->flirtCamHandle = ui::uiGameShowFightRemoteCamera(inst, first, second);
  cursor::cursorInst_s* const cursor = GardenCursor(inst);
  if (cursor == nullptr) {
    return;
  }
  HijackCursor(cursor);
  inst->cursorHijacked = 1;
}
DETIP_NATIVE(sub_823EC678, meSetUpFlirtCam);

// meCheckForWalkCam(inst, first, second, viewer): the flirt cam is set up when there is none yet, the player has the
// walk cam stat (9169) and both animals are within 50 of the viewer, and the alerts bar switches: 1 when it would
// not switch, else 0.
uint32_t meCheckForWalkCam(Inst* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, avatar::avatarInst_s* viewer) {
  constexpr float kWalkCamRange = 50.0f;  // 0x820E74EC
  if (viewer == nullptr || static_cast<int32_t>(inst->flirtCamHandle) != -1) {
    return 0;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatWalkCam, player::playerInstGetCurrentPlayer()) == 0) {
    return 0;
  }
  ml::mlVec viewerPos;
  ml::mlVec pos;
  avatar::avatarPosGet(viewer, &viewerPos);
  avatar::avatarPosGet(first, &pos);
  const auto distance = [&] {
    return Distance(viewerPos, pos);
  };
  if (!(distance() < kWalkCamRange)) {
    return 0;
  }
  avatar::avatarPosGet(second, &pos);
  if (!(distance() < kWalkCamRange)) {
    return 0;
  }
  if (support::supportPinataMsg_Send_ProposeAlertsBarSwitch(inst->base.scene, 1, 1) == 0) {
    return 1;
  }
  meSetUpFlirtCam(inst, first, second);
  return 0;
}
DETIP_NATIVE(sub_823ECA88, meCheckForWalkCam);

// meHandleMoveOutOfWay(inst, movers, mates): each mover that was being pushed (its move request's expire timer above
// 0) stops, the request taken as accepted; when the one that asked is the other mate, both mates' goals are cleared and a quick stand goal (36) put in after
// the current one.
void meHandleMoveOutOfWay([[maybe_unused]] Inst* inst, actor::actorStrategyInst_s* const (&movers)[2], avatar::avatarInst_s* const (&mates)[2]) {
  for (int32_t index = 0; index < 2; ++index) {
    AnimalStrategy* const mover = AnimalStrategyOf(movers[index]);
    if (mover == nullptr || !(mover->_moveRequest.expireTimer > 0.0f)) {
      continue;
    }
    mover->_moveRequest.expireTimer = 0.0f;
    mover->_moveRequest.isAccepted = 1;
    avatar::avatarInst_s* const pusher = mover->_moveRequest.sender;
    if (pusher == nullptr || pusher != mates[(index + 1) % 2]) {
      continue;
    }
    for (uint32_t mate = 0; mate < 2; ++mate) {
      avatar::avatarInst_s* const avatar = mates[mate];
      if (avatar == nullptr) {
        continue;
      }
      actor::actorMindInst_s* const mind = MindOf(avatar);
      actor::actorMindGoalListClear(mind);
      auto* const goal = static_cast<actor::actorMindGoal_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(actor::actorMindGoal_GetStandingQuick_s))));
      // Retail quirk: a failed allocation links goal 0 in all the same; natively nothing is linked.
      if (goal == nullptr) {
        continue;
      }
      goal->id = actor::actorMindGoalId_GetStandingQuick;
      goal->link.prevPtr = nullptr;
      goal->link.nextPtr = nullptr;
      InsertGoalAfterCurrent(mind, goal);
    }
    return;
  }
}
DETIP_NATIVE(sub_823ECC68, meHandleMoveOutOfWay);

// The tick's locals: per actor its body, mind, strategy and avatar, and MoveTickX's result word.
struct TickLocals {
  uint32_t arrived = 0;
  actor::actorBodyInst_s* bodies[2] = {};
  actor::actorMindInst_s* minds[2] = {};
  actor::actorStrategyInst_s* strategies[2] = {};
  avatar::avatarInst_s* actors[2] = {};
};

constexpr const char* kTransitionFlirt = "supportPinataActorStateTransition_Flirt";            // 0x820D6FC8
constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";  // 0x820D6B48

// sceneTimerCountDown on one of the controller's timers: true when it ran out.
bool CountDown(Inst* inst, float* timer) {
  return scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), timer) != 0;
}

// The animal of a body has finished its anim (the body flag byte 6's 0x04).
bool AnimDone(const actor::actorBodyInst_s* body) {
  return (body->_flag.bitArray.base[6] & 4u) != 0;
}

bool BothAnimsDone(const TickLocals& locals) {
  return AnimDone(locals.bodies[0]) && AnimDone(locals.bodies[1]);
}

// Mode 10, the walk into the home: unless the walk cam came up, each actor still walking (1) checks it reached the
// home's door (or was stopped) and goes in, one entering (2) ticks on, the others stay at home. An actor that missed
// the door fails its walk and tries for the entrance again, or the romance fails (9). Then the romance fails when the
// home is gone (removed, 23, unless both were still walking), and moves on to 16 once both are inside (3).
void TickWalkIn(Inst* inst, TickLocals& locals) {
  constexpr int32_t kStateWalking = 1;
  constexpr int32_t kStateEntering = 2;
  constexpr int32_t kStateInside = 3;
  if (meCheckForWalkCam(inst, locals.actors[0], locals.actors[1], inst->mateHouse) == 0) {
    for (uint32_t index = 0; index < 2; ++index) {
      AnimalStrategy* const strategy = AnimalStrategyOf(locals.strategies[index]);
      if (inst->mateHouse.get() == nullptr && entity::entityStrategyPinataAnimalGetHomeState(strategy) == kHomeStateFailed) {
        continue;
      }
      int32_t* const state = &inst->walkStates[index];
      const int32_t walk = *state;
      if (walk == kStateEntering) {
        meTickActorEntering(inst, index);
        continue;
      }
      if (walk != kStateWalking) {
        entity::entityStrategyPinataAnimalHomeAtHomeTickX(strategy);
        continue;
      }
      avatar::avatarInst_s* const actor = locals.actors[index];
      if (entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(actor), &locals.arrived) == 0) {
        continue;
      }
      ds::dsHandleUnit_s* const target = *entity::entityStrategyPinataAnimalGetHomeHandle(strategy);
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const ml::mlVec* const door = target != nullptr ? &static_cast<const scene::scenePinataTarget_s*>(target->object.get())->pos : nullptr;
      actor::actorMindInst_s* const mind = locals.minds[index];
      bool missed = false;
      if (MindHasGoals(mind)) {
        actor::actorMindGoalListClear(mind);
        locals.arrived = 1;
      } else if (locals.arrived == 0) {
        if (door == nullptr) {
          missed = true;
        } else {
          actor::actorBodyInst_s* const body = locals.bodies[index];
          const float reach = body->actor->scale.z * body->radius * kEntranceReach;
          const float distance = Distance(pos, *door);
          missed = !(distance < reach);
        }
      }
      if (missed) {
        FailHomeWalk(strategy);
        if (entity::entityStrategyPinataAnimalHomeMoveToEntrance(strategy, inst->mateHouse, 1, 0, kEntranceReach) != 0) {
          auto* const goal = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAddToHead(locals.minds[index], actor::actorMindGoalId_Wait));
          goal->extra.timeMin = kRetryMin;
          goal->extra.timeMax = kRetryMax;
        } else {
          SetMode(inst, kMateModeFailed);
        }
        break;
      }
      if (inst->walkStates[0] == kStateWalking && inst->walkStates[1] == kStateWalking && *entity::entityAvatarPinataHomeGetMating(inst->mateHouse) != 0) {
        SetMode(inst, kMateModeFailed);
        continue;
      }
      *entity::entityAvatarPinataHomeGetMating(inst->mateHouse) = 1;
      *state = kStateEntering;
      meInitEnter(inst, index);
    }
  }
  const int32_t first = inst->walkStates[0];
  if (inst->mateHouse.get() == nullptr) {
    if (first == kStateWalking && inst->walkStates[1] == kStateWalking) {
      SetMode(inst, kMateModeFailed);
      return;
    }
    inst->interruptReason = 1;
    SetMode(inst, kMateModeRemoved);
    return;
  }
  if (first == kStateInside && inst->walkStates[1] == kStateInside) {
    SetMode(inst, kMateModeAlert);
  }
}

// One actor leaving the home (walk state 4): 5 once at the door, the romance failing (19) when its walk failed,
// else the walk ticks on.
void TickLeaving(Inst* inst, uint32_t index, int32_t* state) {
  AnimalStrategy* const strategy = AnimalStrategyOf(SlotActor(inst, index));
  const int32_t home = entity::entityStrategyPinataAnimalGetHomeState(strategy);
  if (home == kHomeStateEntering) {
    *state = 5;
  } else if (home == kHomeStateFailed) {
    SetMode(inst, kMateModeRestored);
  } else {
    entity::entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
  }
}

// Mode 17, the actors coming out after the romance: one leaving (4) walks out; one out (5) moves others out of the
// way and waits for its goals to finish (6). Once both are done, unless the mode moved on to 18 or later, the garden's
// cut scene list decides: none playing and the romance's cut scene among the queued ones goes to 18, else 22.
void TickComeOut(Inst* inst, const TickLocals& locals, bool moveOutOfWay) {
  bool done = true;
  for (uint32_t index = 0; index < 2; ++index) {
    int32_t* const state = &inst->walkStates[index];
    const int32_t walk = *state;
    if (walk == 4) {
      TickLeaving(inst, index, state);
      done = false;
    } else if (walk == 5) {
      if (moveOutOfWay) {
        meHandleMoveOutOfWay(inst, locals.strategies, locals.actors);
      }
      if (MindHasGoals(locals.minds[index])) {
        done = false;
      } else {
        *state = 6;
      }
    }
  }
  if (!done) {
    return;
  }
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  const int32_t mode = static_cast<int32_t>(inst->mode);
  if (mode >= 18 && mode <= 23) {
    return;
  }
  // The stork's egg for this romance: while he is delivering it, or waits to show an alert, the pair waits. Delivered
  // (among the eggs waiting to hatch) it is mode 18, otherwise mode 22.
  const entitySceneControlPinataStorkInst_s* const stork = *garden::gardenMainGetStorkController(garden);
  const int32_t delivery = inst->eggDeliveryRef;
  const entitySceneControlPinataStorkDelivery_s* const current = stork->currentlyDelivering;
  if (current != nullptr && current->deliveryRef == delivery) {
    return;
  }
  if (stork->alertHandle != 0xFFFFFFFFu) {
    return;
  }
  for (const ds::dsLinkedListNode_s* node = stork->successfulDeliveries.nextPtr; node != nullptr; node = node->nextPtr) {
    if (reinterpret_cast<const entitySceneControlPinataStorkDelivery_s*>(node)->deliveryRef == delivery) {
      SetMode(inst, 18);
      return;
    }
  }
  SetMode(inst, 22);
}

// Mode 20, the failed romance's disappointment: one leaving (4) walks out as in mode 17; one with no goals left gets a
// stand goal (35) after its current one and the disappointed transition. Once no actor is leaving, mode 19.
void TickDisappoint(Inst* inst, const TickLocals& locals) {
  bool done = true;
  for (uint32_t index = 0; index < 2; ++index) {
    int32_t* const state = &inst->walkStates[index];
    if (*state == 4) {
      TickLeaving(inst, index, state);
      done = false;
      continue;
    }
    actor::actorMindInst_s* const mind = locals.minds[index];
    if (MindHasGoals(mind)) {
      continue;
    }
    InsertGoalAfterCurrent(mind, actor::meAllocateAndInitialiseGoal(actor::actorMindGoalId_GetStanding));
    AddTransition(mind, kTransitionDisappoint);
  }
  if (done) {
    SetMode(inst, kMateModeRestored);
  }
}

// meInstTick(inst): the romance's step. The clock steps on and the net sync ticks; in mode 10 the trouble alert timer
// has character 383 say its trouble line (here or on the romance's box) and the give up timer fails the romance when
// both are still walking. The interrupts are handled, then the mode runs:
//   0 the flirt cam once the alerts bar switches, then 1; 1 and 2 wait for the anims, then 3
//   3 and 8 the flirt transitions when their timers run out (in 8 the second actor's feeling 11 too), then 13 or 9
//     once both anims are done
//   4 the stage built (5) or not (19); 5 both walk to the stage, then 13; 6 both minds idle, then 5
//   7 both anims done, then 19; 9 starts the walk in (10); 10 the walk in (TickWalkIn)
//   11 both walk while the cuddle timer runs down by the step, then 12
//   13 the mini game once one may launch, or at once for a remote box (14); 15 goes to 16
//   16 the alert viewed, then 17 (the romance removed without a home)
//   17 the actors come out (TickComeOut); 18 they let go once idle, and the controller cleans up
//   19 and 23 the actors leave the failed mating, then the controller cleans up (23 at once without a home)
//   20 the disappointment (TickDisappoint); 22 cleans up once both minds are idle
void meInstTick(Inst* inst) {
  TickLocals locals;
  for (uint32_t index = 0; index < 2; ++index) {
    avatar::avatarInst_s* const actor = SlotActor(inst, index);
    locals.actors[index] = actor;
    if (actor != nullptr) {
      locals.bodies[index] = BodyOf(actor);
      locals.minds[index] = MindOf(actor);
      locals.strategies[index] = StrategyOf(actor);
    }
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
  avatar::avatarInst_s* const first = locals.actors[0];
  if (inst->mode == kMateModeWalkIn) {
    if (CountDown(inst, &inst->alertTime)) {
      constexpr uint32_t kCharacterTrouble = 383;
      constexpr uint32_t kLineTrouble = 118;
      const uint32_t key = inst->owner;
      if (live::liveSessionInstIsUserLocal(0, key) != 0) {
        game::gameEventSendCharacterFromTable(kCharacterTrouble, kLineTrouble, first, nullptr, nullptr, 1);
      } else {
        entityAvatarSceneControlPinataMateNetSyncSendLaunchTroubleAlert(key, SlotActor(inst, 0));
      }
    }
    if (CountDown(inst, &inst->timeOutTime) && inst->walkStates[0] == 1 && inst->walkStates[1] == 1) {
      SetMode(inst, kMateModeRestored);
    }
  }
  bool moveOutOfWay = false;
  for (uint32_t index = 0; index < 2; ++index) {
    actor::actorStrategyInst_s* const strategy = locals.strategies[index];
    if (strategy != nullptr && (entity::entityStrategyPinataAnimalGetUnhandledInterrupts(AnimalStrategyOf(strategy))[0] & kInterruptMoveOutOfWay) != 0) {
      moveOutOfWay = true;
    }
  }
  meHandleInterrupts(inst);
  switch (inst->mode) {
    case kMateModeFlirtCam:
      if (support::supportPinataMsg_Send_ProposeAlertsBarSwitch(inst->base.scene, 1, 1) != 0) {
        meSetUpFlirtCam(inst, first, locals.actors[1]);
        SetMode(inst, 1);
      }
      break;
    case 1:
      if (AnimDone(locals.bodies[0])) {
        SetMode(inst, 2);
      }
      break;
    case 2:
      if (BothAnimsDone(locals)) {
        SetMode(inst, 3);
      }
      break;
    case 3:
    case 8: {
      const bool second = inst->mode == 8;
      float* const timer = second ? &inst->flirtDelayTimer : &inst->preFlirtDelayTimer;
      if (CountDown(inst, timer)) {
        AddTransition(locals.minds[second ? 1 : 0], kTransitionFlirt);
        if (second) {
          entity::entityBodyPinataAnimalInst_s* const body = EntityBodyOf(BodyOf(SlotActor(inst, 1)));
          entity::entityBodyPinataAnimalFeelingsSet(body, entity::entityBodyGetFeelings(body), 11, 0.0f, nullptr);  // the scene (r7) is null
        }
      }
      if (!(*timer > 0.0f) && BothAnimsDone(locals)) {
        SetMode(inst, second ? 9 : 13);
      }
      break;
    }
    case 4:
      SetMode(inst, support::supportPinataStageTickBuild(inst->stage) != 0 ? 5 : kMateModeRestored);
      break;
    case 5: {
      const int32_t firstArrived = entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(SlotActor(inst, 0)), &locals.arrived);
      const int32_t secondArrived = entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(SlotActor(inst, 1)), &locals.arrived);
      if (firstArrived != 0 && secondArrived != 0) {
        SetMode(inst, 13);
      }
      break;
    }
    case 6:
      if (!MindHasGoals(MindOf(SlotActor(inst, 0))) && !MindHasGoals(MindOf(SlotActor(inst, 1)))) {
        SetMode(inst, 5);
      }
      break;
    case 7:
      if (BothAnimsDone(locals)) {
        SetMode(inst, kMateModeRestored);
      }
      break;
    case 9:
      SetMode(inst, kMateModeWalkIn);
      break;
    case kMateModeWalkIn:
      TickWalkIn(inst, locals);
      break;
    case 11: {
      entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(first), &locals.arrived);
      entity::entityStrategyPinataAnimalMoveTickX(AnimalStrategyOf(locals.actors[1]), &locals.arrived);
      const float step = SceneStep(inst->base.scene);
      const float left = inst->waitTimer - step;
      inst->waitTimer = left;
      if (!(left > 0.0f)) {
        SetMode(inst, 12);
      }
      break;
    }
    case 13:
      if (support::supportPinataSceneCanLaunchMinigame() != 0 || live::liveSessionInstIsUserLocal(0, inst->owner) == 0) {
        SetMode(inst, kMateModeMinigame);
      }
      break;
    case 15:
      SetMode(inst, kMateModeAlert);
      break;
    case kMateModeAlert: {
      if (inst->mateHouse.get() == nullptr) {
        inst->interruptReason = 1;
        SetMode(inst, kMateModeRemoved);
        break;
      }
      const uint32_t alert = inst->alertHandle;
      if (static_cast<int32_t>(alert) == -1) {
        SetMode(inst, kMateModeComeOut);
      } else if (ui::uiGameAlertCheckViewed(alert) != 0) {
        inst->alertHandle = 0xFFFFFFFFu;
        SetMode(inst, kMateModeComeOut);
      }
      break;
    }
    case kMateModeComeOut:
      TickComeOut(inst, locals, moveOutOfWay);
      break;
    case 18:
      if (moveOutOfWay) {
        meHandleMoveOutOfWay(inst, locals.strategies, locals.actors);
      }
      for (uint32_t index = 0; index < 2; ++index) {
        actor::actorMindInst_s* const mind = locals.minds[index];
        if (mind != nullptr && !MindHasGoals(mind)) {
          meCleanUpActor(inst, index);
        }
      }
      if (inst->hasStartedSomethingElse[0] != 0 && inst->hasStartedSomethingElse[1] != 0) {
        entitySceneControlPinataMateCleanUp(inst);
      }
      break;
    case kMateModeRestored:
    case kMateModeRemoved: {
      const bool leaving = inst->mode == kMateModeRestored;
      if (!leaving && inst->mateHouse.get() == nullptr) {
        entitySceneControlPinataMateCleanUp(inst);
        break;
      }
      AnimalStrategy* const strategies[2] = {AnimalStrategyOf(locals.strategies[0]), AnimalStrategyOf(locals.strategies[1])};
      if (meLeaveMatingFail(inst, locals.actors, strategies) == 0) {
        break;
      }
      avatar::avatarInst_s* const home = inst->mateHouse;
      if (home != nullptr) {
        *entity::entityAvatarPinataHomeGetMating(home) = 0;
      }
      entitySceneControlPinataMateCleanUp(inst);
      break;
    }
    case 20:
      TickDisappoint(inst, locals);
      break;
    case 22:
      if (!MindHasGoals(locals.minds[0]) && !MindHasGoals(locals.minds[1])) {
        entitySceneControlPinataMateCleanUp(inst);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823E9818, meInstTick);

// A word a read stream sets to -1 (set up again after the load); any other stream stores it back as it is.
void ResetOnRead(const serialise::serialiseStream_s* stream, int32_t* field) {
  *field = stream->streamType == serialise::kStreamRead ? -1 : *field;
}

// The stage the controller points to, which a read makes again (cleared, the support module's size): a read stream
// (or its stub) finds the stage's node and, when there is one, makes the stage and reads it in; any other stream
// writes the stage, when there is one.
void SerialiseStage(serialise::serialiseStream_s* stream, Inst* inst) {
  constexpr uint32_t kNodeStage = 0xFFFFB407u;  // the stage's node type, -19449 as the original loads it
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeStage, "stage", 1);
    if (node == nullptr) {
      return;
    }
    auto* const stage = static_cast<support::supportPinataStage_s*>(gl::glMemAllocCleared(support::supportPinataStageGetSize()));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, stage, "stage", kNodeStage);
    inst->stage = stage;
    support::supportPinataStage_Serialise(stream, stage);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  support::supportPinataStage_s* const stage = inst->stage;
  if (stage == nullptr) {
    return;
  }
  serialise::serialiseStreamWriteBeginStructureX(stream, stage, "stage", kNodeStage, 1);
  support::supportPinataStage_Serialise(stream, stage);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// entitySceneControlPinataMateInst_Serialise(stream, inst): the inst (336 bytes on the guest): the stage (a read stream
// makes it again), the two words a read resets to -1, then the actors' zedLocators, walkStates and
// hasStartedSomethingElse (each pair as a loop), the timers, mode, homeTag, speciesTag, disappointId, exclusion, the
// flirt delays, houseBusyList, mateHouse, waitTimer, mateLeaveTimer, eggDeliveryRef, the alert and flirt cam handles,
// owner, interruptReason, cursorHijacked, mateTunePlaying, the _wildcard structure and the empty _mmg one. The
// original inlines most writes; the node layout is the same as the calls here make.
int32_t entitySceneControlPinataMateInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeStructure = 19;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  SerialiseStage(stream, inst);
  ResetOnRead(stream, &inst->unknown_A4);
  ResetOnRead(stream, &inst->unknown_A8);
  stream->isSerialisingLoop = 1;
  for (Ptr<void>& locator : inst->zedLocator) {
    RWPointer(stream, &locator, "zedLocator");
  }
  stream->isSerialisingLoop = 1;
  for (int32_t& walk : inst->walkStates) {
    RWIntLeaveSuccess(stream, &walk, "walkStates");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t& started : inst->hasStartedSomethingElse) {
    RWBool(stream, &started, "hasStartedSomethingElse");
  }
  stream->isSerialisingLoop = 0;
  RWFloat(stream, &inst->timeOutTime, "timeOutTime");
  RWFloat(stream, &inst->alertTime, "alertTime");
  RWFloat(stream, &inst->postMateWaitTime, "postMateWaitTime");
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWTagLeaveSuccess(stream, &inst->homeTag, "homeTag");
  RWTagLeaveSuccess(stream, &inst->speciesTag, "speciesTag");
  RWInt(stream, &inst->disappointId, "disappointId");
  RWBool(stream, &inst->exclusion, "exclusion");
  RWFloat(stream, &inst->preFlirtDelayTimer, "preFlirtDelayTimer");
  RWFloat(stream, &inst->flirtDelayTimer, "flirtDelayTimer");
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &inst->houseBusyList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "houseBusyList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &inst->houseBusyList, block)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block), "listItem");
  }
  RWPointer(stream, &inst->mateHouse, "mateHouse");
  RWFloat(stream, &inst->waitTimer, "waitTimer");
  RWFloat(stream, &inst->mateLeaveTimer, "mateLeaveTimer");
  RWInt(stream, &inst->eggDeliveryRef, "eggDeliveryRef");
  serialiseStreamRW_XuiHandleX(stream, &inst->alertHandle, "alertHandle");
  serialiseStreamRW_XuiHandleX(stream, &inst->flirtCamHandle, "flirtCamHandle");
  RWByte(stream, &inst->owner, "owner");
  RWByte(stream, &inst->interruptReason, "interruptReason");
  RWBool(stream, &inst->cursorHijacked, "cursorHijacked");
  RWBool(stream, &inst->mateTunePlaying, "mateTunePlaying");
  entitySceneControlPinataMateWildcard_s* const wildcard = &inst->_wildcard;
  SerialiseSubStructure(stream, wildcard, "_wildcard", kNodeStructure, 0, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataMateWildcard_s));
    RWBool(stream, &wildcard->isOpportunityFromMinigame, "isOpportunityFromMinigame");
    RWFloat(stream, &wildcard->probabilityOpportunityFromMinigame, "probabilityOpportunityFromMinigame");
    RWFloat(stream, &wildcard->probabilityBothParentsWildcards, "probabilityBothParentsWildcards");
    RWInt(stream, &wildcard->ownersFixedWildcardId, "ownersFixedWildcardId");
  });
  SerialiseSubStructure(stream, &inst->_mmg, "_mmg", kNodeStructure, 0, [&] { serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataMateMmg_s)); });
  return 1;
}
DETIP_NATIVE(sub_823ECD78, entitySceneControlPinataMateInst_Serialise);

// The mate controller's getter handed to the class table and its serialiser to the serialise tree's node types
// (native only).
void entitySceneControlPinataMateInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataMate, entitySceneControlPinataMateClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataMate), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataMateInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The mating scene control's parameters an animal's Mate strategy fills before making it (written inline by
// entityStrategyPinataAnimalMate, 824B45F8): the animal (+256), its mate (+260) and the flag the strategy was given
// (+264). Native only.
void entitySceneControlPinataMateParamsSet(obj::objParams_s* params, avatar::avatarInst_s* animal, avatar::avatarInst_s* mate, uint8_t flag) {
  auto* const mating = reinterpret_cast<scenecontrol::entitySceneControlPinataMateParams_s*>(params);
  mating->actors[0] = animal;
  mating->actors[1] = mate;
  mating->owner = flag;
}

}  // namespace detip::native::entity

namespace detip::native::support {

// A mating controller's actor (0 or 1): its stage's side (the controller's +160, then +0 or +36), which the mate mini
// game reads inline. Native only.
avatar::avatarInst_s* supportPinataSceneMateControllerGetActor(const scene::sceneControlObjInst_s* controller, uint32_t which) {
  const auto* const mating = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataMateInst_s*>(controller);
  return mating->stage.get() != nullptr ? supportPinataStageGetActor(mating->stage, which) : nullptr;
}

}  // namespace detip::native::support
