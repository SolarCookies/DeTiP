// entity_strategy_pinata_animal_id_helperinteractwithanimal, native: the HelperInteractWithAnimal strategy: a helper
// deals with an animal it was sent to.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/table/table_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kMsgHelperGone = 591;
constexpr uint32_t kMsgAnimalStatus = 590;  // +4 the status

// The sub states.
constexpr int32_t kSubStateRestart = 1;
constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateStart = 90;
constexpr int32_t kSubStateReact = 119;
constexpr int32_t kSubStateFace = 140;
constexpr int32_t kSubStateWaitLong = 154;
constexpr int32_t kSubStateFinish = 155;
constexpr int32_t kSubStatePause = 156;

// The animal's statuses (message 590): done, the moods and the responses.
constexpr uint32_t kStatusDone = 2;
constexpr uint32_t kStatusFinished = 3;
constexpr uint32_t kStatusFaced = 4;
constexpr int32_t kMoodPlain = 1;
constexpr int32_t kResponseNone = 1;

constexpr float kFaceSeconds = 3.0f;      // 0x8212B3DC
constexpr float kWaitLongSeconds = 7.0f;  // 0x82161188
constexpr float kFinishSeconds = 20.0f;   // 0x8215C718
constexpr float kPauseSeconds = 10.0f;    // 0x8210A9F4

// The helper's reaction to each mood roll (0x820E6E54): shrug, cheer, scare, stamp, a fist. The word after the table
// (the guest's next data) is the sixth, which a roll past the weights' total reads.
constexpr uint32_t kReactions[] = {10, 5, 11, 12, 13, 0x10000BDB};
constexpr uint32_t kMoods = 5;

// The helper's status of the interaction told to the animal.
void TellStatus(entityStrategyPinataAnimalInst_s* strategy, uint32_t status) {
  support::supportPinataMsg_Send_InteractionStatus(strategy->_helperInteractWithAnimal.animalInteracting, status);
}

}  // namespace

// meSelectReaction(actor, mood): the helper's reaction to the animal's mood (5 to 9, any other as 9): a roll of 1 to
// 100 against the mood's five weights in the pinata workspace's interact helper response table, the first reaction
// whose running total reaches it. Retail quirk: when the weights total less than the roll it reads the word after the
// table.
static uint32_t meSelectReaction(avatar::avatarInst_s* actor, uint32_t mood) {
  const table::tableInteractWeights_s* weightsTable = scene::appSceneGetPinataTables(actor->scene)->interactHelperResponse;
  const float unit = actor::RandomUnit();
  const uint32_t row = mood - 5 <= 4 ? mood - 5 : 4u;
  const uint32_t roll = static_cast<uint32_t>(static_cast<int32_t>(unit * 100.0f + 1.0f));
  const uint8_t* entry = weightsTable->rows[row].weights;
  uint32_t weights[kMoods];
  for (uint32_t i = 0; i < kMoods; ++i) {
    weights[i] = entry[i];
  }
  uint32_t total = 0;
  uint32_t reaction = 0;
  while (true) {
    total += weights[reaction];
    if (!(roll > total)) {
      break;
    }
    ++reaction;
    if (reaction >= kMoods) {
      break;
    }
  }
  return kReactions[reaction];
}
DETIP_NATIVE(sub_8246B970, meSelectReaction);

// entityStrategyPinataAnimalIdHelperInteractWithAnimalCanDo(strategy): 1 for a helper in the garden with an animal
// offered, else 0.
float entityStrategyPinataAnimalIdHelperInteractWithAnimalCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (ActorBodyFlags(Actor(strategy))[kFlagInGarden] == 0 || strategy->_helperInteractWithAnimal.animalWaiting == nullptr) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8246B098, entityStrategyPinataAnimalIdHelperInteractWithAnimalCanDo);

// entityStrategyPinataAnimalIdHelperInteractWithAnimalInit(strategy): the offered animal taken, the interaction set up
// (the mood, the reaction and the response the plain ones) and started (sub state 90).
void entityStrategyPinataAnimalIdHelperInteractWithAnimalInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalHelperInteractWithAnimal_s& interact = strategy->_helperInteractWithAnimal;
  avatar::avatarInst_s* animal = interact.animalWaiting;
  interact.animalAction = kMoodPlain;
  interact.animalWaiting = nullptr;
  interact.helperReaction = 1;
  interact.animalInteracting = animal;
  interact.animalReaction = kResponseNone;
  entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_8246B0D0, entityStrategyPinataAnimalIdHelperInteractWithAnimalInit);

// entityStrategyPinataAnimalIdHelperInteractWithAnimalExitInterrupted(strategy): the animal told the helper is gone
// (message 591); the strategy ends (48).
void entityStrategyPinataAnimalIdHelperInteractWithAnimalExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgHelperGone);
  actor::SendMsg(strategy->_helperInteractWithAnimal.animalInteracting, &msg);
  strategy->subState = kSubStateInterrupted;
}
DETIP_NATIVE(sub_8246B5C8, entityStrategyPinataAnimalIdHelperInteractWithAnimalExitInterrupted);

// entityStrategyPinataAnimalIdHelperInteractWithAnimalTick(strategy): without its animal the helper does something
// else. It looks at the animal (unless just started) and goes from the start to the finish wait; then reacts to the
// animal's mood until the mood is the plain one (1), waits for the animal's response, and faces it once it is done,
// telling it status 4 and pausing before the next reaction. Done (43) it picks something else.
void entityStrategyPinataAnimalIdHelperInteractWithAnimalTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalHelperInteractWithAnimal_s& interact = strategy->_helperInteractWithAnimal;
  avatar::avatarInst_s* animal = interact.animalInteracting;
  actor::actorMindInst_s* mind = Mind(strategy);
  if (animal == nullptr) {
    DoSomething(strategy);
    return;
  }
  if (strategy->subState != kSubStateStart) {
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, animal);
  }
  const auto setSubState = [strategy](int32_t subState) { entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState(strategy, static_cast<uint32_t>(subState)); };
  const auto doneWhenIdle = [&] {
    if (GoalListEmpty(mind)) {
      setSubState(kSubStateDone);
    }
  };
  switch (strategy->subState) {
    case kSubStateRestart:
    case kSubStateDone:
      DoSomething(strategy);
      break;
    case kSubStateStart:
      setSubState(kSubStateFinish);
      break;
    case kSubStateReact:
      if (GoalListEmpty(mind)) {
        setSubState(kSubStateWaitLong);
      }
      break;
    case kSubStateFace:
      if (GoalListEmpty(mind)) {
        TellStatus(strategy, kStatusFaced);
        setSubState(kSubStatePause);
      }
      break;
    case kSubStateWaitLong:
      if (interact.animalReaction == kResponseNone) {
        doneWhenIdle();
      } else {
        setSubState(kSubStateDone);
      }
      break;
    case kSubStateFinish:
      if (interact.hasAnimalApproached != 0) {
        setSubState(kSubStateFace);
      } else {
        doneWhenIdle();
      }
      break;
    case kSubStatePause:
      if (interact.animalAction == kMoodPlain) {
        doneWhenIdle();
      } else {
        setSubState(kSubStateReact);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8246B0F8, entityStrategyPinataAnimalIdHelperInteractWithAnimalTick);

// entityStrategyPinataAnimalIdHelperInteractWithAnimalMessage(strategy, msg): the animal going away (160, 316, 317)
// is forgotten; its status (590) records that it is done, its mood or its response; the helper told it is gone (591)
// starts over (sub state 1).
void entityStrategyPinataAnimalIdHelperInteractWithAnimalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  entityStrategyPinataAnimalHelperInteractWithAnimal_s& interact = strategy->_helperInteractWithAnimal;
  const uint32_t id = msg->id;
  if (id == 316 || id == 317) {
    if (interact.animalInteracting == MsgAvatar(msg)) {
      interact.animalInteracting = nullptr;
    }
    return;
  }
  if (id == 160) {
    if (interact.animalInteracting != nullptr && MsgAvatar(msg) == interact.animalInteracting) {
      interact.animalInteracting = nullptr;
    }
    return;
  }
  if (id == kMsgAnimalStatus) {
    const uint32_t status = reinterpret_cast<entityStrategyMsgWord_s*>(msg)->value;
    if (status == kStatusDone) {
      interact.hasAnimalApproached = 1;
    } else if (status >= 5 && status <= 9) {
      interact.animalAction = static_cast<int32_t>(status);
    } else if (status >= 14 && status <= 18) {
      interact.animalReaction = static_cast<int32_t>(status);
    }
    return;
  }
  if (id == kMsgHelperGone) {
    entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState(strategy, kSubStateRestart);
  }
}
DETIP_NATIVE(sub_8246B4C0, entityStrategyPinataAnimalIdHelperInteractWithAnimalMessage);

// entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState(strategy, subState): leaving the reaction tells
// the animal the reaction. React picks one for the animal's mood and plays it; Face turns to the animal for 3
// seconds; WaitLong stands for 7 seconds; Finish stands for 20 seconds and tells the animal status 3; Pause waits 10
// seconds.
void entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalHelperInteractWithAnimal_s& interact = strategy->_helperInteractWithAnimal;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState == kSubStateReact && interact.animalInteracting != nullptr) {
    TellStatus(strategy, static_cast<uint32_t>(interact.helperReaction));
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateReact: {
      actor::actorMindGoalListClear(mind);
      const uint32_t reaction = meSelectReaction(actor, static_cast<uint32_t>(interact.animalAction));
      interact.helperReaction = static_cast<int32_t>(reaction);
      entityStrategyPinataAnimalIdHelperInteractWithAnimal_meGoToStateForAction(mind, reaction);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      break;
    }
    case kSubStateFace:
      actor::actorMindGoalListClear(mind);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, interact.animalInteracting, kFaceSeconds);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      break;
    case kSubStateWaitLong:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, kGoalGetStanding);
      AddWaitSeconds(mind, kWaitLongSeconds);
      break;
    case kSubStateFinish:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, kGoalGetStanding);
      AddWaitSeconds(mind, kFinishSeconds);
      TellStatus(strategy, kStatusFinished);
      break;
    case kSubStatePause:
      AddWaitSeconds(mind, kPauseSeconds);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8246B628, entityStrategyPinataAnimalIdHelperInteractWithAnimal_meSetSubState);

// entityStrategyPinataAnimalIdHelperInteractWithAnimal_meGoToStateForAction(mind, action): the reaction played: 5
// cheer, 10 shrug, 11 scare, 12 stamp, 13 shake a fist.
void entityStrategyPinataAnimalIdHelperInteractWithAnimal_meGoToStateForAction(actor::actorMindInst_s* mind, uint32_t action) {
  switch (action) {
    case 5:
      AddTransitionGoal(mind, kTransitionCheer);
      break;
    case 10:
      AddTransitionGoal(mind, kTransitionShrug);
      break;
    case 11:
      AddTransitionGoal(mind, kTransitionScare);
      break;
    case 12:
      AddTransitionGoal(mind, kTransitionStamp);
      break;
    case 13:
      AddTransitionGoal(mind, kTransitionShakeFist);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8246B888, entityStrategyPinataAnimalIdHelperInteractWithAnimal_meGoToStateForAction);

}  // namespace detip::native::entity
