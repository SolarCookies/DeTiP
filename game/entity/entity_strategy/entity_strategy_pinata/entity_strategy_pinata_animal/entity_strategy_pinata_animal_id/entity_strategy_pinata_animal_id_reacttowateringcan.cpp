// entity_strategy_pinata_animal_id_reacttowateringcan, native: the strategy where an animal reacts to being watered
// with the watering can (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_reacttowateringcan.cpp).
// It holds the waterer's cursor while it reacts, stands, and for the story animals talks to the player about it;
// Dedos takes the can away after enough waterings.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/garden/garden_types.h"
#include "game/pinataactor/pinataactor_netsync_create.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The pinata body's flag bytes this strategy reads (pinataactorBodyInst_s.flags, by their guest offset less 1040).
constexpr uint32_t kFlagDoctorBusy = 13;  // +1053 of the doctor's body
constexpr uint32_t kFlagReacting = 25;    // +1065 cleared once the reaction is done
constexpr uint32_t kFlagInGarden = 99;    // +1139

constexpr uint32_t kTagClassAnimal = 2;
constexpr uint32_t kMsgGoalDone = 11;  // its action's kind: the goal that ended
constexpr uint16_t kGoalIdConfiscate = 71;
constexpr uint32_t kToolKind = 1;      // the watering can
constexpr float kConfiscateTime = 30.0f;  // 0x820E74F4
constexpr uint32_t kMinigameSlotBase = 7;

constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateInTo = 90;
constexpr int32_t kSubStateReacting = 119;
constexpr int32_t kSubStateTookTool = 136;
constexpr int32_t kSubStateTalking = 137;
constexpr int32_t kSubStateWaitForTalk = 157;

constexpr int32_t kTagDedos = 383;  // the first of the story tags; 384, 388, 394 and 401 react their own way
constexpr int32_t kTagStory384 = 384;
constexpr int32_t kTagTinker = 388;
constexpr int32_t kTagDoctor = 394;
constexpr int32_t kTagLast = 401;

constexpr uint32_t kAbilityCanBeWatered = 27;
constexpr uint32_t kAbilityCanBeDirected = 29;

// Dedos' speech lines (his scene control's, the garden's +19396).
const scenecontrol::entitySceneControlPinataDedosSpeech_s& DedosSpeech(garden::gardenMain_s* garden) {
  return reinterpret_cast<const scenecontrol::entitySceneControlPinataDedosInst_s*>(garden->dedos.get())->speech;
}

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The session key of the player who watered the animal (kept in the actor's talk to player data).
uint8_t WatererKey(avatar::avatarInst_s* actor) {
  return pinataactor::PinataActorOf(actor)->talkToPlayerData.sessionKey;
}

garden::gardenMain_s* GardenOf(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
}

// The waterer's cursor, null when it has none.
cursor::cursorInst_s* WatererCursor(avatar::avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  cursor::cursorMain_s* cursors = scene != nullptr ? scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)) : nullptr;
  return cursor::cursorMainGetCursor(cursors, WatererKey(actor));
}

bool WatererIsLocal(avatar::avatarInst_s* actor) {
  return live::liveSessionInstIsUserLocal(0, WatererKey(actor)) != 0;
}

// The waterer's key as a counter index: the signed byte, 0 when negative.
int32_t PlayerIndex(avatar::avatarInst_s* actor) {
  const int32_t index = static_cast<int8_t>(WatererKey(actor));
  return std::max(index, 0);
}

int32_t& WaterCount(entityStrategyPinataAnimalInst_s* strategy, int32_t index) {
  return strategy->_reactToWateringCan.numberOfTimes[index];
}

void AbilityModify(avatar::avatarInst_s* actor, uint32_t ability, uint32_t value) {
  support::supportPinataMsg_Send_AbilityModify(actor, ability, value);
}

// The pinata juice's interaction flag set (off while the animal reacts) and sent when this box may.
void SetJuiceInteraction(avatar::avatarInst_s* actor, uint32_t possible) {
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice == nullptr) {
    return;
  }
  pinataactor::netsynccreate::SetInteractionPossible(juice, possible);
}

// The bit of the animal's minigame slot in the saving's busy word (the table at 0x82BA6CB8 holds 1 << slot).
uint32_t SlotBit(avatar::avatarInst_s* actor) {
  return 1u << support::supportPinataSceneGetMinigameSlot(actor, kMinigameSlotBase);
}

}  // namespace

// entityStrategyPinataAnimalIdReactToWateringCanCanDo(strategy): 1 for an animal (tag class 2), else 0.
float entityStrategyPinataAnimalIdReactToWateringCanCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tagClass == kTagClassAnimal ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824894F0, entityStrategyPinataAnimalIdReactToWateringCanCanDo);

// entityStrategyPinataAnimalIdReactToWateringCanMessage(strategy, msg): when the confiscate goal ends, the player's
// watering can is taken for 30 seconds (and the other boxes told), and the strategy notes it.
void entityStrategyPinataAnimalIdReactToWateringCanMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  auto* action = reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg);
  if (msg->id != kMsgGoalDone || action->action->kind != kGoalIdConfiscate) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetFromKey(WatererKey(Actor(strategy)));
  if (player != nullptr) {
    player::playerToolSetConfiscated(player, kToolKind, kConfiscateTime);
    player::playerNetSyncSendToolConfiscated(player, kToolKind, 0);
  }
  strategy->_reactToWateringCan.propTaken = 1;
}
DETIP_NATIVE(sub_82489BD0, entityStrategyPinataAnimalIdReactToWateringCanMessage);

// entityStrategyPinataAnimalIdReactToWateringCanInit(strategy): the animal's minigame slot is marked busy; an animal
// that already talked finishes the talk, any other reacts (sub state 90) and holds the waterer's cursor on itself (a
// local one moved to the animal unless it ignores that, a remote one told). The juice's interaction is off meanwhile.
void entityStrategyPinataAnimalIdReactToWateringCanInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_reactToWateringCan.alertHandle = 0xFFFFFFFFu;
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t bit = SlotBit(actor);
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  saving->saveBusy = static_cast<int32_t>(static_cast<uint32_t>(saving->saveBusy) | bit);
  if (strategy->_reactToWateringCan.hasSpoken != 0) {
    entityStrategyPinataAnimalIdReactToWateringCan_meOnTalkToPlayerCompleted(strategy);
  } else {
    cursor::cursorInst_s* cursor = WatererCursor(actor);
    entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateInTo);
    if (cursor != nullptr) {
      if (WatererIsLocal(actor)) {
        if (cursor::cursorInstGetIgnoreType(cursor) == 0) {
          ml::mlVec pos;
          avatar::avatarPosGet(actor, &pos);
          cursor::cursorInstSetPosAndRot(cursor, &pos, 0, 0);
        }
        if (*cursor::cursorInstGetHeldByWateredAnimal(cursor) == 0) {
          const uint32_t count = *cursor::cursorInstGetAnimalLockCount(cursor);
          *cursor::cursorInstGetHeldByWateredAnimal(cursor) = 1;
          *cursor::cursorInstGetAnimalLockCount(cursor) = count + 1;
        }
      } else {
        cursor::cursorNetSyncSendCursorLocks(cursor, 1, actor);
      }
    }
  }
  strategy->_reactToWateringCan.shouldReleaseCursorLocks = 1;
  SetJuiceInteraction(actor, 0);
}
DETIP_NATIVE(sub_82489518, entityStrategyPinataAnimalIdReactToWateringCanInit);

// entityStrategyPinataAnimalIdReactToWateringCanRelease(strategy): the slot is free again, the waterer's cursor let go
// (a remote one told) and the juice's interaction possible again.
void entityStrategyPinataAnimalIdReactToWateringCanRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t bit = SlotBit(actor);
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  saving->saveBusy = static_cast<int32_t>(static_cast<uint32_t>(saving->saveBusy) & ~bit);
  if (strategy->_reactToWateringCan.shouldReleaseCursorLocks != 0) {
    cursor::cursorInst_s* cursor = WatererCursor(Actor(strategy));
    if (cursor != nullptr) {
      if (WatererIsLocal(actor)) {
        if (*cursor::cursorInstGetHeldByWateredAnimal(cursor) != 0) {
          const uint32_t count = *cursor::cursorInstGetAnimalLockCount(cursor);
          *cursor::cursorInstGetHeldByWateredAnimal(cursor) = 0;
          *cursor::cursorInstGetAnimalLockCount(cursor) = count - 1;
        }
      } else {
        cursor::cursorNetSyncSendCursorLocks(cursor, 0, nullptr);
      }
    }
  }
  SetJuiceInteraction(actor, 1);
}
DETIP_NATIVE(sub_82489688, entityStrategyPinataAnimalIdReactToWateringCanRelease);

// entityStrategyPinataAnimalIdReactToWateringCanTick(strategy): by sub state, once the mind's goals ran out: the in to
// goes on to reacting; reacting talks to the player when it needs to (waiting for the talk when the waterer is local)
// or is done; the wait talks unless the player is busy (3 to 5); talking is done when the talk ended, taking the tool
// when the can was confiscated; done hands over to what the tag does next, the selector for an ordinary animal.
void entityStrategyPinataAnimalIdReactToWateringCanTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kSubStateDone: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      strategy->_reactToWateringCan.hasSpoken = 0;
      AbilityModify(actor, kAbilityCanBeWatered, 1);
      AbilityModify(actor, kAbilityCanBeDirected, 1);
      const int32_t tag = actor->_pinata.tag;
      if (tag == kTagTinker) {
        scene::sceneControlObjInst_s* tinker = garden::gardenMainGetTinkerSceneControl(GardenOf(actor));
        if (scenecontrol::entitySceneControlPinataTinkerGetTarget(tinker) == nullptr && scenecontrol::entitySceneControlPinataTinkerGetQueued(tinker) == 0) {
          scenecontrol::entitySceneControlPinataTinker_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker), 5);
        } else {
          scenecontrol::entitySceneControlPinataTinker_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker), Flags(ActorBody(scenecontrol::entitySceneControlPinataTinkerGetActor(tinker)))[kFlagInGarden] != 0 ? 4 : 3);
        }
      } else if (tag == kTagDoctor) {
        scene::sceneControlObjInst_s* doctor = garden::gardenMainGetDoctorController(GardenOf(actor));
        if (scenecontrol::entitySceneControlPinataDoctorGetPatient(doctor) == nullptr && scenecontrol::entitySceneControlPinataDoctorGetQueueIsEmpty(doctor) != 0) {
          scenecontrol::entitySceneControlPinataDoctor_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataDoctorInst_s*>(doctor), 5);
        } else {
          scenecontrol::entitySceneControlPinataDoctor_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataDoctorInst_s*>(doctor), Flags(ActorBody(scenecontrol::entitySceneControlPinataDoctorGetActor(doctor)))[kFlagDoctorBusy] != 0 ? 4 : 3);
        }
      } else {
        DoSomething(strategy);
      }
      return;
    }
    case kSubStateInTo:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateReacting);
      }
      return;
    case kSubStateReacting:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (entityStrategyPinataAnimalIdReactToWateringCan_meNeedToTalkToPlayer(strategy) == 0) {
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateDone);
      } else if (WatererIsLocal(actor)) {
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateWaitForTalk);
      } else {
        entityStrategyPinataAnimalIdReactToWateringCan_meOnTalkToPlayerCompleted(strategy);
      }
      return;
    case kSubStateTookTool:
      if (strategy->_reactToWateringCan.propTaken != 0) {
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateTalking:
      if (support::supportPinataActorTalkToPlayerIsWaitingToTalk(actor) == 0 && support::supportPinataActorTalkToPlayerIsTalking(actor) == 0) {
        strategy->_reactToWateringCan.shouldReleaseCursorLocks = 1;
        strategy->_reactToWateringCan.hasSpoken = 0;
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateWaitForTalk: {
      const int32_t activity = support::supportPinataMsg_Send_QueryPlayerActivity();
      if (activity < 3 || activity > 5) {
        entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, kSubStateTalking);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824897B8, entityStrategyPinataAnimalIdReactToWateringCanTick);

// entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, subState): done (43) and took the tool (136,
// clearing the confiscation) end the body's reacting and forget any counter that reached 5; in to (90), reacting
// (119) and talking (137, the cursor no longer held) set up the goals of the animal's tag.
void entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kSubStateInTo:
      entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateInTo(strategy);
      return;
    case kSubStateReacting:
      entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateReacting(strategy);
      return;
    case kSubStateTalking:
      strategy->_reactToWateringCan.shouldReleaseCursorLocks = 0;
      entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateTalking(strategy);
      return;
    case kSubStateTookTool:
      strategy->_reactToWateringCan.propTaken = 0;
      [[fallthrough]];
    case kSubStateDone:
      Flags(body)[kFlagReacting] = 0;
      for (int32_t& count : strategy->_reactToWateringCan.numberOfTimes) {
        if (count >= 5) {
          count = 0;
        }
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82489C68, entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState);

// meTagSpecificSetSubStateInTo(strategy): the animal stands quickly (the tinker dances first, then stands) and can no
// longer be watered or directed.
void entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateInTo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  if (tag == kTagTinker) {
    AddTransitionThenStand(mind, kTransitionDance);
  }
  AbilityModify(actor, kAbilityCanBeWatered, 0);
  AbilityModify(actor, kAbilityCanBeDirected, 0);
}
DETIP_NATIVE(sub_82489E68, entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateInTo);

// meTagSpecificSetSubStateReacting(strategy): Dedos counts the watering; before the fourth he turns to the camera and
// wags his finger, and then stands.
void entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateReacting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t index = PlayerIndex(actor);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  if (actor->_pinata.tag != kTagDedos) {
    return;
  }
  int32_t& counter = WaterCount(strategy, index);
  const int32_t count = counter + 1;
  counter = count;
  if (count < 4) {
    ml::mlVec camera;
    cam::camMainGetPos(&camera);
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
    AddTransitionGoal(mind, kTransitionWagFinger);
  }
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_82489F50, entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateReacting);

// meTagSpecificSetSubStateTalking(strategy): the waterer's cursor targets the animal, which starts its talk to the
// player: Dedos says his phrase for the fourth or the fifth watering (none before), tag 384 talk 18, the tinker, the
// doctor and tag 401 talk 98.
void entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateTalking(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  cursor::cursorInst_s* cursor = WatererCursor(actor);
  cursor::meFillTargetInfoStructureEx(cursor->target, actor, nullptr, 1, 0);
  switch (tag) {
    case kTagDedos: {
      const int32_t count = WaterCount(strategy, PlayerIndex(actor));
      const scenecontrol::entitySceneControlPinataDedosSpeech_s& speech = DedosSpeech(GardenOf(actor));
      const char* line = nullptr;
      if (count >= 5) {
        line = speech.speechAidConfiscateCan.text;
      } else if (count >= 4) {
        line = speech.speechAidWarnAboutConfiscateCan.text;
      } else {
        return;
      }
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, line, 1, 87, 3, cursor);
      strategy->_reactToWateringCan.hasSpoken = 1;
      return;
    }
    case kTagStory384:
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, nullptr, 1, 18, 2, cursor);
      strategy->_reactToWateringCan.hasSpoken = 1;
      return;
    case kTagTinker:
    case kTagDoctor:
    case kTagLast:
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, nullptr, 1, 98, 2, cursor);
      strategy->_reactToWateringCan.hasSpoken = 1;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8248A068, entityStrategyPinataAnimalIdReactToWateringCan_meTagSpecificSetSubStateTalking);

// meOnTalkToPlayerCompleted(strategy): the talk is over; Dedos takes the watering can from the fifth watering on
// (the take prop transition, then sub state 136), any other animal is done (43). The original marks the spade
// reaction's cursor release here (+5316), not the watering can's.
void entityStrategyPinataAnimalIdReactToWateringCan_meOnTalkToPlayerCompleted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t index = PlayerIndex(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 1;
  int32_t next = kSubStateDone;
  if (actor->_pinata.tag == kTagDedos && WaterCount(strategy, index) >= 5) {
    strategy->_reactToWateringCan.propTaken = 0;
    AddTransitionGoal(mind, kTransitionTakeProp);
    next = kSubStateTookTool;
  }
  entityStrategyPinataAnimalIdReactToWateringCan_meSetSubState(strategy, static_cast<uint32_t>(next));
  strategy->_reactToWateringCan.alertHandle = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_8248A220, entityStrategyPinataAnimalIdReactToWateringCan_meOnTalkToPlayerCompleted);

// meNeedToTalkToPlayer(strategy): Dedos talks from the fourth watering on, when the user interface is on the
// waterer; tags 384, 388, 394 and 401 always talk; any other animal never.
int32_t entityStrategyPinataAnimalIdReactToWateringCan_meNeedToTalkToPlayer(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t index = PlayerIndex(actor);
  switch (actor->_pinata.tag) {
    case kTagDedos:
      if (WaterCount(strategy, index) < 4) {
        return 0;
      }
      return ui::uiSystemInstGetPlayerIndex() == static_cast<uint32_t>(index) ? 1 : 0;
    case kTagStory384:
    case kTagTinker:
    case kTagDoctor:
    case kTagLast:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8248A340, entityStrategyPinataAnimalIdReactToWateringCan_meNeedToTalkToPlayer);

}  // namespace detip::native::entity
