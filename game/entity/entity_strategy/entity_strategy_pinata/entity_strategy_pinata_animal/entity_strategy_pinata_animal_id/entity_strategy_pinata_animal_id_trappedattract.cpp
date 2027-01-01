// entity_strategy_pinata_animal_id_trappedattract, native: a trapped animal calls for help to get out of its trap.

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kClassAnimal = 2;
constexpr uint32_t kBodyTrapped = 1094;     // u8
constexpr uint32_t kBodyFleeing = 1133;     // u8
constexpr uint32_t kBodyAtWork = 1157;      // u8
constexpr uint32_t kBodyWalkedOut = 1159;   // u8
constexpr uint32_t kBodyHelperResident = 1053;  // u8: the doctor's patient is resident
constexpr uint32_t kBodyHelperAwake = 1139;     // u8: the tinker's helper is in the garden
constexpr uint32_t kAbilityTrapped = 3;
constexpr uint32_t kMsgQueryTrapExit = 578;  // answered at +8 with the exit and at +20 with 1
constexpr uint32_t kMsgHelperFreed = 328;    // {328, helper}: told to the scene
constexpr uint32_t kEventHelperFreed = 383;
constexpr uint32_t kCharacterHelperFreed = 77;
constexpr uint32_t kHappyEventTrapped = 2;
constexpr uint32_t kHappyEventPriority = 32000;

// This source file's path, which meSetSubStateX takes for the beta's asserts (the string at 0x82134538).
constexpr const char* kSourceFile = "entity_strategy_pinata_animal_id_trappedattract.cpp";

// The helpers' tags.
constexpr int32_t kTagLeafos = 383;
constexpr int32_t kTagSeedos = 387;
constexpr int32_t kTagTinker = 388;
constexpr int32_t kTagDoctor = 394;

constexpr uint32_t kStrategyTrappedAttract = 1223;
constexpr int32_t kStrategyTrappedBreakout = 1224;
constexpr int32_t kStrategySeedosWarpToPerimeter = 1209;
constexpr int32_t kStrategyExit = 1096;
constexpr int32_t kStrategyWander = 1235;

// The sub states: the call for help, giving up, the freed animal walking out and an exit it cannot reach.
constexpr uint32_t kSubStateUnsafeExit = 56;
constexpr uint32_t kSubStateCall = 135;
constexpr uint32_t kSubStateGiveUp = 138;
constexpr uint32_t kSubStateFreed = 164;

// The idle sub states, by the transition each plays before its shrug.
constexpr uint32_t kIdleFidget = 54;
constexpr uint32_t kIdleRest = 122;
constexpr uint32_t kIdleScare = 126;
constexpr uint32_t kIdleShrug = 130;
constexpr uint32_t kIdleWave = 168;

constexpr float kSeedosCallChance = 0.33f;  // 0x82161CA8
constexpr float kRestMin = 5.0f;            // 0x820E6E90
constexpr float kRestMax = 10.0f;           // 0x8210A9F4

const entityStrategyPinataAnimalIdTrappedAttractParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const entityStrategyPinataAnimalIdTrappedAttractParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyTrappedAttract));
}

void SetSubStateX(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState, uint32_t line) {
  meSetSubStateX(strategy, subState, kSourceFile, line);
}

// The walk out of the trap to its exit: urgency 1, from the default context with the given changes.
void WalkToTrapExit(entityStrategyPinataAnimalInst_s* strategy, bool crossAndIgnoreCloseEnough) {
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;  // 0x8215C734
  if (crossAndIgnoreCloseEnough) {
    context.isWillingToCrossBoundaries = 1;
    context.moveCloseWhenFail = 1;
    context.ignoreCloseEnoughCheck = 1;
  }
  meMoveToPosition(&context, &strategy->_trappedAttract.exitWp);
}

// The idles' goals: stand facing the camera, the idle's transition, a shrug, then a wait until standing.
void AddIdleGoals(actor::actorMindInst_s* mind, entityStrategyPinataAnimalInst_s* strategy) {
  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kIdleFidget:
      AddTransitionGoal(mind, kTransitionFidget);
      break;
    case kIdleScare:
      AddTransitionGoal(mind, kTransitionScare);
      break;
    case kIdleShrug:
      AddTransitionGoal(mind, kTransitionShrug);
      break;
    case kIdleWave:
      AddTransitionGoal(mind, kTransitionWave);
      break;
    default:
      break;
  }
  AddTransitionThenStand(mind, kTransitionShrug);
}

}  // namespace

// entityStrategyPinataAnimalIdTrappedAttractCanDo(strategy): 1 for an animal, else 0.
float entityStrategyPinataAnimalIdTrappedAttractCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t classified = support::supportPinataTagClassify(Actor(strategy)->_pinata.tag);
  return classified == kClassAnimal ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8249CB20, entityStrategyPinataAnimalIdTrappedAttractCanDo);

// entityStrategyPinataAnimalIdTrappedAttractIntendToDo(strategy): for a trapped animal (the body marked trapped), 1
// when a safe point outside the trap was found, else 0.
float entityStrategyPinataAnimalIdTrappedAttractIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (entityMindPinataAnimalTrappedForceCalculateIsTrapped(AnimalMind(actor)) == 0) {
    PinataBodyFlag(body, kBodyTrapped) = 0;
    return 0.0f;
  }
  PinataBodyFlag(body, kBodyTrapped) = 1;
  ml::mlVec* exit = &strategy->_trappedAttract.exitWp;
  if (support::supportPinataActorStrategyDestinationSelectOutsideTrap(strategy, exit) != 0 && support::supportPinataAStarIsWpSafeForActorX(actor, exit, 0) != 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8249CB70, entityStrategyPinataAnimalIdTrappedAttractIntendToDo);

// entityStrategyPinataAnimalIdTrappedAttractRelease(strategy): ability 3 as the strategy found it (kept in the field the
// save names couldBeDirected), sub state cleared.
void entityStrategyPinataAnimalIdTrappedAttractRelease(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataMsg_Send_AbilityModify(Actor(strategy), kAbilityTrapped, strategy->_trappedAttract.couldBeDirected);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8249CCC0, entityStrategyPinataAnimalIdTrappedAttractRelease);

// entityStrategyPinataAnimalIdTrappedAttractMessage(strategy, msg): query 578 answered with the trap exit.
void entityStrategyPinataAnimalIdTrappedAttractMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgQueryTrapExit) {
    return;
  }
  auto* query = reinterpret_cast<support::supportPinataMsgGetTrappedWalkOutPosition_s*>(msg);
  query->pos = strategy->_trappedAttract.exitWp;
  query->answered = 1;
}
DETIP_NATIVE(sub_8249D1C8, entityStrategyPinataAnimalIdTrappedAttractMessage);

// entityStrategyPinataAnimalIdTrappedAttractInit(strategy): the actor's timer scalar (+128) set to 1, ability 3
// switched off (what it was kept to put back on release), a talk to the player stopped, then the call for help (135).
void entityStrategyPinataAnimalIdTrappedAttractInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t ability = JuiceOf(actor)->abilities[kAbilityTrapped];
  actor->_timer.scalar = 1.0f;  // 0x8215C734
  strategy->_trappedAttract.couldBeDirected = ability;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTrapped, 0);
  support::supportPinataMsg_Send_TalkToPlayerStop(actor, nullptr);
  SetSubStateX(strategy, kSubStateCall, 265);
}
DETIP_NATIVE(sub_8249CC00, entityStrategyPinataAnimalIdTrappedAttractInit);

// meMakeGardenHelperEscape(actor): a trapped helper gets out its own way: Leafos breaks out (1224), Seedos warps to
// the perimeter (1209), a ruffian or Fergus exits (1096, the body marked fleeing).
void meMakeGardenHelperEscape(avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagLeafos) {
    TryToDo(strategy, kStrategyTrappedBreakout);
  } else if (tag == kTagSeedos) {
    TryToDo(strategy, kStrategySeedosWarpToPerimeter);
  } else if (IsRuffianTag(tag)) {
    PinataBodyFlag(actor, kBodyFleeing) = 1;
    TryToDo(strategy, kStrategyExit);
  }
}
DETIP_NATIVE(sub_8249DA78, meMakeGardenHelperEscape);

// entityStrategyPinataAnimalIdTrappedAttract_meOnMaxWarningsExceeded(strategy): nobody came. Seedos gives up (138);
// Leafos, a ruffian or Fergus escapes; any other animal has the player told once that a helper is trapped.
void entityStrategyPinataAnimalIdTrappedAttract_meOnMaxWarningsExceeded(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagSeedos) {
    SetSubStateX(strategy, kSubStateGiveUp, 753);
    return;
  }
  if (tag == kTagLeafos || IsRuffianTag(tag)) {
    meMakeGardenHelperEscape(actor);
    return;
  }
  if (strategy->_trappedAttract.hasCalledRuffian == 0) {
    support::supportPinataMsg_Send_HelperTrapped(actor);
    strategy->_trappedAttract.hasCalledRuffian = 1;
  }
}
DETIP_NATIVE(sub_8249DB30, entityStrategyPinataAnimalIdTrappedAttract_meOnMaxWarningsExceeded);

// entityStrategyPinataAnimalIdTrappedAttract_meDetectAlreadyFreed(strategy): an animal freed while it idles or gives
// up (sub states 54, 122, 126, 130, 138, 168) goes on to the freed state; 1 then, else 0.
int32_t entityStrategyPinataAnimalIdTrappedAttract_meDetectAlreadyFreed(entityStrategyPinataAnimalInst_s* strategy) {
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kIdleFidget:
    case kIdleRest:
    case kIdleScare:
    case kIdleShrug:
    case kSubStateGiveUp:
    case kIdleWave:
      SetSubStateX(strategy, kSubStateFreed, 631);
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8249D838, entityStrategyPinataAnimalIdTrappedAttract_meDetectAlreadyFreed);

// entityStrategyPinataAnimalIdTrappedAttract_meSelectActorSpecificIdleAnimation(strategy, actor): the next idle while
// trapped, drawn at random by who is trapped: Seedos fidgets a third of the time and otherwise rests; a ruffian or
// Fergus shrugs, waves, scares or rests a quarter of the time each; anyone else shrugs or waves a quarter of the time
// each and otherwise rests.
void entityStrategyPinataAnimalIdTrappedAttract_meSelectActorSpecificIdleAnimation(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  const float roll = actor::RandomUnit();
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagSeedos) {
    if (roll < kSeedosCallChance) {
      SetSubStateX(strategy, kIdleFidget, 801);
    } else {
      SetSubStateX(strategy, kIdleRest, 805);
    }
    return;
  }
  if (IsRuffianTag(tag)) {
    if (roll < 0.25f) {
      SetSubStateX(strategy, kIdleShrug, 820);
    } else if (roll < 0.5f) {
      SetSubStateX(strategy, kIdleWave, 824);
    } else if (roll < 0.75f) {
      SetSubStateX(strategy, kIdleScare, 828);
    } else {
      SetSubStateX(strategy, kIdleRest, 832);
    }
    return;
  }
  if (roll < 0.25f) {
    SetSubStateX(strategy, kIdleShrug, 844);
  } else if (roll < 0.5f) {
    SetSubStateX(strategy, kIdleWave, 848);
  } else {
    SetSubStateX(strategy, kIdleRest, 852);
  }
}
DETIP_NATIVE(sub_8249DC38, entityStrategyPinataAnimalIdTrappedAttract_meSelectActorSpecificIdleAnimation);

// meOnWalkingOutInit(strategy): the animal walks out of the freed trap, ability 3 as it was before. Seedos goes home;
// a ruffian or Fergus does what the ruffians do; Tinker (388) and the doctor (394) walk to the exit across
// boundaries. Anyone else walks to the exit when it is safe (else 56), unless the trap was told to the player: then
// hired help gets back to work (unavailable, workplace abilities off, the scene told with 328 and Leafos's event 383,
// 77 sent) and does something else, and other animals just count as walked out.
void meOnWalkingOutInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t tag = actor->_pinata.tag;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTrapped, strategy->_trappedAttract.couldBeDirected);
  if (tag == kTagSeedos) {
    support::supportPinataHelperTryToGoHome(strategy);
    return;
  }
  if (IsRuffianTag(tag)) {
    scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
    return;
  }
  if (tag == kTagTinker || tag == kTagDoctor) {
    WalkToTrapExit(strategy, true);
    return;
  }
  if (strategy->_trappedAttract.hasCalledRuffian == 0) {
    if (support::supportPinataAStarIsWpSafeForActorX(actor, &strategy->_trappedAttract.exitWp, 0) == 0) {
      SetSubStateX(strategy, kSubStateUnsafeExit, 940);
      return;
    }
    WalkToTrapExit(strategy, false);
    return;
  }
  if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) == 0) {
    PinataBodyFlag(body, kBodyWalkedOut) = 1;
    return;
  }
  actor::actorBodyInst_s* workBody = ActorBody(actor);
  PinataBodyFlag(workBody, kBodyWalkedOut) = 1;
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  support::supportPinataHelperSetWorkplaceAbilities(actor, 0);
  PinataBodyFlag(workBody, kBodyAtWork) = 1;
  entityMsgAvatar_s freed;
  obj::objMsgInit(&freed.msg, kMsgHelperFreed);
  freed.avatar = actor;
  scene::sceneObjMsgSendToAllInScene(AvatarScene(actor), &freed.msg);
  game::gameEventSendCharacterFromTable(kEventHelperFreed, kCharacterHelperFreed, actor, nullptr, nullptr, 1);
  game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, kEventHelperFreed, kCharacterHelperFreed, actor, nullptr, nullptr);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_8249DE28, meOnWalkingOutInit);

// entityStrategyPinataAnimalIdTrappedAttractTick(strategy): a freed animal stops calling. While it idles it calls for
// help each warning interval (an alert, an unhappy event) until the warnings run out or it is a ruffian or Fergus,
// then the max warnings handling; between calls it picks idles. Giving up lets a helper escape; walking out ends in
// what the animal does next: the ruffians' logic, Seedos going home, the doctor's or tinker's scene control moving
// on (5 when it has nothing on, 4 when its patient is resident or its helper in the garden, else 3), anyone else
// wandering. An exit it cannot reach makes it shrug again.
void entityStrategyPinataAnimalIdTrappedAttractTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const entityStrategyPinataAnimalIdTrappedAttractParams_s* params = Params(strategy);
  entityStrategyPinataAnimalTrappedAttract_s* trapped = &strategy->_trappedAttract;
  if (PinataBodyFlag(actor, kBodyTrapped) == 0 && entityStrategyPinataAnimalIdTrappedAttract_meDetectAlreadyFreed(strategy) != 0) {
    return;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kIdleFidget:
    case kIdleRest:
    case kIdleScare:
    case kIdleShrug:
    case kIdleWave: {
      if (!(trapped->warningTimer > 0.0f)) {
        if (IsRuffianTag(actor->_pinata.tag) || trapped->warningsGiven >= params->maxWarnings) {
          entityStrategyPinataAnimalIdTrappedAttract_meOnMaxWarningsExceeded(strategy);
          return;
        }
        support::meSendAlert(actor, stats::statsActorMovementGetAnimAid3);
        entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &AnimalBody(actor)->pinataBody._happyMeter, kHappyEventTrapped, kHappyEventPriority);
        const int32_t warnings = trapped->warningsGiven;
        trapped->warningTimer = params->warningInterval;
        trapped->warningsGiven = warnings + 1;
      }
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdTrappedAttract_meSelectActorSpecificIdleAnimation(strategy, actor);
      }
      return;
    }
    case kSubStateUnsafeExit:
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    case kSubStateGiveUp:
      if (GoalListEmpty(mind)) {
        meMakeGardenHelperEscape(actor);
      }
      return;
    case kSubStateFreed:
      break;
    default:
      return;
  }
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  if (reached == 0) {
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTrapped, 0);
    SetSubStateX(strategy, kIdleShrug, 409);
    return;
  }
  const int32_t tag = actor->_pinata.tag;
  if (IsRuffianTag(tag)) {
    scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
    return;
  }
  if (tag == kTagSeedos) {
    support::supportPinataHelperTryToGoHome(strategy);
    return;
  }
  garden::gardenMain_s* garden = AvatarGarden(actor);
  if (tag == kTagDoctor) {
    entitySceneControlPinataDoctorInst_s* doctor = garden::gardenMainGetDoctorControl(garden);
    const ds::dsList2_s* patients = entitySceneControlPinataDoctorGetPatientList(doctor);
    if (entitySceneControlPinataDoctorGetPatient(doctor) == 0 && static_cast<uint8_t*>(patients->top) == static_cast<uint8_t*>(patients->base)) {
      scenecontrol::entitySceneControlPinataDoctor_meSetSubState(doctor, 5);
    } else {
      scenecontrol::entitySceneControlPinataDoctor_meSetSubState(doctor, PinataBodyFlag(entitySceneControlPinataDoctorGetHelper(doctor), kBodyHelperResident) != 0 ? 4u : 3u);
    }
    return;
  }
  if (tag == kTagTinker) {
    entitySceneControlPinataTinkerInst_s* tinker = garden::gardenMainGetTinkerControl(garden);
    if (entitySceneControlPinataTinkerGetJob(tinker) == 0 && entitySceneControlPinataTinkerGetMarkedCount(tinker) == 0) {
      scenecontrol::entitySceneControlPinataTinker_meSetSubState(tinker, 5);
    } else {
      scenecontrol::entitySceneControlPinataTinker_meSetSubState(tinker, PinataBodyFlag(entitySceneControlPinataTinkerGetHelper(tinker), kBodyHelperAwake) != 0 ? 4u : 3u);
    }
    return;
  }
  if (TryToDo(strategy, kStrategyWander) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_8249CD00, entityStrategyPinataAnimalIdTrappedAttractTick);

// meSetSubStateX(strategy, subState, file, line): the trapped animal's sub states (file and line name the caller for
// the beta's asserts). Calling for help alerts the garden when the warning timer has run out (the warnings start
// again) and then shrugs; the idles face the camera and play their transition and a shrug; resting waits 5 to 10
// seconds; giving up laughs at the camera; the freed state walks out.
void meSetSubStateX(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState, [[maybe_unused]] const char* file, [[maybe_unused]] uint32_t line) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const entityStrategyPinataAnimalIdTrappedAttractParams_s* params = Params(strategy);
  entityStrategyPinataAnimalTrappedAttract_s* trapped = &strategy->_trappedAttract;
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateCall) {
    if (!(trapped->warningTimer > 0.0f)) {
      support::meSendAlert(actor, stats::statsActorMovementGetAnimAid3);
      trapped->warningTimer = params->warningInterval;
      trapped->warningsGiven = 1;
      trapped->hasCalledRuffian = 0;
    }
    actor = Actor(strategy);
    mind = ActorMind(actor);
    subState = kIdleShrug;
    strategy->subState = static_cast<int32_t>(subState);
  }
  ml::mlVec camera;
  switch (subState) {
    case kIdleFidget:
    case kIdleScare:
    case kIdleShrug:
    case kIdleWave:
      AddIdleGoals(mind, strategy);
      return;
    case kIdleRest:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionGoal(mind, kTransitionRest);
      AddWaitGoal(mind, kRestMin, kRestMax);
      return;
    case kSubStateGiveUp:
      cam::camMainGetPos(&camera);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionLaugh);
      return;
    case kSubStateFreed:
      meOnWalkingOutInit(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249D1F8, meSetSubStateX);

}  // namespace detip::native::entity
