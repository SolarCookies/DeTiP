// entity_strategy_pinata_animal_id_wretched, native: an animal made wretched by its treatment.

#include <bit>
#include <cstddef>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_region_types.h"
#include "ml/ml_rnd.h"
#include "ml/ml_rsqrt.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kStrategyWretched = 1239;
constexpr int32_t kStrategyExit = 1096;

constexpr uint32_t kStateAnimal = 3;
constexpr uint32_t kStateHiredHelp = 95;
constexpr uint32_t kStateTrapped = 127;
constexpr uint32_t kStateSulk = 151;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyLeaving = 1133;
constexpr uint32_t kBodyHelperQuit = 1157;
constexpr uint32_t kBodyHelperUnavailable = 1159;

constexpr int32_t kTagCharacter = 383;   // the game event character of an animal or helper leaving
constexpr uint32_t kLineHelperQuits = 78;
constexpr uint32_t kMsgHelperQuits = 328;  // +4 the helper
constexpr uint32_t kRegionPerimeter = 3;
constexpr uint32_t kHealthReasonLeft = 9;
constexpr uint32_t kNameArgLength = 36;
constexpr uint32_t kNone = 0xFFFFFFFFu;

constexpr float kSecondsPerHour = 3600.0f;  // 0x8216144C
constexpr float kAwayDistance = 100.0f;     // 0x8215C72C
constexpr float kPercent = 0.01f;           // 0x820E62A4
constexpr float kLeftHealth = 0.25f;        // 0x8212F904

static_assert(offsetof(WretchedParams_s, blockTime) == 84);

// The message a helper that quits sends everyone in the scene (328).
struct MsgHelperQuits_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> helper;
};

// The garden of the actor's scene (its pinata workspace's).
garden::gardenMain_s* SceneGarden(avatar::avatarInst_s* actor) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene));
}

// meLeave(strategy): a wretched animal gives up on the garden: it is no longer resident, its body flagged leaving
// (+1133), and it exits (strategy 1096), or when it cannot its health drops to a quarter. The game event of an animal
// leaving (character 383) is sent with its name (the name the player gave it, else its species).
void meLeave(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
  avatar::avatarInst_s* actor = body->actor;
  support::supportPinataMsg_Send_SetResident(actor, 0, 1);
  BodyFlag(body, kBodyLeaving) = 1;
  if (TryToDo(strategy, kStrategyExit) == 0) {
    support::supportPinataMsg_Send_SetHealth(actor, kLeftHealth, kHealthReasonLeft, 0);
  }
  // The original builds the argument list inline (a 20 byte allocation made a dsList2 of 4 byte blocks, 3 at a time):
  // uiLocTextArgListInit's list.
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(JuiceOf(actor));
  if (name != nullptr) {
    ui::uiLocTextArgListAddTextArg(args, name, kNameArgLength);
  } else {
    ui::uiLocTextArgListAddTagNameArg(args, actor->_pinata.tag);
  }
  game::gameEventSendCharacterFromTableEx(kTagCharacter, 0, kNone, actor, actor, 0, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_824A6458, meLeave);

// meTrapped(strategy): the surface costs put back with boundaries avoided, and the animal is trapped (sub state 127).
void meTrapped(entityStrategyPinataAnimalInst_s* strategy) {
  AdjustSurfaceCosts(Mind(strategy), 0);
  entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, kStateTrapped);
}
DETIP_NATIVE(sub_824A6568, meTrapped);

// Sub state 3: the sulk's length (the parameters' game hours in seconds), whether the animal leaves (by its wretched
// time as a chance), then it walks out of the perimeter, looking back from 100 beyond where it stands; trapped when it
// cannot.
void LeaveGarden(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, garden::gardenMain_s* garden, const WretchedParams_s* params) {
  const pinata::pinataClockState_s* clock = garden::gardenMainGetClockState(garden);
  const float hours = params->sulkHours / pinata::pinataClockStateGetGameHoursPerSecond(clock);
  entityStrategyPinataAnimalWretched_s& wretched = strategy->_wretched;
  wretched.mopeTimer = hours * kSecondsPerHour;
  wretched.leaving = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), wretched.leaveChance * kPercent) ? 1u : 0u;
  actor::actorMindGoalListClear(mind);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  if (entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy) == 0) {
    meTrapped(strategy);
    return;
  }
  wretched.vecInsideGarden = {};
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  wretched.vecOutsideGarden = pos + pos * ml::mlFastInvSqrt(LengthSq(pos)) * kAwayDistance;
}

// Sub state 151: the animal looks away from the garden (or at it, by chance as its wretched time) and sulks for a wait
// between the parameters' game hours, looking disappointed.
void Sulk(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, garden::gardenMain_s* garden, const WretchedParams_s* params) {
  entityStrategyPinataAnimalWretched_s& wretched = strategy->_wretched;
  const bool away = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), wretched.leaveChance);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, away ? &wretched.vecOutsideGarden : &wretched.vecInsideGarden, 0);
  const pinata::pinataClockState_s* clock = garden::gardenMainGetClockState(garden);
  const float most = params->sulkWaitMost;
  const float least = params->sulkWaitLeast;
  const float perHour = 1.0f / pinata::pinataClockStateGetGameHoursPerSecond(clock);
  const float mostSeconds = (most * perHour) * kSecondsPerHour;
  const float leastSeconds = (least * perHour) * kSecondsPerHour;
  AddWaitGoal(mind, leastSeconds, mostSeconds);
  AddTransitionThenStand(mind, kTransitionDisappoint);
}

// Sub state 95: hired help quits (no longer available, its workplace abilities taken, everyone told); an animal that
// decided to leave leaves, any other has the strategy blocked for the parameters' time and picks something else.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, const WretchedParams_s* params) {
  if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) != 0) {
    actor::actorBodyInst_s* body = ActorBody(actor);
    BodyFlag(body, kBodyHelperUnavailable) = 1;
    support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
    support::supportPinataHelperSetWorkplaceAbilities(actor, 0);
    BodyFlag(body, kBodyHelperQuit) = 1;
    MsgHelperQuits_s msg;
    obj::objMsgInit(&msg.header, kMsgHelperQuits);
    msg.helper = actor;
    scene::sceneObjMsgSendToAllInScene(actor->scene, &msg.header);
    game::gameEventSendCharacterFromTable(kTagCharacter, kLineHelperQuits, actor, nullptr, nullptr, 1);
    game_event::gameEventNetSyncSendCharacterEvent(kNone, kTagCharacter, kLineHelperQuits, actor, 0, 0);
    return;
  }
  if (strategy->_wretched.leaving != 0) {
    meLeave(strategy);
    return;
  }
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyWretched, params->blockTime);
  DoSomething(strategy);
}

// The scout run to the trapped animal's way out: its target by aggression level, urgency 1, to pos (a kind other
// than 0 marks the escape's obstructions considered).
int32_t ScoutTo(entityStrategyPinataAnimalInst_s* strategy, int32_t target, int32_t kind, const ml::mlVec* pos) {
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  scout.urgency = 1.0f;
  scout.attemptsRemaining = target;
  if (kind != 0) {
    strategy->_escape.hasConsideredObstructions = 1;
  }
  scout.blockageCriteria = kind;
  scout.mode = 0;
  scout.destinationWp = *pos;
  return entityStrategyPinataAnimalScout_meSetMode(strategy, 1);
}

// Sub state 127: trapped inside the perimeter, the animal scouts its way out to a point on the perimeter (the region
// clipped by its clearance plus one), first one way (kind 0) then the other (kind 2); it sulks when neither works.
void Trapped(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
  const int32_t target = static_cast<int32_t>(strategy->_table.aggressionScouts[level]);
  ml::mlVec from;
  ml::mlVec out;
  avatar::avatarPosGet(actor, &from);
  if (entityStrategyPinataAnimalGardenGetPosInPerimeter(actor, &from, &out, 0) != 0) {
    garden::gardenRegionClipOffset(ActorGarden(actor), kRegionPerimeter, &out, actor->_pathObject.pathObject->pathingRadius + 1.0f);
    if (ScoutTo(strategy, target, 0, &out) != 0 || ScoutTo(strategy, target, 2, &out) != 0) {
      return;
    }
  }
  entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, kStateSulk);
}

}  // namespace

// entityStrategyPinataAnimalIdWretchedInit(strategy): hired help and animals start in their own states.
void entityStrategyPinataAnimalIdWretchedInit(entityStrategyPinataAnimalInst_s* strategy) {
  const uint32_t hired = support::supportPinataTagIsHiredHelp(Actor(strategy)->_pinata.tag);
  entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, hired != 0 ? kStateHiredHelp : kStateAnimal);
}
DETIP_NATIVE(sub_824A5918, entityStrategyPinataAnimalIdWretchedInit);

// entityStrategyPinataAnimalIdWretchedRelease(strategy): the sub state cleared, reluctant surfaces avoided again, and
// the parameters' added time (+68) added to the wretched time (the chance to leave).
void entityStrategyPinataAnimalIdWretchedRelease(entityStrategyPinataAnimalInst_s* strategy) {
  const WretchedParams_s* params = ParamsGet<WretchedParams_s>(strategy, kStrategyWretched);
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = 0;
  if (reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
  // The word converts as an unsigned 64 bit integer (the original loads it zero extended), then rounds to float.
  const float time = static_cast<float>(params->wretchedTimeAdded);
  strategy->_wretched.leaveChance += time;
}
DETIP_NATIVE(sub_824A5960, entityStrategyPinataAnimalIdWretchedRelease);

// entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, subState): 3 leaves the garden, 95 gives up, 127 is
// trapped, 151 sulks.
void entityStrategyPinataAnimalIdWretched_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  const WretchedParams_s* params = ParamsGet<WretchedParams_s>(strategy, kStrategyWretched);
  garden::gardenMain_s* garden = SceneGarden(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateAnimal:
      LeaveGarden(strategy, actor, mind, garden, params);
      return;
    case kStateHiredHelp:
      GiveUp(strategy, actor, params);
      return;
    case kStateTrapped:
      Trapped(strategy, actor);
      return;
    case kStateSulk:
      Sulk(strategy, mind, garden, params);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A5D88, entityStrategyPinataAnimalIdWretched_meSetSubState);

// entityStrategyPinataAnimalIdWretchedTick(strategy): a happy enough animal stops being wretched (the strategy blocked
// for a second). 3 walks out of the garden and sulks there (trapped when it cannot); 127 scouts its way out (sulking
// once there with a target, giving up otherwise); 151 sulks until its time runs out (then gives up, 95), sulking again
// as its goals run out; 95 picks something else to do.
void entityStrategyPinataAnimalIdWretchedTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (entityBodyPinataHappyMeterGetMode(reinterpret_cast<entityBodyPinataInst_s*>(ActorBody(actor))) != 0) {
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyWretched, 1.0f);
    DoSomething(strategy);
    return;
  }
  uint32_t reached = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateAnimal:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, kStateSulk);
      } else {
        meTrapped(strategy);
      }
      return;
    case kStateHiredHelp:
      DoSomething(strategy);
      return;
    case kStateTrapped:
      if (entityStrategyPinataAnimalScoutTick(strategy, &reached) == 0) {
        return;
      }
      entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, strategy->_now.target != nullptr && reached != 0 ? kStateSulk : kStateHiredHelp);
      return;
    case kStateSulk:
      if (std::bit_cast<uint32_t>(strategy->_wretched.mopeTimer) != 0) {
        const float timer = CountDown(strategy->_wretched.mopeTimer, actor->_timer.secs);
        strategy->_wretched.mopeTimer = timer;
        if (timer == 0.0f) {
          entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, kStateHiredHelp);
          return;
        }
      }
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdWretched_meSetSubState(strategy, kStateSulk);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A59E0, entityStrategyPinataAnimalIdWretchedTick);

}  // namespace detip::native::entity
