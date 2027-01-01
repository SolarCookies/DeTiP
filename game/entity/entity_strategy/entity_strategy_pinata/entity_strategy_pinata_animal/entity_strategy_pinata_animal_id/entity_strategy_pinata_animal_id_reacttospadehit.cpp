// entity_strategy_pinata_animal_id_reacttospadehit, native: the strategy where an animal reacts to being hit with the
// spade (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_reacttospadehit.cpp).
// It holds the hitting player's cursor while it reacts, gets standing, plays its hit (or for some story animals a
// finger wag, or after enough hits a tool confiscation), may talk to the player about it, and then goes back to what
// its tag does next.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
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
constexpr uint32_t kFlagDoctorBusy = 13;    // +1053 of the doctor's body
constexpr uint32_t kFlagReacting = 29;      // +1069 cleared once the reaction is done
constexpr uint32_t kFlagInGarden = 99;      // +1139

constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateInTo = 90;
constexpr int32_t kSubStateReacting = 119;
constexpr int32_t kSubStateTookTool = 136;
constexpr int32_t kSubStateTalking = 137;
constexpr int32_t kSubStateWaitForTalk = 157;
constexpr int32_t kSubStateApproach = 169;

constexpr int32_t kTagDedos = 383;  // the first of the story tags; 387, 388, 394 and 401 react their own way
constexpr int32_t kTagSeedos = 387;
constexpr int32_t kTagTinker = 388;
constexpr int32_t kTagDoctor = 394;
constexpr int32_t kTagLast = 401;

constexpr uint32_t kAbilityCanBeHit = 59;
constexpr uint32_t kAbilityCanBeDirected = 61;
constexpr int32_t kStrategyHit = 1212;
constexpr int32_t kStrategyAnimalHit = 1108;
constexpr uint32_t kStrategyParams = 1185;
constexpr uint32_t kMsgHitWith = 11;
constexpr uint16_t kToolSpade = 71;
constexpr uint32_t kToolKind = 2;          // the tool the player loses
constexpr uint32_t kMinigameSlotBase = 2;

constexpr float kBlockTime = 5.0f;        // 0x820E6E90
constexpr float kSafeRadiusScale = 3.0f;  // 0x8212B3DC
constexpr float kUrgency = 2.0f;          // 0x820E6F80
constexpr float kNoRadius = -1.0f;        // 0x820F5ABC

// Dedos' speech lines (his scene control's, the garden's +19396).
const scenecontrol::entitySceneControlPinataDedosSpeech_s& DedosSpeech(garden::gardenMain_s* garden) {
  return reinterpret_cast<const scenecontrol::entitySceneControlPinataDedosInst_s*>(garden->dedos.get())->speech;
}

uint8_t* Flags(actor::actorBodyInst_s* body) {
  return pinataactor::PinataBodyOf(body)->flags;
}

// The session key of the player who hit the animal (kept in the actor's talk to player data).
uint8_t HitterKey(avatar::avatarInst_s* actor) {
  return pinataactor::PinataActorOf(actor)->talkToPlayerData.sessionKey;
}

bool IsUserLocal(uint32_t key) {
  return live::liveSessionInstIsUserLocal(0, key) != 0;
}

// The scene's cursors (the pinata workspace's ui game block), null without a scene.
cursor::cursorMain_s* CursorMain(app::appScene_s* scene) {
  return scene != nullptr ? scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)) : nullptr;
}

cursor::cursorInst_s* HitterCursor(avatar::avatarInst_s* actor) {
  return cursor::cursorMainGetCursor(CursorMain(actor->scene), HitterKey(actor));
}

// The garden of the actor's scene, which keeps the story animals' scene controls.
garden::gardenMain_s* GardenOf(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
}

// The hit count of the hitter: its key as a signed index, a negative one counting as player 0.
int32_t& HitCount(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  int8_t index = static_cast<int8_t>(HitterKey(actor));
  index = std::max<int8_t>(index, 0);
  return strategy->_reactToSpadeHit.numberOfTimes[index];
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

// The cursor's hold by a reacting animal let go.
void ReleaseCursorHold(cursor::cursorInst_s* cursor) {
  if (cursor != nullptr && *cursor::cursorInstGetHeldByAnimal(cursor) != 0) {
    const uint32_t count = *cursor::cursorInstGetAnimalLockCount(cursor);
    *cursor::cursorInstGetHeldByAnimal(cursor) = 0;
    *cursor::cursorInstGetAnimalLockCount(cursor) = count - 1;
  }
}

// The player the talk is about: the hitter, or without one the tutorial's player when a tutorial or just for fun runs
// and it has one, else the local player.
player::playerInst_s* TalkPlayer(player::playerInst_s* player) {
  if (player != nullptr) {
    return player;
  }
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

// The spade levels allow the gentle way: levels (1, 1, 0), or just for fun when the player is the tutorial's.
bool GentleSpade(uint32_t a, uint32_t b, uint32_t c, int32_t justForFun, player::playerInst_s* tutorialPlayer, player::playerInst_s* player) {
  if (a == 1 && b == 1 && c == 0) {
    return true;
  }
  return justForFun != 0 && tutorialPlayer == player;
}

// The reaction over: the animal can be hit and directed again, and hands over to what its tag does next. Seedos
// goes into the garden with the strategy his scene picks when it was waiting for his first hit, else tries to go home;
// the tinker and the doctor scenes go on by their own state; any other animal picks something to do.
void HandOver(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  strategy->_reactToSpadeHit.hasSpoken = 0;
  AbilityModify(actor, kAbilityCanBeHit, 1);
  AbilityModify(actor, kAbilityCanBeDirected, 1);
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagSeedos) {
    garden::gardenMain_s* garden = GardenOf(actor);
    scene::sceneControlObjInst_s* seedos = garden::gardenMainGetSeedosController(garden);
    auto* const control = reinterpret_cast<scenecontrol::entitySceneControlPinataSeedosInst_s*>(seedos);
    if (control != nullptr && control->runtime.waitingForFirstHit != 0) {
      control->runtime.timesHit = 0;
      control->runtime.waitingForFirstHit = 0;
      // Stage 1 hands the garden to the Seedos scene's strategy pick, not the scene control.
      const int32_t next = scenecontrol::entitySceneControlPinataSeedosGetInsideGardenStrategy(garden);
      entityStrategyPinataAnimalInst_s* own = ActorStrategy(actor);
      entityStrategyPinataSelectorTryToDo(own, next, &own->_selector);
      return;
    }
    support::supportPinataHelperTryToGoHome(ActorStrategy(actor));
    return;
  }
  if (tag == kTagTinker) {
    scene::sceneControlObjInst_s* tinker = garden::gardenMainGetTinkerSceneControl(GardenOf(actor));
    if (scenecontrol::entitySceneControlPinataTinkerGetTarget(tinker) == nullptr && scenecontrol::entitySceneControlPinataTinkerGetQueued(tinker) == 0) {
      scenecontrol::entitySceneControlPinataTinker_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker), 5);
    } else {
      scenecontrol::entitySceneControlPinataTinker_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker), Flags(ActorBody(scenecontrol::entitySceneControlPinataTinkerGetActor(tinker)))[kFlagInGarden] != 0 ? 4 : 3);
    }
    return;
  }
  if (tag == kTagDoctor) {
    scene::sceneControlObjInst_s* doctor = garden::gardenMainGetDoctorController(GardenOf(actor));
    if (scenecontrol::entitySceneControlPinataDoctorGetPatient(doctor) == nullptr && scenecontrol::entitySceneControlPinataDoctorGetQueueIsEmpty(doctor) != 0) {
      scenecontrol::entitySceneControlPinataDoctor_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataDoctorInst_s*>(doctor), 5);
    } else {
      scenecontrol::entitySceneControlPinataDoctor_meSetSubState(reinterpret_cast<scenecontrol::entitySceneControlPinataDoctorInst_s*>(doctor), Flags(ActorBody(scenecontrol::entitySceneControlPinataDoctorGetActor(doctor)))[kFlagDoctorBusy] != 0 ? 4 : 3);
    }
    return;
  }
  DoSomething(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdReactToSpadeHit_meGetPlayerCursor(actor, anyBox) (name proposed, 82489470 has none in
// IDA): the cursor of the player who hit the animal; unless anyBox, only when that cursor belongs to this box.
cursor::cursorInst_s* entityStrategyPinataAnimalIdReactToSpadeHit_meGetPlayerCursor(avatar::avatarInst_s* actor, uint32_t anyBox) {
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(CursorMain(actor->scene), HitterKey(actor));
  if (cursor == nullptr || anyBox != 0) {
    return cursor;
  }
  const obj::gameIdComplete_s& id = reinterpret_cast<obj::objInst_s*>(cursor)->_id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  return local == -1 ? cursor : nullptr;
}
DETIP_NATIVE(sub_82489470, entityStrategyPinataAnimalIdReactToSpadeHit_meGetPlayerCursor);

// entityStrategyPinataAnimalIdReactToSpadeHitInit(strategy): the animal's minigame slot flagged busy. A talk already
// started finishes; else the reaction starts and the hitter's cursor is held (here, or by a lock sent to its box).
// The hit strategies are blocked for 5 seconds (the plain hit not for the last story tag) and the juice is busy.
void entityStrategyPinataAnimalIdReactToSpadeHitInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_reactToSpadeHit.alertHandle = 0xFFFFFFFFu;
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t bit = SlotBit(actor);
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  saving->saveBusy = static_cast<int32_t>(bit | static_cast<uint32_t>(saving->saveBusy));
  if (strategy->_reactToSpadeHit.hasSpoken != 0) {
    entityStrategyPinataAnimalIdReactToSpadeHit_meOnTalkToPlayerCompleted(strategy);
  } else {
    cursor::cursorInst_s* cursor = HitterCursor(actor);
    entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateInTo);
    if (cursor != nullptr) {
      if (IsUserLocal(HitterKey(actor))) {
        if (*cursor::cursorInstGetHeldByAnimal(cursor) == 0) {
          const uint32_t count = *cursor::cursorInstGetAnimalLockCount(cursor);
          *cursor::cursorInstGetHeldByAnimal(cursor) = 1;
          *cursor::cursorInstGetAnimalLockCount(cursor) = count + 1;
        }
        strategy->_reactToSpadeHit.hasAppliedCursorLocks = 1;
      } else {
        cursor::cursorNetSyncSendCursorLocks(cursor, 1, actor);
      }
      strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 1;
    }
  }
  const bool lastTag = actor->_pinata.tag == kTagLast;
  if (!lastTag) {
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyHit, kBlockTime);
  }
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyAnimalHit, kBlockTime);
  SetJuiceInteraction(actor, 0);
}
DETIP_NATIVE(sub_82487FC0, entityStrategyPinataAnimalIdReactToSpadeHitInit);

// entityStrategyPinataAnimalIdReactToSpadeHitRelease(strategy): the slot flag cleared and the hitter's cursor let go
// (here, or by an unlock sent to its box), then the juice free again.
void entityStrategyPinataAnimalIdReactToSpadeHitRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t bit = SlotBit(actor);
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  saving->saveBusy = static_cast<int32_t>(static_cast<uint32_t>(saving->saveBusy) & ~bit);
  if (strategy->_reactToSpadeHit.shouldReleaseCursorLocks != 0) {
    const uint8_t key = HitterKey(actor);
    cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(CursorMain(actor->scene), key);
    cursor::cursorInst_s* again = cursor::cursorMainGetCursor(CursorMain(actor->scene), key);
    if (again == nullptr || IsUserLocal(key)) {
      ReleaseCursorHold(cursor);
      strategy->_reactToSpadeHit.hasAppliedCursorLocks = 0;
    } else if (cursor != nullptr) {
      cursor::cursorNetSyncSendCursorLocks(cursor, 0, nullptr);
      strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 0;
      strategy->_reactToSpadeHit.hasAppliedCursorLocks = 0;
    }
  }
  SetJuiceInteraction(actor, 1);
}
DETIP_NATIVE(sub_82488138, entityStrategyPinataAnimalIdReactToSpadeHitRelease);

// entityStrategyPinataAnimalIdReactToSpadeHitTick(strategy): by sub state, once the mind's goals ran out: the in to
// goes on to reacting; reacting talks to the player (approaching first when the hitter is on this box) or is done;
// approaching waits for the talk once the move is over; the wait talks unless the player is busy (3 to 5); talking
// is done when the talk ended; done hands over to what the tag does next, the selector for an ordinary animal.
void entityStrategyPinataAnimalIdReactToSpadeHitTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kSubStateInTo:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateReacting);
      }
      return;
    case kSubStateReacting:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (entityStrategyPinataAnimalIdReactToSpadeHit_meNeedToTalkToPlayer(strategy) == 0) {
        entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
        return;
      }
      if (IsUserLocal(HitterKey(actor))) {
        entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateApproach);
        return;
      }
      entityStrategyPinataAnimalIdReactToSpadeHit_meOnTalkToPlayerCompleted(strategy);
      return;
    case kSubStateApproach: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, reached != 0 ? kSubStateWaitForTalk : kSubStateDone);
      return;
    }
    case kSubStateWaitForTalk: {
      const int32_t activity = support::supportPinataMsg_Send_QueryPlayerActivity();
      if (activity >= 3 && activity <= 5) {
        return;
      }
      if (IsUserLocal(HitterKey(actor))) {
        // The owner of the actor's juice (its session key, 4 without a juice); a free one (negative) talks.
        pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
        uint8_t owner = 4;
        if (juice != nullptr) {
          owner = juice->interactionCtrl.entries[1].key;
        }
        if (static_cast<int8_t>(owner) <= -1) {
          entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateTalking);
          return;
        }
      }
      entityStrategyPinataAnimalIdReactToSpadeHit_meOnTalkToPlayerCompleted(strategy);
      return;
    }
    case kSubStateTalking:
      if (support::supportPinataActorTalkToPlayerIsWaitingToTalk(actor) != 0 || support::supportPinataActorTalkToPlayerIsTalking(actor) != 0) {
        return;
      }
      strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 1;
      strategy->_reactToSpadeHit.hasSpoken = 0;
      entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
      return;
    case kSubStateTookTool:
      if (strategy->_reactToSpadeHit.propTaken != 0) {
        entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateDone:
      if (GoalListEmpty(mind)) {
        HandOver(strategy, actor);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824882C0, entityStrategyPinataAnimalIdReactToSpadeHitTick);

// entityStrategyPinataAnimalIdReactToSpadeHitMessage(strategy, msg): a hit with the spade (message 11, tool 71) by a
// known player confiscates the spade for the strategy's time when its levels allow the gentle way (or a tutorial
// player hit), else flags it for the other time, and sends the confiscation.
void entityStrategyPinataAnimalIdReactToSpadeHitMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  auto* action = reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg);
  if (msg->id != kMsgHitWith || action->action->kind != kToolSpade) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetFromKey(HitterKey(Actor(strategy)));
  if (player != nullptr) {
    const auto* params = reinterpret_cast<const ReactToSpadeHitParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyParams));
    uint32_t levels[3] = {};
    player::playerProfileGetSpadeLevels(player::playerInstGetProfile(player), player, &levels[0], &levels[1], &levels[2], 0);
    uint32_t flag = 0;
    if (GentleSpade(levels[0], levels[1], levels[2], player::playerInstGetJustForFunFlag(), player::playerInstGetTutorialPlayer(), player)) {
      player::playerToolSetConfiscated(player, kToolKind, params->confiscateTime);
      flag = 0;
    } else {
      player::playerToolSetFlag(player, kToolKind, params->flagTime);
      flag = 1;
    }
    player::playerNetSyncSendToolConfiscated(player, kToolKind, flag);
  }
  strategy->_reactToSpadeHit.propTaken = 1;
}
DETIP_NATIVE(sub_82488818, entityStrategyPinataAnimalIdReactToSpadeHitMessage);

// entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, state): the sub state set and started. Done
// resets the hit counts that reached 3; the in to, reacting and talking states run their tag specific starts; the
// approach walks to a safe point near the animal before the talk (none: done), or straight to the talk wait when the
// animal is in the garden.
void entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kSubStateDone:
      Flags(body)[kFlagReacting] = 0;
      for (int32_t& count : strategy->_reactToSpadeHit.numberOfTimes) {
        if (count >= 3) {
          count = 0;
        }
      }
      return;
    case kSubStateInTo:
      entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateInTo(strategy);
      return;
    case kSubStateReacting:
      entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateReacting(strategy);
      return;
    case kSubStateTookTool:
      strategy->_reactToSpadeHit.propTaken = 0;
      return;
    case kSubStateTalking:
      strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 0;
      entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateTalking(strategy);
      return;
    case kSubStateApproach:
      break;
    default:
      return;
  }
  ml::mlVec destination;
  avatar::avatarPosGet(actor, &destination);
  if (Flags(ActorBody(actor))[kFlagInGarden] != 0) {
    cursor::cursorInst_s* cursor = entityStrategyPinataAnimalIdReactToSpadeHit_meGetPlayerCursor(actor, 0);
    if (cursor != nullptr) {
      cursor::meFillTargetInfoStructureEx(cursor->target, actor, nullptr, 1, 0);
    }
    entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateWaitForTalk);
    return;
  }
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  actor::actorBodyInst_s* safeBody = ActorBody(actor);
  const float radius = safeBody->actor->scale.z * safeBody->radius * kSafeRadiusScale;
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &destination, &position, 0, 3, 1, 1, 0.0f, radius) == 0) {
    entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
    return;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.decel = 0;
  context.allowClipping = 1;
  context.isWillingToCrossBoundaries = 1;
  context.makeDestinationSafe = 0;
  context.moveCloseWhenFail = 1;
  context.ignoreCloseEnoughCheck = 1;
  context.urgency = kUrgency;
  context.radiusThreshold = kNoRadius;
  meMoveToPosition(&context, &destination);
}
DETIP_NATIVE(sub_82488928, entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState);

// meTagSpecificSetSubStateInTo(strategy): the animal can no longer be hit or directed, its goals start over and it
// gets standing; all but the Seedos tag play the hit transition before waiting until standing.
void entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateInTo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const bool seedos = actor->_pinata.tag == kTagSeedos;
  AbilityModify(actor, kAbilityCanBeHit, 0);
  AbilityModify(actor, kAbilityCanBeDirected, 0);
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  if (!seedos) {
    AddTransitionGoal(mind, kTransitionHit);
  }
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_82488D28, entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateInTo);

// meTagSpecificSetSubStateReacting(strategy): for the Dedos tag, another hit by the player counted: from the third
// on the animal only waits until standing; before it wags a finger (turning to the camera when the hitter is on this
// box), the second time only when the hitter is not on this box.
void entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateReacting(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  if (actor->_pinata.tag != kTagDedos) {
    return;
  }
  int32_t& counter = HitCount(strategy, actor);
  const int32_t hits = counter + 1;
  counter = hits;
  const bool third = hits >= 3;
  const bool second = hits >= 2;
  if (!third && !(second && IsUserLocal(HitterKey(actor)))) {
    if (IsUserLocal(HitterKey(actor))) {
      ml::mlVec camera;
      cam::camMainGetPos(&camera);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
    }
    AddTransitionGoal(mind, kTransitionWagFinger);
  }
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_82488E58, entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateReacting);

// meTagSpecificSetSubStateTalking(strategy): the hitter's cursor (on this box, not ignored) told about the animal and
// the talk started: for the Dedos tag a phrase by its hit count (the second and the third hit, each gentle or not by
// the spade levels), for the other story tags their fixed talk.
void entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateTalking(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  const uint8_t key = HitterKey(actor);
  cursor::cursorInst_s* cursor = entityStrategyPinataAnimalIdReactToSpadeHit_meGetPlayerCursor(actor, 0);
  if (cursor == nullptr || cursor::cursorInstGetIgnoreType(cursor) != 0) {
    strategy->_reactToSpadeHit.hasSpoken = 1;
    return;
  }
  cursor::meFillTargetInfoStructureEx(cursor->target, actor, nullptr, 1, 0);
  switch (tag) {
    case kTagDedos: {
      garden::gardenMain_s* garden = GardenOf(actor);
      const int32_t hits = HitCount(strategy, actor);
      player::playerInst_s* player = TalkPlayer(player::playerInstGetFromKey(key));
      const int32_t justForFun = player::playerInstGetJustForFunFlag();
      player::playerInst_s* tutorialPlayer = player::playerInstGetTutorialPlayer();
      // The third hit takes the spade away (a gentle player's) or downgrades it; the second warns of the same.
      const scenecontrol::entitySceneControlPinataDedosSpeech_s& speech = DedosSpeech(garden);
      const char* line = nullptr;
      uint32_t levels[3] = {};
      if (hits >= 3) {
        player::playerProfileGetSpadeLevels(player::playerInstGetProfile(player), player, &levels[0], &levels[1], &levels[2], 0);
        line = GentleSpade(levels[0], levels[1], levels[2], justForFun, tutorialPlayer, player) ? speech.speechAidConfiscateSpade.text : speech.speechAidDownGradeSpade.text;
      } else if (hits >= 2) {
        player::playerProfileGetSpadeLevels(player::playerInstGetProfile(player), player, &levels[0], &levels[1], &levels[2], 0);
        line = GentleSpade(levels[0], levels[1], levels[2], justForFun, tutorialPlayer, player) ? speech.speechAidWarnAboutConfiscateSpade.text : speech.speechAidWarnAboutDownGradeSpade.text;
      } else {
        return;
      }
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, line, 1, 87, 3, cursor);
      strategy->_reactToSpadeHit.hasSpoken = 1;
      return;
    }
    case kTagSeedos:
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, nullptr, 1, 86, 1, cursor);
      break;
    case kTagTinker:
    case kTagDoctor:
    case kTagLast:
      support::supportPinataMsg_Send_TalkToPlayerStart(actor, nullptr, 1, 87, 1, cursor);
      break;
    default:
      return;
  }
  strategy->_reactToSpadeHit.hasSpoken = 1;
}
DETIP_NATIVE(sub_82488FA0, entityStrategyPinataAnimalIdReactToSpadeHit_meTagSpecificSetSubStateTalking);

// meOnTalkToPlayerCompleted(strategy): the cursor held again; the Dedos tag confiscates the spade from its third hit
// on (take prop) and is done before, the other story tags are done; the talk is over.
void entityStrategyPinataAnimalIdReactToSpadeHit_meOnTalkToPlayerCompleted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->_reactToSpadeHit.shouldReleaseCursorLocks = 1;
  switch (actor->_pinata.tag) {
    case kTagDedos:
      if (HitCount(strategy, actor) < 3) {
        entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
        break;
      }
      strategy->_reactToSpadeHit.propTaken = 0;
      AddTransitionGoal(mind, kTransitionTakeProp);
      entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateTookTool);
      break;
    case kTagSeedos:
    case kTagTinker:
    case kTagDoctor:
    case kTagLast:
      entityStrategyPinataAnimalIdReactToSpadeHit_meSetSubState(strategy, kSubStateDone);
      break;
    default:
      break;
  }
  strategy->_reactToSpadeHit.alertHandle = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_82489270, entityStrategyPinataAnimalIdReactToSpadeHit_meOnTalkToPlayerCompleted);

// meNeedToTalkToPlayer(strategy): the Dedos tag talks from its second hit on, the other story tags always, any other
// animal never.
int32_t entityStrategyPinataAnimalIdReactToSpadeHit_meNeedToTalkToPlayer(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  switch (actor->_pinata.tag) {
    case kTagDedos:
      return HitCount(strategy, actor) >= 2 ? 1 : 0;
    case kTagSeedos:
    case kTagTinker:
    case kTagDoctor:
    case kTagLast:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82489390, entityStrategyPinataAnimalIdReactToSpadeHit_meNeedToTalkToPlayer);

}  // namespace detip::native::entity
