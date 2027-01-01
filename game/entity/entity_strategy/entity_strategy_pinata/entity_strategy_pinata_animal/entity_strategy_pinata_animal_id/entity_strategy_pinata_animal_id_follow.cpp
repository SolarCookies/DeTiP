// entity_strategy_pinata_animal_id_follow, native: the Follow strategy: an animal follows another (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_follow.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kSubStateFollow = 59;
constexpr uint32_t kSubStateScout = 127;  // scouting about a safe spot in front of the one followed
constexpr uint32_t kSubStateWait = 151;
constexpr int32_t kStrategyIdFollow = 1101;
constexpr int32_t kFollowCelebrating = 3;  // the scout's mode: a celebrating follow, which crosses reluctant surfaces

constexpr uint32_t kMsgIsBusy = 506;         // +4 answers nonzero when the avatar is busy
constexpr uint32_t kMsgCanBeFollowed = 524;  // +4 answers nonzero when it can be followed

constexpr uint32_t kBodyFollowing = 1059;
constexpr uint32_t kBodyWantsToFollow = 1106;

constexpr float kBlockTime = 4.0f;       // 0x8216118C
constexpr float kApproachFactor = 2.0f;  // 0x820E6F80
constexpr float kWaitMin = 0.5f;         // 0x820CC70C
constexpr float kWaitMax = 1.5f;         // 0x820F5AA8

// A question message: an id and its answer word at +4.
struct MsgQuestion_s {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

// A question (its answer set to `initial` first) put to an avatar: the answer.
uint32_t AskAvatar(avatar::avatarInst_s* avatar, uint32_t id, uint32_t initial) {
  MsgQuestion_s msg;
  obj::objMsgInit(&msg.header, id);
  msg.answer = initial;
  SendToAvatar(avatar, &msg.header);
  return msg.answer;
}

// Follow blocked for 4 seconds, and the animal does something else.
void BlockAndDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  BlockForTime(strategy, kStrategyIdFollow, kBlockTime);
  DoSomething(strategy);
}

// meCelebrate(strategy): the animal turns to the one it followed and cheers, then waits until it stands.
void meCelebrate(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_parent.currentParent, &pos);
  mind->destinationPositionStack[mind->destinationPositionIndex] = pos;
  support::supportActorMindGoalAdd_TurnToFaceDestination(mind);
  AddTransitionThenStand(mind, kTransitionCheer);
}
DETIP_NATIVE(sub_8245C580, meCelebrate);

// meShouldEndStrategy(strategy): while the body still wants to follow (+1106) the following goes on (59); otherwise
// Follow is blocked for 4 seconds and the animal does something else.
void meShouldEndStrategy(entityStrategyPinataAnimalInst_s* strategy) {
  if (BodyFlagAt(Body(strategy), kBodyWantsToFollow) != 0) {
    entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, kSubStateFollow);
    return;
  }
  BlockForTime(strategy, kStrategyIdFollow, kBlockTime);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8245C650, meShouldEndStrategy);

}  // namespace

// entityStrategyPinataAnimalIdFollowCanDo(strategy): 1 when there is someone to follow, the animal is not grown (+144)
// and not busy, the one followed can be followed and no parent is mating, else 0.
float entityStrategyPinataAnimalIdFollowCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_parent.currentParent;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (target != nullptr && actor->_pinata.isMature == 0 && AskAvatar(actor, kMsgIsBusy, 0) == 0 && AskAvatar(target, kMsgCanBeFollowed, 1) != 0 && entityStrategyPinataAnimalParentIsMating(strategy) == 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8245C0D8, entityStrategyPinataAnimalIdFollowCanDo);

// entityStrategyPinataAnimalIdFollowInit(strategy): a quick stand goal (36); the following starts (sub state 59).
void entityStrategyPinataAnimalIdFollowInit(entityStrategyPinataAnimalInst_s* strategy) {
  actorMindGoalAdd(Mind(strategy), actor::actorMindGoalId_GetStandingQuick);
  strategy->_scout.mode = 0;
  entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, kSubStateFollow);
}
DETIP_NATIVE(sub_8245C1A8, entityStrategyPinataAnimalIdFollowInit);

// entityStrategyPinataAnimalIdFollowRelease(strategy): the body's following flag (+1059) cleared, reluctant surfaces
// avoided again.
void entityStrategyPinataAnimalIdFollowRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  BodyFlagAt(ActorBody(actor), kBodyFollowing) = 0;
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 0);
}
DETIP_NATIVE(sub_8245C220, entityStrategyPinataAnimalIdFollowRelease);

// entityStrategyPinataAnimalIdFollowTick(strategy): a busy animal, or one with no one to follow, stops. 59 walks after
// the target: on arriving a celebrating follow celebrates and then follows on or ends, an ordinary one scouts about
// (127). 127 scouts until done, then follows again or ends. 151 waits, then follows again.
void entityStrategyPinataAnimalIdFollowTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (AskAvatar(actor, kMsgIsBusy, 0) != 0 || strategy->_parent.currentParent == nullptr) {
    BlockAndDoSomething(strategy);
    return;
  }
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  uint32_t done = 0;
  if (subState == kSubStateFollow) {
    if (entityStrategyPinataAnimalMoveTickX(strategy, &done) == 0) {
      if (done == 0) {
        BlockAndDoSomething(strategy);
      }
      return;
    }
    const int32_t mode = strategy->_scout.mode;
    if (done != 0) {
      if (mode == kFollowCelebrating) {
        meCelebrate(strategy);
      }
      meShouldEndStrategy(strategy);
    } else if (mode == kFollowCelebrating) {
      BlockAndDoSomething(strategy);
    } else {
      entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, kSubStateScout);
    }
  } else if (subState == kSubStateScout) {
    if (entityStrategyPinataAnimalScoutTick(strategy, &done) == 0) {
      return;
    }
    if (done != 0) {
      entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, kSubStateFollow);
    } else {
      meShouldEndStrategy(strategy);
    }
  } else if (subState == kSubStateWait) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, kSubStateFollow);
    }
  }
}
DETIP_NATIVE(sub_8245C240, entityStrategyPinataAnimalIdFollowTick);

// entityStrategyPinataAnimalIdFollow_meSetSubState(strategy, subState): 59 walks after the target (a celebrating
// follow across reluctant surfaces too); 127 scouts from a safe spot in front of it over the range of the animal's
// aggression (when there is no spot, Follow is blocked and the animal does something else); 151 waits half a second to
// a second and a half.
void entityStrategyPinataAnimalIdFollow_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateFollow) {
    if (strategy->_scout.mode == kFollowCelebrating) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 1);
    }
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.startMovingQuickly = 0;
    entityStrategyPinataAnimalMoveToActorX(&context, strategy->_parent.currentParent);
    BodyFlagAt(body, kBodyFollowing) = 1;
  } else if (subState == kSubStateScout) {
    const float speed = BodyReach(body) * kApproachFactor;
    ml::mlVec pos;
    if (support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &pos, strategy->_parent.currentParent, 1, 0, 0, speed) != 0) {
      SetUpScout(strategy, &pos, AggressionScoutRange(strategy));
      if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
        return;
      }
    }
    BlockAndDoSomething(strategy);
  } else if (subState == kSubStateWait) {
    actor::actorMindGoalListClear(mind);
    AddWaitGoal(mind, kWaitMin, kWaitMax);
  }
}
DETIP_NATIVE(sub_8245C3A0, entityStrategyPinataAnimalIdFollow_meSetSubState);

}  // namespace detip::native::entity
