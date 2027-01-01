// entity_strategy_pinata_animal_id_dastardosrewardpests, native: the DastardosRewardPests strategy: Dastardos goes to
// the pests that did harm and rewards them.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateApproach = 3;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateReward = 66;

constexpr float kFaceTolerance = 5.0f;  // 0x820E6E90

constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarSmashed = 316;
constexpr uint32_t kMsgAvatarRemoved = 317;

// objMsg_e 160, 316 and 317: an avatar goes away.
struct entityMsgAvatarGone_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// The first node of the controller's pests to reward (+456), null without a controller or pests.
entityStrategyDastardosNode_s* PestsToReward(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  scene::sceneControl_s* controller = DastardosController(workspace);
  return controller != nullptr ? scenecontrol::entitySceneControlPinataDastardosGetFirstPestToReward(controller) : nullptr;
}

avatar::avatarInst_s* NextPest(entityStrategyPinataAnimalInst_s* strategy) {
  return scenecontrol::entitySceneControlPinataDastardosGetNextPestWithinRange(Dastardos(Actor(strategy)));
}

// The pest rewarded: its node moved from the list to reward to the end of the rewarded list, stamped with the
// controller's time. Retail quirk: a pest not on the list moves the node at guest address 0; here only the workspace's
// pest is cleared.
void MovePestToRewarded(scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  Ptr<avatar::avatarInst_s>* pest = scenecontrol::entitySceneControlPinataDastardosWorkspaceGetRewardedPest(workspace);
  entityStrategyDastardosNode_s* found = nullptr;
  for (entityStrategyDastardosNode_s* node = PestsToReward(workspace); node != nullptr; node = node->next) {
    if (node->avatar == *pest) {
      found = node;
      break;
    }
  }
  if (found != nullptr) {
    scene::sceneControl_s* controller = DastardosController(workspace);
    entityStrategyDastardosNode_s* prev = found->prev;
    if (prev != nullptr) {
      prev->next = found->next;
    }
    entityStrategyDastardosNode_s* next = found->next;
    if (next != nullptr) {
      next->prev = found->prev;
    }
    found->prev = nullptr;
    found->next = nullptr;
    found->rewardedTime = *scenecontrol::entitySceneControlPinataDastardosGetTime(controller);
    entityStrategyDastardosNode_s* last = scenecontrol::entitySceneControlPinataDastardosGetPestsRewardedSentinel(controller);
    while (last->next != nullptr) {
      last = last->next;
    }
    last->next = found;
    found->prev = last;
    found->next = nullptr;
  }
  *pest = nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosRewardPestsTick(strategy): a pest gone away hands Dastardos back to his ai. A
// pest no longer on the list ends the reward (43). 3 walks to the first pest (ending when it changed or the walk
// failed) and rewards it (66) once his goals ran out; 66 moves the pest to the rewarded list and ends; 43 hands him
// back to his ai.
void entityStrategyPinataAnimalIdDastardosRewardPestsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  entityStrategyPinataAnimalDastardosRewardPests_s& state = strategy->_dastardosRewardPests;
  if (state.doSomethingElse != 0) {
    state.doSomethingElse = 0;
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
    return;
  }
  bool listed = false;
  for (const entityStrategyDastardosNode_s* node = PestsToReward(workspace); node != nullptr; node = node->next) {
    if (node->avatar == state.pestToBeRewarded) {
      listed = true;
      break;
    }
  }
  if (!listed) {
    strategy->subState = static_cast<int32_t>(kSubStateDone);
  }
  const int32_t subState = strategy->subState;
  if (subState == static_cast<int32_t>(kSubStateApproach)) {
    if (*scenecontrol::entitySceneControlPinataDastardosWorkspaceGetRewardedPest(workspace) != FirstOf(PestsToReward(workspace))) {
      strategy->subState = static_cast<int32_t>(kSubStateDone);
    }
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
      return;
    }
    if (reached == 0) {
      strategy->subState = static_cast<int32_t>(kSubStateDone);
      return;
    }
    if (GoalListEmpty(ActorMind(actor))) {
      entityStrategyPinataAnimalIdDastardosRewardPests_meSetSubState(strategy, kSubStateReward);
    }
  } else if (subState == static_cast<int32_t>(kSubStateDone)) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
  } else if (subState == static_cast<int32_t>(kSubStateReward)) {
    MovePestToRewarded(workspace);
    strategy->subState = static_cast<int32_t>(kSubStateDone);
  }
}
DETIP_NATIVE(sub_8244A670, entityStrategyPinataAnimalIdDastardosRewardPestsTick);

// entityStrategyPinataAnimalIdDastardosRewardPests_meSetSubState(strategy, subState): 3 takes the first pest to reward
// and walks up to it (willing to cross boundaries, not starting quickly), then turns to face it and goes back to the state
// before the turn; 66 points and laughs at it and waits until he stands.
void entityStrategyPinataAnimalIdDastardosRewardPests_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateApproach) {
    avatar::avatarInst_s* pest = FirstOf(PestsToReward(workspace));
    Ptr<avatar::avatarInst_s>* rewarded = scenecontrol::entitySceneControlPinataDastardosWorkspaceGetRewardedPest(workspace);
    *rewarded = pest;
    ml::mlVec pos;
    avatar::avatarPosGet(pest, &pos);
    entityStrategyPinataAnimalMoveContext_s move;
    WalkContext(&move, strategy);
    move.isWillingToCrossBoundaries = 1;
    move.startMovingQuickly = 0;
    entityStrategyPinataAnimalMoveToActorX(&move, *rewarded);
    auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
    AddTransitionGoal(mind, kTransitionPopState);
    turn->extra.tolerance = kFaceTolerance;
    turn->extra.targetPosition = pos;
  } else if (subState == kSubStateReward) {
    AddTransitionGoal(mind, kTransitionPointAndLaugh);
    AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
  }
}
DETIP_NATIVE(sub_8244A868, entityStrategyPinataAnimalIdDastardosRewardPests_meSetSubState);

// entityStrategyPinataAnimalIdDastardosRewardPestsCanDo(strategy): always 0 (the original reads the controller's +456
// list and drops what it finds).
float entityStrategyPinataAnimalIdDastardosRewardPestsCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return 0.0f;
}
DETIP_NATIVE(sub_8244A568, entityStrategyPinataAnimalIdDastardosRewardPestsCanDo);

// entityStrategyPinataAnimalIdDastardosRewardPestsIntendToDo(strategy): 1 with a pest in range (kept), else 0.
float entityStrategyPinataAnimalIdDastardosRewardPestsIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* pest = NextPest(strategy);
  if (pest == nullptr) {
    return 0.0f;
  }
  strategy->_dastardosRewardPests.pestToBeRewarded = pest;
  return 1.0f;
}
DETIP_NATIVE(sub_8244A5B0, entityStrategyPinataAnimalIdDastardosRewardPestsIntendToDo);

// entityStrategyPinataAnimalIdDastardosRewardPestsInit(strategy): the next pest in range taken; the strategy starts in
// sub state 3.
void entityStrategyPinataAnimalIdDastardosRewardPestsInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_dastardosRewardPests.pestToBeRewarded = NextPest(strategy);
  entityStrategyPinataAnimalIdDastardosRewardPests_meSetSubState(strategy, kSubStateApproach);
}
DETIP_NATIVE(sub_8244A618, entityStrategyPinataAnimalIdDastardosRewardPestsInit);

// entityStrategyPinataAnimalIdDastardosRewardPestsRelease(strategy): the pest and the sub state cleared.
void entityStrategyPinataAnimalIdDastardosRewardPestsRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_dastardosRewardPests.pestToBeRewarded = nullptr;
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8244A660, entityStrategyPinataAnimalIdDastardosRewardPestsRelease);

// entityStrategyPinataAnimalIdDastardosRewardPestsMessage(strategy, msg): the pest going away (160, 316, 317) is noted.
void entityStrategyPinataAnimalIdDastardosRewardPestsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if ((id == kMsgAvatarGone || id == kMsgAvatarSmashed || id == kMsgAvatarRemoved) && reinterpret_cast<entityMsgAvatarGone_s*>(msg)->avatar == strategy->_dastardosRewardPests.pestToBeRewarded) {
    strategy->_dastardosRewardPests.doSomethingElse = 1;
  }
}
DETIP_NATIVE(sub_8244A830, entityStrategyPinataAnimalIdDastardosRewardPestsMessage);

}  // namespace detip::native::entity
