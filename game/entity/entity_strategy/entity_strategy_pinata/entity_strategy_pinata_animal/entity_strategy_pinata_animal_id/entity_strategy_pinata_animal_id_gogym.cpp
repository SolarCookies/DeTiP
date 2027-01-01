// entity_strategy_pinata_animal_id_gogym, native: the GoGym strategy: an animal goes to the gym to work out (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_gogym.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kMsgIsAvailable = 289;  // +4 the animals coming, +8 the animal, answered at +12

// The GoGym sub states.
constexpr uint32_t kSubStateReachedEntrance = 3;   // at the gym's entrance, going in (the Home strategy's states)
constexpr uint32_t kSubStateGiveUp = 40;            // disappointed, then something else
constexpr uint32_t kSubStateEnter = 47;
constexpr uint32_t kSubStateWaitToEnter = 58;
constexpr uint32_t kSubStateEntering = 76;
constexpr uint32_t kSubStateLeaving = 79;
constexpr uint32_t kSubStateWaitForGround = 85;
constexpr uint32_t kSubStateMoveToEntrance = 91;
constexpr uint32_t kSubStateWorkOut = 95;           // inside: the Home strategy's sub state 83
constexpr uint32_t kSubStateGymClosed = 105;        // disappointed after a minute's wait
constexpr uint32_t kSubStateScout = 127;            // scouting towards the gym
constexpr uint32_t kHomeSubStateInside = 83;
constexpr int32_t kHomeSubStateEntered = 56;        // what HomeEnterOrLeaveTickX leaves once the animal is in
constexpr uint32_t kHomeEnterGym = 2;               // entityStrategyPinataAnimalHomeEnterInit's mode for the gym

constexpr int32_t kStrategyIdGoGym = 1107;
constexpr int32_t kScoutModeGivenUp = 3;
constexpr uint32_t kInterruptsMoving = 0x10000080;  // handled one at a time while moving and scouting
constexpr interruptMask_s kInterruptsInside = {{0x10000BCB, 0x20000000}};  // 0x820E6E88: handled in the other sub states
constexpr int32_t kSceneIdGym = 3;                  // appScenePush: the gym's scene

constexpr uint32_t kBodyFirstVisit = 1139;
constexpr uint32_t kBodyCanEnterGym = 1107;
constexpr uint32_t kBodyOnGround = 1062;

constexpr float kGymClosedWait = 60.0f;  // 0x821611C0

// objMsg_e 289: whether a home (or the gym) takes the animal.
struct MsgIsAvailable_s {
  obj::objMsg_s header;
  uint32_t count;                   // +0x04 the animals coming
  Ptr<avatar::avatarInst_s> actor;  // +0x08
  uint32_t answer;                  // +0x0C
};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalIdGoGym_meSetSubState(strategy, subState);
}

}  // namespace

// entityStrategyPinataAnimalIdGoGymCanDo(strategy): 1 for a grown animal (+144), else 0.
float entityStrategyPinataAnimalIdGoGymCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.isMature != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245DF28, entityStrategyPinataAnimalIdGoGymCanDo);

// entityStrategyPinataAnimalIdGoGymIntendToDo(strategy): 1, the gym offered kept as the next target (the offer used
// up).
float entityStrategyPinataAnimalIdGoGymIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* gym = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_next.target = gym;
  return 1.0f;
}
DETIP_NATIVE(sub_8245DF50, entityStrategyPinataAnimalIdGoGymIntendToDo);

// entityStrategyPinataAnimalIdGoGymInit(strategy): the trip starts (sub state 91).
void entityStrategyPinataAnimalIdGoGymInit(entityStrategyPinataAnimalInst_s* strategy) {
  StopCrossingReluctantSurfaces(AnimalMind(strategy));
  strategy->_scout.mode = 0;
  SetSubState(strategy, kSubStateMoveToEntrance);
}
DETIP_NATIVE(sub_8245DF70, entityStrategyPinataAnimalIdGoGymInit);

// entityStrategyPinataAnimalIdGoGymRelease(strategy): the gym and the sub state forgotten.
void entityStrategyPinataAnimalIdGoGymRelease(entityStrategyPinataAnimalInst_s* strategy) {
  StopCrossingReluctantSurfaces(AnimalMind(strategy));
  strategy->_now.target = nullptr;
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8245DFC8, entityStrategyPinataAnimalIdGoGymRelease);

// meIsAvailable(strategy, home): 1 when the home (the gym, or GoMining's mine) answers that it is available to the
// animal (message 289, one animal coming).
int32_t meIsAvailable(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home) {
  MsgIsAvailable_s msg;
  obj::objMsgInit(&msg.header, kMsgIsAvailable);
  msg.actor = Actor(strategy);
  msg.count = 1;
  msg.answer = 0;
  SendToAvatar(home, &msg.header);
  return msg.answer != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824616F8, meIsAvailable);

// entityStrategyPinataAnimalIdGoGym_meSetSubState(strategy, subState): leaving the scouting (127) lets the animal
// cross reluctant surfaces again. 40 turns to the gym and is disappointed; 47 goes in (the Home strategy's enter); 91
// heads for the entrance and, once it is reached at once, waits there (58) or goes in (3); 95 works out inside (the
// Home strategy's 83, the gym as its home); 105 waits a minute and is disappointed; 127 scouts to a safe place in front
// of the gym, or picks something else on a first visit. A scout that cannot start gives up (40).
void entityStrategyPinataAnimalIdGoGym_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  for (;;) {
    actor::actorMindInst_s* mind = Mind(strategy);
    avatar::avatarInst_s* mindActor = mind->actor;
    if (strategy->subState == static_cast<int32_t>(kSubStateScout)) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 1);
    }
    strategy->subState = static_cast<int32_t>(subState);
    switch (subState) {
      case kSubStateGiveUp: {
        actor::actorMindGoalListClear(mind);
        avatar::avatarInst_s* gym = strategy->_now.target;
        if (gym != nullptr) {
          ml::mlVec pos;
          avatar::avatarPosGet(gym, &pos);
          support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
        }
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      }
      case kSubStateEnter:
        entityStrategyPinataAnimalHomeEnterInit(strategy, kHomeEnterGym, 0);
        return;
      case kSubStateMoveToEntrance:
        if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, strategy->_now.target, 0, 0, 1.0f) == 0) {
          return;
        }
        subState = strategy->_home.isFlyApproachingEntryTarget == 0 ? kSubStateReachedEntrance : kSubStateWaitToEnter;
        continue;
      case kSubStateWorkOut:
        strategy->_home.target = strategy->_now.target;
        entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateInside);
        return;
      case kSubStateGymClosed:
        AddLandAnywhere(mind, 3, kGymClosedWait, 0, 1);
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      case kSubStateScout: {
        if (BodyFlagAt(ActorBody(mindActor), kBodyFirstVisit) != 0) {
          DoSomething(strategy);
          return;
        }
        const float reach = BodyReach(Body(strategy)) * 2.0f;
        ml::mlVec pos;
        if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, 0, strategy->_now.target, 1, 0, 0.0f, reach) != 0) {
          SetUpScout(strategy, &pos, AggressionScoutRange(strategy));
          if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
            return;
          }
        }
        subState = kSubStateGiveUp;
        continue;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8245E778, entityStrategyPinataAnimalIdGoGym_meSetSubState);

// entityStrategyPinataAnimalIdGoGymTick(strategy): on the way (3, 40, 58, 105, 127) the common interrupts come first
// (any handled ends the tick), then the moving ones one at a time; inside the gym's mask is handled. Then: 3 moves to
// the gym and goes in when it is available, else gives up; with an interrupt it heads for the entrance again, a given
// up scout gives up, anything else scouts. 58 goes in once the goals ran out (when the body may and the gym is
// available), else gives up. 127 scouts and moves to the entrance once there. 40 and 105 pick something else once
// their goals ran out. 85 gives up on the ground. 79 and 76 run the Home strategy's enter or leave, 76 pushing the
// gym's scene and working out once in; 91 picks something else; the others run the enter or leave tick.
void entityStrategyPinataAnimalIdGoGymTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  int32_t interrupted = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance:
    case kSubStateGiveUp:
    case kSubStateWaitToEnter:
    case kSubStateGymClosed:
    case kSubStateScout:
      if (meHandleCommonInterrupts(strategy) != 0) {
        return;
      }
      interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsMoving);
      break;
    default:
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsInside);
      break;
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance: {
      avatar::avatarInst_s* gym = strategy->_now.target;
      if (gym == nullptr) {
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        SetSubState(strategy, meIsAvailable(strategy, strategy->_now.target) != 0 ? kSubStateEnter : kSubStateGiveUp);
        return;
      }
      if (interrupted != 0) {
        if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, strategy->_now.target, 0, 0, 1.0f) == 0) {
          return;
        }
        SetSubState(strategy, strategy->_home.isFlyApproachingEntryTarget != 0 ? kSubStateWaitToEnter : kSubStateReachedEntrance);
        return;
      }
      if (strategy->_scout.mode == kScoutModeGivenUp) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 0);
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      SetSubState(strategy, kSubStateScout);
      return;
    }
    case kSubStateWaitToEnter: {
      avatar::avatarInst_s* gym = strategy->_now.target;
      if (gym == nullptr) {
        strategy->subState = kSubStateGiveUp;
        return;
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlagAt(ActorBody(actor), kBodyCanEnterGym) == 0 || meIsAvailable(strategy, gym) == 0) {
        strategy->subState = kSubStateGiveUp;
        return;
      }
      entityStrategyPinataAnimalHomeEnterInit(strategy, kHomeEnterGym, 0);
      return;
    }
    case kSubStateScout: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        return;
      }
      SetSubState(strategy, strategy->_now.target != nullptr && result != 0 ? kSubStateMoveToEntrance : kSubStateGiveUp);
      return;
    }
    case kSubStateGiveUp:
    case kSubStateGymClosed:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    case kSubStateWaitForGround:
      if (BodyFlagAt(ActorBody(actor), kBodyOnGround) == 0) {
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      strategy->subState = kSubStateGiveUp;
      return;
    case kSubStateLeaving:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) != 0) {
        DoSomething(strategy);
      }
      return;
    case kSubStateEntering: {
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) == 0 || strategy->subState != kHomeSubStateEntered) {
        return;
      }
      const auto* params = reinterpret_cast<const GoGymParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGoGym));
      app::appScenePush(actor->scene, params->sceneLabel, kSceneIdGym, 1, 0, 1, 0);
      SetSubState(strategy, kSubStateWorkOut);
      return;
    }
    case kSubStateMoveToEntrance:
      DoSomething(strategy);
      return;
    default:
      entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
      return;
  }
}
DETIP_NATIVE(sub_8245E018, entityStrategyPinataAnimalIdGoGymTick);

}  // namespace detip::native::entity
