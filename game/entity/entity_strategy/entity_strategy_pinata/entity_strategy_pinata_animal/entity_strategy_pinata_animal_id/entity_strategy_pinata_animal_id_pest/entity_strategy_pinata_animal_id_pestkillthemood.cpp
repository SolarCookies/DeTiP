// entity_strategy_pinata_animal_id_pestkillthemood, native: the PestKillTheMood strategy: a pest disturbs a romancing
// pair, breaking their hearts.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/fx/fx.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestKillTheMood = 1162;
constexpr int32_t kStrategyIdChaseAway = 1066;  // tried when no lover can be reached
constexpr uint32_t kStrategyRomance = 1131;     // a lover running it cannot be disturbed

constexpr uint32_t kStateWalk = 3;
constexpr uint32_t kStateSpecial = 8;    // the special on the target
constexpr uint32_t kStateDone = 24;
constexpr uint32_t kStateFailed = 40;
constexpr uint32_t kStateFindLovers = 134;
constexpr uint32_t kStateTurn = 140;     // turning to the lover and telling it (580)

constexpr float kTurnTime = 3.0f;  // 0x8212B3DC

// Messages.
constexpr uint32_t kMsgAction = 11;         // an action done: its kind says which goal of the pest finished
constexpr uint32_t kMsgYoinkA = 160;        // +4: the avatar to take
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgQueryRomance = 568;  // answered at +4: nonzero when the avatar is in a romance
constexpr uint32_t kMsgDisturbed = 580;     // told to the lover as the pest turns to it

// The actions the message reacts to.
constexpr uint16_t kActionBreakUp = 86;    // the break up played: its fx
constexpr uint16_t kActionHeartbreak = 87;  // the target is heartbroken for a while

// The body flags that make a lover not worth disturbing.
constexpr uint32_t kBusyFlags[] = {1058, 1096, 1051, 1092, 1071, 1070, 1045, 1171, 1048};

// A message naming an avatar (the yoink messages).
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// Message 568, answered by the avatar.
struct MsgQueryRomance_s {
  obj::objMsg_s header;
  int32_t inRomance;  // +4
};

// The target and the actor stop ignoring each other.
void UnignoreTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  if (target != nullptr && avatar::meRemoveIgnoreAvatar(actor, target) != 0) {
    avatar::meRemoveIgnoreAvatar(target, actor);
  }
}

// entityStrategyPinataAnimalIdPestKillTheMood_meIsValidCallback(search, avatar): a lover worth disturbing: in a
// romance, not heartbroken, none of nine body flags set, no controller on its strategy and not running the romance
// strategy.
int32_t meIsValidCallback(void* search, avatar::avatarInst_s* avatar) {
  entityStrategyPinataAnimalInst_s* avatarStrategy = ActorStrategy(avatar);
  actor::actorBodyInst_s* body = ActorBody(avatar);
  const uint32_t running = avatarStrategy->_strategy.strategyId;
  MsgQueryRomance_s msg{};
  obj::objMsgInit(&msg.header, kMsgQueryRomance);
  obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &msg.header);
  if (msg.inRomance == 0) {
    return 0;
  }
  if (support::supportPinataMsg_Send_GetHeartbroken(avatar) != 0) {
    return 0;
  }
  for (const uint32_t flag : kBusyFlags) {
    if (BodyFlag(body, flag) != 0) {
      return 0;
    }
  }
  if (avatarStrategy->_controller != nullptr) {
    return 0;
  }
  return running != kStrategyRomance ? 1 : 0;
}
DETIP_NATIVE(sub_8247C1A8, meIsValidCallback);

}  // namespace

// entityStrategyPinataAnimalIdPestKillTheMoodIntendToDo(strategy): 1 when there are lovers to disturb, else 0.
float entityStrategyPinataAnimalIdPestKillTheMoodIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestKillTheMood, 0, 0, meIsValidCallback, 1, 0, 0, 0, 1);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247BBF8, entityStrategyPinataAnimalIdPestKillTheMoodIntendToDo);

// entityStrategyPinataAnimalIdPestKillTheMoodRelease(strategy) (name proposed, 8247BC70 has none in IDA): the target and
// the pest stop ignoring each other, the item list is dropped.
void entityStrategyPinataAnimalIdPestKillTheMoodRelease(entityStrategyPinataAnimalInst_s* strategy) {
  UnignoreTarget(Actor(strategy), strategy->_pestTargetItem.selectedItem);
  DropItemList(strategy);
}
DETIP_NATIVE(sub_8247BC70, entityStrategyPinataAnimalIdPestKillTheMoodRelease);

// entityStrategyPinataAnimalIdPestKillTheMoodMessage(strategy, msg): a finished break up plays the strategy's fx at the
// actor's locator; a finished heartbreak leaves the target heartbroken for the parameters' minutes; the yoink
// messages take the avatar they name.
void entityStrategyPinataAnimalIdPestKillTheMoodMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t id = msg->id;
  if (id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) {
    meEntityStrategyPinataAnimalIdPestKillTheMoodYoinkAvatar(strategy, reinterpret_cast<MsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (id != kMsgAction) {
    return;
  }
  const auto* params = reinterpret_cast<const PestKillTheMoodParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPestKillTheMood));
  const uint16_t kind = static_cast<const actor::actorStrategyActionData_s*>(reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action)->kind;
  if (kind == kActionBreakUp) {
    app::appScene_s* fxScene = actor->scene;
    Ptr<const db::dbLocatorUnit_s> iterator = nullptr;
    ml::mlRot_s rot;
    ml::mlVec pos;
    if (fx::fxNextGenAvatarGetLocator(actor, &pos, &rot, params->fxLocator, &iterator) == 0) {
      return;
    }
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(params->fxTag, aid);
    support::supportFxNextGenQuickPosRotScale(fxScene, aid, &pos, &rot, 1.0f);
    return;
  }
  if (kind != kActionHeartbreak) {
    return;
  }
  avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
  if (target == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_SetHeartbroken(target, params->heartbreakMinutes * 60.0f);  // 821611C0
}
DETIP_NATIVE(sub_8247C0A8, entityStrategyPinataAnimalIdPestKillTheMoodMessage);

// entityStrategyPinataAnimalIdPestKillTheMoodTick(strategy): 134 paths to the next lovers still worth disturbing (3);
// with none reachable it tries to chase away (blocking the harm strategies for the stats' delay) or fails (40). 3
// walks there and turns to them (140) while they are still valid; 140 and 8 lead on to the special (8) and done (24)
// as the goals run out; after 24 or 40 the leave timer is cleared and the bad behaviour counted.
void entityStrategyPinataAnimalIdPestKillTheMoodTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFindLovers:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &result) != 0 && meIsValidCallback(nullptr, strategy->_pestTargetItem.selectedItem) != 0) {
        entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateWalk);
        return;
      }
      if (result == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdChaseAway, &strategy->_selector) == 0) {
        entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateFailed);
        return;
      }
      BlockHarmStrategies(strategy);
      return;
    case kStateWalk:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result != 0 && meIsValidCallback(nullptr, strategy->_pestTargetItem.selectedItem) != 0) {
        entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateTurn);
        return;
      }
      entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateFailed);
      return;
    case kStateTurn:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateSpecial);
      }
      return;
    case kStateSpecial:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateDone);
      }
      return;
    case kStateDone:
    case kStateFailed:
      if (GoalListEmpty(mind)) {
        strategy->_pestSelectBehaviour.leaveTimer = 0.0f;  // 0x8215C724
        meBadBehaviourDone(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247BCC8, entityStrategyPinataAnimalIdPestKillTheMoodTick);

// entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, subState): 134 starts from the first item and
// stands; 3 walks up to the lovers; 140 turns to them and tells them (580); 8 aims the special at them and plays it;
// 24 forgets them and cheers; 40 forgets them and is disappointed.
void entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateFindLovers:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateWalk: {
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      entityStrategyPinataAnimalMoveToActorX(&context, strategy->_pestTargetItem.selectedItem);
      return;
    }
    case kStateTurn: {
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_pestTargetItem.selectedItem, kTurnTime);
      avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgDisturbed);
      obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(target), &msg);
      return;
    }
    case kStateSpecial:
      reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorBody(actor))->targetAvatar = strategy->_pestTargetItem.selectedItem;
      AddTransitionThenStand(mind, kTransitionSpecialOnTarget);
      return;
    case kStateDone:
      strategy->_pestTargetItem.selectedItem = nullptr;
      AddCheerGoals(mind);
      return;
    case kStateFailed:
      strategy->_pestTargetItem.selectedItem = nullptr;
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82480600, entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState);

// entityStrategyPinataAnimalIdPestKillTheMoodInit(strategy): looking for lovers.
void entityStrategyPinataAnimalIdPestKillTheMoodInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateFindLovers);
}
DETIP_NATIVE(sub_824800D8, entityStrategyPinataAnimalIdPestKillTheMoodInit);

// entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted(strategy) (name proposed, 82480580 has none in IDA): the
// target and the pest stop ignoring each other, a quick stand is linked in by hand and the sub state is 48.
void entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  UnignoreTarget(actor, strategy->_pestTargetItem.selectedItem);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = 48;
}
DETIP_NATIVE(sub_82480580, entityStrategyPinataAnimalIdPestKillTheMoodExitInterrupted);

}  // namespace detip::native::entity
