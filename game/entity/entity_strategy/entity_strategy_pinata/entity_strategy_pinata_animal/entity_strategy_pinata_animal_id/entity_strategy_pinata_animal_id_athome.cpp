// entity_strategy_pinata_animal_id_athome, native: the AtHome strategy (with LeaveHome's CanDo): an animal resting in
// its home.


#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateAtHome = 75;
constexpr int32_t kSubStateLeaving = 85;
constexpr int32_t kSubStateWaiting = 96;
constexpr int32_t kSubStateWaitingToo = 134;
constexpr int32_t kStrategyLeaveHome = 1136;
constexpr int32_t kStrategyAfterLeaving = 1083;  // requested when an interrupt sends the animal out
constexpr uint32_t kInterruptsLeave = 0x10000040;  // a directed command
constexpr uint32_t kInterruptsWake = 0x10001000;
constexpr uint32_t kMsgGetHome = 536;

// The body flags of this file, by their guest offset.
constexpr uint32_t kBodyAtHome = 1051;
constexpr uint32_t kBodyHeldAtHome = 1078;    // set: the rest flag below is cleared
constexpr uint32_t kBodyResting = 1159;
constexpr uint32_t kBodyFlag1124 = 1124;
constexpr uint32_t kBodyFlag1125 = 1125;

// objMsg_e 536: the animal's home is asked for (+4 answered).
struct entityMsgGetHome_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> home;
};

// A rest (a Wait goal) of 3 to 7 seconds.
void AddShortRest(actor::actorMindInst_s* mind) {
  AddWaitGoal(mind, 3.0f, 7.0f);
}

}  // namespace

// entityStrategyPinataAnimalIdLeaveHomeCanDo(strategy): 0 for a garden family helper, else 1.
float entityStrategyPinataAnimalIdLeaveHomeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  const uint32_t helper = support::supportPinataTagIsGardenFamilyHelper(Actor(strategy)->_pinata.tag);
  return helper != 0 ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_8243FB00, entityStrategyPinataAnimalIdLeaveHomeCanDo);

// entityStrategyPinataAnimalIdAtHomeIntendToDo(strategy): 1 while the body is at home (+1051), else 0; the mind's
// remembered home kept as the next target.
float entityStrategyPinataAnimalIdAtHomeIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_next.target = AnimalMind(actor)->memoryHome;
  return BodyFlag(actor, kBodyAtHome) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8243FB50, entityStrategyPinataAnimalIdAtHomeIntendToDo);

// entityStrategyPinataAnimalIdAtHomeInit(strategy): the animal turns round (yaw plus pi) and rests (a Wait goal, 30 to
// 60 seconds) in the home it was offered.
void entityStrategyPinataAnimalIdAtHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);
  rotation.y += ml::kPi;
  avatar::avatarRotSetPYR(actor, &rotation);
  AddWaitGoal(mind, 30.0f, 60.0f);
  BodyFlag(body, kBodyFlag1124) = 0;
  BodyFlag(body, kBodyFlag1125) = 0;
  avatar::avatarInst_s* home = strategy->_now.target;
  strategy->_trample.enabledMask = 0;
  strategy->_home.target = home;
  strategy->subState = kSubStateAtHome;
}
DETIP_NATIVE(sub_8243FB88, entityStrategyPinataAnimalIdAtHomeInit);

// entityStrategyPinataAnimalIdAtHomeRelease(strategy): the stats record's +1308 timer taken again into the trample
// mask word (without a record the original reads guest address 0; natively 0).
void entityStrategyPinataAnimalIdAtHomeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  stats::statsActorCommon_s* stats = ActorStats(Actor(strategy));
  if (stats != nullptr) {
    strategy->_trample.enabledMask = static_cast<int32_t>(*stats::statsActorCommonGetRestTimer(stats));
    return;
  }
  strategy->_trample.enabledMask = 0;
}
DETIP_NATIVE(sub_8243FC20, entityStrategyPinataAnimalIdAtHomeRelease);

// entityStrategyPinataAnimalIdAtHomeMessage(strategy, msg): a request for the animal's home (536) is answered.
void entityStrategyPinataAnimalIdAtHomeMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (static_cast<int32_t>(msg->id) != static_cast<int32_t>(kMsgGetHome)) {
    return;
  }
  actor::AsMsg<entityMsgGetHome_s>(msg)->home = strategy->_now.target;
}
DETIP_NATIVE(sub_8243FF68, entityStrategyPinataAnimalIdAtHomeMessage);

// entityStrategyPinataAnimalIdAtHomeTick(strategy): a directed command sends the animal out of its home (LeaveHome,
// then strategy 1083 asked for next); being woken makes it wait. At home (75) it rests while not held there (body +1078
// clears +1159) and waits once its parent is no longer at home; leaving (85) it tells itself it left its home (490,
// then emotion 21, 517) and picks something else; waiting (96, 134) it leaves when it can, resting meanwhile.
void entityStrategyPinataAnimalIdAtHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t directed = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsLeave);
  const int32_t woken = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsWake);
  if (directed != 0 && TryToDo(strategy, kStrategyLeaveHome) != 0) {
    strategy->_selector.priorityNextStrategy = kStrategyAfterLeaving;
    return;
  }
  if (woken != 0) {
    actor::actorMindGoalListClear(mind);
    strategy->subState = kSubStateWaiting;
    strategy->_home.mustLandAfterExit = 1;
  }
  entityStrategyPinataAnimalHomeAtHomeTickX(strategy);
  switch (strategy->subState) {
    case kSubStateAtHome: {
      actor::actorBodyInst_s* body = ActorBody(actor);
      if (BodyFlag(body, kBodyHeldAtHome) != 0) {
        BodyFlag(body, kBodyResting) = 0;
        return;
      }
      if (BodyFlag(body, kBodyResting) != 0) {
        return;
      }
      actor::actorMindGoalListClear(mind);
      AddShortRest(mind);
      if (entityStrategyPinataAnimalParentIsAtHome(strategy) == 0) {
        strategy->subState = kSubStateWaiting;
      }
      return;
    }
    case kSubStateLeaving: {
      support::supportPinataMsg_Send_SetScared(actor, nullptr, nullptr, 1, 5.0f);
      entityMsgSetEmotion_s emotion;
      obj::objMsgInit(&emotion.header, kMsgSetEmotion);
      emotion.emotion = 21;
      emotion.amount = 32000;
      SendToAvatar(actor, &emotion.header);
      strategy->subState = 0;
      DoSomething(strategy);
      return;
    }
    case kSubStateWaiting:
    case kSubStateWaitingToo:
      if (GoalListEmpty(mind) && TryToDo(strategy, kStrategyLeaveHome) == 0) {
        AddShortRest(mind);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8243FC60, entityStrategyPinataAnimalIdAtHomeTick);

}  // namespace detip::native::entity
