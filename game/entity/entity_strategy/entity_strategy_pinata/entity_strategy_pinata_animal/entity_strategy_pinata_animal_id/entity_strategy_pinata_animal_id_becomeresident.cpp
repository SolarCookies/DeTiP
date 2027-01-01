// entity_strategy_pinata_animal_id_becomeresident, native: the BecomeResident strategy: a visiting animal moves in,
// with the resident music.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/generator2/generator2_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStatResidencyInProgress = 9042;
constexpr uint32_t kStrategyIdBecomeResident = 1056;
constexpr uint32_t kNoCutscene = 0xEEEEEEEEu;  // the residency cutscene's alert while it is not started
constexpr uint32_t kMsgCutsceneEnded = 173;

constexpr uint32_t kSubStateWait = 10;
constexpr uint32_t kSubStateCheer = 24;
constexpr uint32_t kSubStateDone = 134;
constexpr uint32_t kSubStateInvestigate = 151;
constexpr uint32_t kSubStateCutscene = 157;

constexpr uint32_t kBodyMovingIn = 1046;  // body flag
constexpr uint32_t kBodyFlag1084 = 1084;  // body flag
constexpr uint32_t kBodyTired = 1120;     // body flag
constexpr int32_t kPinataBodyFlagWait = 73;  // the pinata body flag the wait waits on to clear

constexpr float kCheerWait = std::bit_cast<float>(0x3FF33333u);  // 1.9
constexpr const char* kCueAnimalResident = "XACT_CUE_MUSANIMALRESIDENT_ANIMALRESIDENT";

// The game event BecomeResident's Release sends (48 bytes on the guest; the support module's
// supportPinataGameEvent_s for event 11).
struct entityGameEventResidency_s {
  uint32_t id;                       // +0x00
  uint32_t unknown_04[8];            // +0x04
  Ptr<avatar::avatarInst_s> avatar;  // +0x24
  uint32_t unknown_28;               // +0x28
  uint32_t unknown_2C;               // +0x2C
};

const entityStrategyPinataAnimalIdBecomeResidentParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<const entityStrategyPinataAnimalIdBecomeResidentParams_s*>(static_cast<const void*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdBecomeResident)));
}

// The inlined "is rested" test: a normal or hungry animal whose body's +1120 flag is clear.
bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t type = actor->_pinata.tagClass;
  return (type == 0 || type == 2) && ActorBody(actor) != nullptr && BodyFlag(actor, kBodyTired) == 0;
}

}  // namespace

static void meStartResidentMusic(entityStrategyPinataAnimalInst_s* strategy);

// entityStrategyPinataAnimalIdBecomeResidentCanDo(strategy): 1 in the main garden unless the tutorial prevents
// residency, else 0.
float entityStrategyPinataAnimalIdBecomeResidentCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t mainGarden = support::supportSceneIsThisTheMainGardenScene(Actor(strategy)->scene);
  if (mainGarden != 0 && support::supportPinataScriptTutorialPreventsResidency() == 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82440728, entityStrategyPinataAnimalIdBecomeResidentCanDo);

// entityStrategyPinataAnimalIdBecomeResidentInit(strategy): the body's +1046 flag set, the residency state reset and
// the strategy started in sub state 151.
void entityStrategyPinataAnimalIdBecomeResidentInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalBecomeResident_s& resident = strategy->_becomeResident;
  BodyFlag(Actor(strategy), kBodyMovingIn) = 1;
  resident.investigateTimer = 0.0f;
  resident.numCheersToDo = 0;
  resident.sentEndGameEvent = 0;
  resident.alertHandle = 0xFFFFFFFFu;
  resident.residentTuneStarted = 0;
  resident.sentAlerts = 0;
  entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateInvestigate);
}
DETIP_NATIVE(sub_82440788, entityStrategyPinataAnimalIdBecomeResidentInit);

// entityStrategyPinataAnimalIdBecomeResidentRelease(strategy): a rested animal in any scene but 9 completes its
// residency. The body's flags cleared, the player stat 9042 cleared and game event 11 sent; the resident music stops
// (the ambient tune hears of it, event 7).
void entityStrategyPinataAnimalIdBecomeResidentRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (IsRested(actor)) {
    app::appScene_s* scene = actor->scene;
    if (scene != nullptr && scene::sceneGetMode(scene) != 9) {
      meCompleteResidencyChange(strategy, actor, actor);
    }
  }
  strategy->subState = 0;
  BodyFlag(Actor(strategy), kBodyMovingIn) = 0;
  BodyFlag(Actor(strategy), kBodyFlag1084) = 0;
  entityGameEventResidency_s event{};
  event.id = 11;
  event.avatar = actor;
  event.unknown_28 = 0;
  event.unknown_2C = 1;
  event.unknown_04[3] = 1;
  event.unknown_04[0] = 0;
  event.unknown_04[1] = 1;
  event.unknown_04[2] = 1;
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatResidencyInProgress, 1);
  support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const support::supportPinataGameEvent_s*>(&event));
  if (strategy->_becomeResident.residentTuneStarted != 0) {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(Actor(strategy)->scene), &strategy->_becomeResident.residentTune);
    scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(7);
    strategy->_becomeResident.residentTuneStarted = 0;
  }
}
DETIP_NATIVE(sub_824407C8, entityStrategyPinataAnimalIdBecomeResidentRelease);

// meCompleteResidencyChange(strategy, actor, avatar): once, actor is made resident and the requirement memories the
// generator's record of its species (a class 0 tag) keeps for avatar are freed and the species marked as having been
// resident; once, the new resident is announced on screen and as a game event.
void meCompleteResidencyChange(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar) {
  entityStrategyPinataAnimalBecomeResident_s& resident = strategy->_becomeResident;
  if (resident.sentEndGameEvent == 0) {
    support::supportPinataMsg_Send_SetResident(actor, 1, 1);
    generator2::generator2ActiveList_s* records = scene::scenePinataGetGenerator(avatar->scene)->activeList;
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
    const int32_t tag = juice->tag;
    if (support::supportPinataTagClassify(tag) == 0) {
      generator2::generator2ActivationData_s* entry = &records->activeData[tags::SpeciesOf(tag)];
      if (entry->isUsable != 0) {
        for (uint32_t i = 0; i < 2; ++i) {
          generator2::generator2ActivationResidentData_s& request = entry->residentReqData[i];
          if (request.usedByUniqueId == juice->avatar->objectInstance._id.complete.id) {
            requirements::requirementsMemoryUnit_s* memory = request.memory;
            gl::glMemFree(memory->memory);
            gl::glMemFree(memory);
            request.memory = nullptr;
            request.usedByUniqueId = 0;
          }
        }
        entry->hasBeenResident = 1;
      }
    }
    resident.sentEndGameEvent = 1;
  }
  if (resident.sentAlerts == 0) {
    ui::uiGameAvatarNewResident(avatar, 1);
    game::gameEventCharacterParams_s params{};
    params.answer = nullptr;
    params.dismissable = 1;
    params.automatic = 0;
    params.keepOpen = 1;
    params.timed = 1;
    params.viewedCancelled = 0;
    game::gameEventSendNewResident(actor, 1, &params, 1);
    resident.sentAlerts = 1;
  }
}
DETIP_NATIVE(sub_82440E08, meCompleteResidencyChange);

// entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, subState): leaving 10 completes the residency. 10
// stands and waits for the pinata body's flag 73 to clear; 24 cheers as often as asked and starts the resident music;
// 134 stands and waits the parameters' time (a tired animal picks something else); 151 investigates for a random time
// between the parameters' bounds.
void entityStrategyPinataAnimalIdBecomeResident_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  const entityStrategyPinataAnimalIdBecomeResidentParams_s* params = Params(strategy);
  if (strategy->subState == static_cast<int32_t>(kSubStateWait)) {
    meCompleteResidencyChange(strategy, actor, actor);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateWait: {
      BodyFlag(Actor(strategy), kBodyMovingIn) = 0;
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      auto* wait = GoalAs<actor::actorMindGoal_WaitForPinataBodyFlag_s>(AddGoal(mind, actor::actorMindGoalId_WaitForPinataBodyFlag));
      wait->extra.value = 0;
      wait->extra.flag = kPinataBodyFlagWait;
      return;
    }
    case kSubStateCheer:
      for (int32_t i = 0; i < strategy->_becomeResident.numCheersToDo; ++i) {
        AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
        AddTransitionGoal(mind, kTransitionCheer);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      }
      meStartResidentMusic(strategy);
      return;
    case kSubStateDone: {
      if (!IsRested(actor)) {
        DoSomething(strategy);
        return;
      }
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      const float time = params->waitTime;
      AddWaitGoal(mind, time, time);
      return;
    }
    case kSubStateInvestigate: {
      const float low = params->investigateMin;
      const float high = params->investigateMax;
      strategy->_becomeResident.investigateTimer = low + (high - low) * RandomUnit();
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824402B8, entityStrategyPinataAnimalIdBecomeResident_meSetSubState);

// entityStrategyPinataAnimalIdBecomeResidentTick(strategy): 151 investigates until its time is up (unless the tutorial
// prevents residency), then the animal becomes resident: the new resident game event, the cheers to do, the screen's
// announcement; it waits for the residency cutscene (157) unless the player already saw one (or there is none), else
// cheers (24). 157 turns to the camera and cheers once the alert opened. 24, 134 and 10 lead to 134, 10 and (with a
// 1.9 second wait and the second count of cheers) 24 as the goals run out.
void entityStrategyPinataAnimalIdBecomeResidentTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalBecomeResident_s& resident = strategy->_becomeResident;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateInvestigate: {
      if (std::bit_cast<uint32_t>(resident.investigateTimer) != 0) {
        const float left = resident.investigateTimer - actor->_timer.secs;
        resident.investigateTimer = std::max(left, 0.0f);
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (support::supportPinataScriptTutorialPreventsResidency() != 0) {
        return;
      }
      const entityStrategyPinataAnimalIdBecomeResidentParams_s* params = Params(strategy);
      if (resident.investigateTimer > 0.0f) {
        AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
        AddTransitionGoal(mind, kTransitionInvestigate);
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      }
      game::gameEventCharacterParams_s event{};
      event.dismissable = 1;
      event.automatic = 0;
      event.answer = &resident.alertHandle;
      event.keepOpen = 1;
      event.timed = 1;
      resident.numCheersToDo = params->cheersFirst;
      event.viewedCancelled = 0;
      game::gameEventSendNewResident(actor, 1, &event, 1);
      const uint32_t seen = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatResidencyInProgress, player::playerInstGetCurrentPlayer());
      ui::uiGameAvatarNewResident(actor, 1);
      resident.sentAlerts = 1;
      if (seen == 0 && static_cast<int32_t>(resident.alertHandle) != -1) {
        entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateCutscene);
        return;
      }
      entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateCheer);
      return;
    }
    case kSubStateCutscene: {
      if (ui::uiGameAlertCheckOpened(resident.alertHandle) == 0) {
        return;
      }
      ml::mlVec camera;
      cam::camMainGetPos(&camera);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
      entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateCheer);
      return;
    }
    case kSubStateCheer:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateDone:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateWait);
      }
      return;
    case kSubStateWait: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      resident.numCheersToDo = Params(strategy)->cheersAgain;
      AddWaitGoal(mind, kCheerWait, kCheerWait);
      entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateCheer);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824408D0, entityStrategyPinataAnimalIdBecomeResidentTick);

// entityStrategyPinataAnimalIdBecomeResidentMessage(strategy, msg): message 173 while waiting (sub state 157) for a
// cutscene that never started moves the strategy on (sub state 24).
void entityStrategyPinataAnimalIdBecomeResidentMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (static_cast<int32_t>(msg->id) != static_cast<int32_t>(kMsgCutsceneEnded) || strategy->_becomeResident.alertHandle != kNoCutscene || strategy->subState != static_cast<int32_t>(kSubStateCutscene)) {
    return;
  }
  entityStrategyPinataAnimalIdBecomeResident_meSetSubState(strategy, kSubStateCheer);
}
DETIP_NATIVE(sub_82440DD0, entityStrategyPinataAnimalIdBecomeResidentMessage);

// meStartResidentMusic(strategy): the first time, for a player with fewer than two of the animal's kind as residents
// (auto player stat 3), the resident music plays and the ambient tune hears of it (event 6). Stage 1 passes the cue
// one argument early (its 1.0 volume among the integers); the call here is the one every other caller makes.
static void meStartResidentMusic(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(3, tag, player::playerInstGetCurrentPlayer()) > 1 || strategy->_becomeResident.residentTuneStarted != 0) {
    return;
  }
  scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(6);
  // The original also passes 0 in r10, which the request does not read.
  scene::sceneSfxUnitRequestPlay(app::appSceneGetSfx(actor->scene), &strategy->_becomeResident.residentTune, 0, nullptr, kCueAnimalResident, 0, nullptr, 1.0f);
  strategy->_becomeResident.residentTuneStarted = 1;
}
DETIP_NATIVE(sub_82440F30, meStartResidentMusic);

// entityStrategyPinataAnimalBecomeResident_Serialise(stream, resident): the BecomeResident strategy's state:
// investigateTimer, numCheersToDo, sentEndGameEvent, alertHandle, residentTuneStarted, sentAlerts.
int32_t entityStrategyPinataAnimalBecomeResident_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalBecomeResident_s* resident) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalBecomeResident_s));
  serialise::RWFloat(stream, &resident->investigateTimer, "investigateTimer");
  serialise::RWInt(stream, &resident->numCheersToDo, "numCheersToDo");
  serialise::RWBool(stream, &resident->sentEndGameEvent, "sentEndGameEvent");
  serialise::serialiseStreamRW_XuiHandleX(stream, &resident->alertHandle, "alertHandle");
  serialise::RWBool(stream, &resident->residentTuneStarted, "residentTuneStarted");
  serialise::RWBool(stream, &resident->sentAlerts, "sentAlerts");
  return 1;
}
DETIP_NATIVE(sub_82440FF8, entityStrategyPinataAnimalBecomeResident_Serialise);

}  // namespace detip::native::entity
