// entity_strategy_pinata_animal_id_beinggivenmoney, native: the BeingGivenMoney strategy: an animal the player pays
// turns to the camera, and when the payment is more than nothing a coin of its size rises out of the animal's head
// locator.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStateCheer = 24;
constexpr uint32_t kStateCoin = 29;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateFaceCamera = 90;
constexpr uint32_t kStateAfterCoin = 105;
constexpr uint32_t kStateTalk = 137;
constexpr uint32_t kStatePaid = 151;
constexpr uint32_t kStateWaitForPlayer = 157;

constexpr uint32_t kAbilityBeingPaid = 19;
constexpr uint32_t kMsgPaymentDone = 661;
constexpr uint32_t kMsgRemoved = 160;
constexpr uint32_t kMsgPayment = 556;
constexpr uint32_t kMsgCoinFree = 619;
constexpr uint32_t kBodyAbilityKept = 1098;   // body flag: the ability stays as it is on release
constexpr uint32_t kBodyRefusesMoney = 1155;  // body flag: the animal just stands
constexpr uint16_t kLocatorHead = 273;

constexpr uint32_t kGivenMoneyBit = 2;
constexpr uint32_t kCanDoGivenMoney = 228;
constexpr uint32_t kCanDoTotal = 244;  // the set's hold count
constexpr uint32_t kCoinSpawnFlags = 3;
constexpr float kSmallCoin = 10.0f;
constexpr float kMediumCoin = 50.0f;
constexpr float kLargeCoin = 100.0f;
constexpr float kCoinSeconds = 2.0f;
constexpr double kHalf = 0.5;

// objMsg_e 160: an avatar is removed.
struct entityMsgRemoved_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// objMsg_e 556: a payment ({?, amount, acknowledged}).
struct entityMsgPayment_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> target;  // +0x04
  int32_t amount;         // +0x08 below 0 for none
  uint32_t acknowledged;  // +0x0C
};

// The animal's head locator position, one unit up.
ml::mlVec HeadLocatorPos(avatar::avatarInst_s* actor) {
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  const db::dbLocator_s* locators = actor->_model.locators;
  if (locators != nullptr) {
    db::dbLocatorGetNextUnitWithId(locators, &unit, kLocatorHead);
  }
  model::modelInst_s* model = actor->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec locatorPos;
  db::dbLocatorGetPosition(unit, &actor->_mtx.basis, pose, &locatorPos);
  return ml::mlVec{locatorPos.x, locatorPos.y + 1.0f, locatorPos.z};
}

// Being given money marks the helpers' flags with its bit (the helper bit table's second entry, 0x82BA6CBC) and, for the
// can do set in use when it is 0 or 1, holds its own count (+228) and the set's total.
void CountAction() {
  uint32_t* flags = player::playerGetHelpersTalkingFlags();
  *flags |= kGivenMoneyBit;
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *ui::uiGameCanDoGetCount(set, kCanDoGivenMoney) += 1;
    *ui::uiGameCanDoGetCount(set, kCanDoTotal) += 1;
  }
}

// The flag cleared and the two counts let go (neither below 0).
void UncountAction() {
  uint32_t* flags = player::playerGetHelpersTalkingFlags();
  *flags &= ~kGivenMoneyBit;
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  for (const uint32_t offset : {kCanDoGivenMoney, kCanDoTotal}) {
    int32_t* count = ui::uiGameCanDoGetCount(set, offset);
    if (*count > 0) {
      --*count;
    }
  }
}

}  // namespace

// entityStrategyPinataAnimalIdBeingGivenMoneyInit(strategy): the action is counted, and the strategy starts in sub
// state 43 when it has spoken already, else 90.
void entityStrategyPinataAnimalIdBeingGivenMoneyInit(entityStrategyPinataAnimalInst_s* strategy) {
  CountAction();
  entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, strategy->_beingGivenMoney.hasSpoken != 0 ? kStateDone : kStateFaceCamera);
}
DETIP_NATIVE(sub_82441560, entityStrategyPinataAnimalIdBeingGivenMoneyInit);

// entityStrategyPinataAnimalIdBeingGivenMoneyRelease(strategy): the ability the payment took is given back (unless the
// body keeps it), the ui told the payment is over, and the action uncounted (its flag cleared, the two counters of
// player 0 or 1 taken down while above zero).
void entityStrategyPinataAnimalIdBeingGivenMoneyRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (BodyFlag(actor, kBodyAbilityKept) == 0) {
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityBeingPaid, strategy->_beingGivenMoney.canTalk);
  }
  strategy->subState = 0;
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgPaymentDone);
  ui::uiSystemMessageHandler(&msg);
  UncountAction();
}
DETIP_NATIVE(sub_824415D8, entityStrategyPinataAnimalIdBeingGivenMoneyRelease);

// entityStrategyPinataAnimalIdBeingGivenMoneyTick(strategy): the payment's steps, once each one's goals are done.
// Paid, an animal whose body refuses money just stands; with an amount above zero it makes the coin (kept on its head
// for 2 seconds) and waits for it, else it shakes its fist. After the coin it cheers, then it is done and picks
// something else to do. Waiting for the player, it goes on to talk unless the player is busy (activity 3 to 5); the
// talk ends once the animal neither waits to talk nor talks.
void entityStrategyPinataAnimalIdBeingGivenMoneyTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalBeingGivenMoney_s& money = strategy->_beingGivenMoney;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateCheer:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateAfterCoin);
      }
      return;
    case kStateCoin: {
      avatar::avatarInst_s* coin = money.coin;
      if (coin != nullptr) {
        meCreateCoin(actor, coin);
      }
      if (GoalListEmpty(mind) && money.coin == nullptr) {
        entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateCheer);
      }
      return;
    }
    case kStateDone:
      DoSomething(strategy);
      return;
    case kStateFaceCamera:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStatePaid);
      }
      return;
    case kStateAfterCoin:
      if (GoalListEmpty(mind) && money.coin == nullptr) {
        entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateDone);
      }
      return;
    case kStateTalk:
      if (support::supportPinataActorTalkToPlayerIsWaitingToTalk(actor) != 0 || support::supportPinataActorTalkToPlayerIsTalking(actor) != 0) {
        return;
      }
      money.unknown_14 = 0;
      money.hasSpoken = 0;
      entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateDone);
      return;
    case kStatePaid: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(actor, kBodyRefusesMoney) != 0) {
        AddTransitionGoal(mind, kTransitionStand);
        return;
      }
      const int32_t amount = money.amount;
      if (amount > 0) {
        money.coin = meCoinTick(actor, static_cast<float>(amount));
        money.timeTilCollectCoin = kCoinSeconds;
        entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateCoin);
        return;
      }
      AddTransitionGoal(mind, kTransitionShakeFist);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateAfterCoin);
      return;
    }
    case kStateWaitForPlayer: {
      const int32_t activity = support::supportPinataMsg_Send_QueryPlayerActivity();
      if (activity >= 3 && activity <= 5) {
        return;
      }
      entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, kStateTalk);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824416A8, entityStrategyPinataAnimalIdBeingGivenMoneyTick);

// entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(strategy, subState): the cheer (and the coin) play the
// cheer transition and wait until the animal stands; facing the camera asks the host's ability (kept for the release),
// takes it, turns the animal to the camera and waits until it stands; the talk is done at once (sub state 43).
void entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateTalk) {
    strategy->subState = kStateDone;
    return;
  }
  if (subState == kStateCheer || subState == kStateCoin) {
    AddTransitionGoal(ActorMind(actor), kTransitionCheer);
    AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
    return;
  }
  if (subState != kStateFaceCamera) {
    return;
  }
  player::playerInst_s* host = player::playerMainGetHost();
  strategy->_beingGivenMoney.canTalk = static_cast<uint32_t>(support::supportPinataMsg_Send_AbilityQuery(actor, kAbilityBeingPaid, 0, host));
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityBeingPaid, 0);
  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(ActorMind(actor), &camera, 0);
  AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
  strategy->_beingGivenMoney.hasSpoken = 0;
}
DETIP_NATIVE(sub_82441B98, entityStrategyPinataAnimalIdBeingGivenMoney_meSetSubState);

// entityStrategyPinataAnimalIdBeingGivenMoneyMessage(strategy, msg): the coin going away (160) is forgotten; a payment
// (556) takes its amount when there is one and is acknowledged; 619 frees the coin.
void entityStrategyPinataAnimalIdBeingGivenMoneyMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgRemoved:
      if (actor::AsMsg<entityMsgRemoved_s>(msg)->avatar == strategy->_beingGivenMoney.coin) {
        strategy->_beingGivenMoney.coin = nullptr;
      }
      return;
    case kMsgPayment: {
      auto* payment = actor::AsMsg<entityMsgPayment_s>(msg);
      const int32_t amount = payment->amount;
      if (amount >= 0) {
        strategy->_beingGivenMoney.amount = amount;
      }
      payment->acknowledged = 1;
      return;
    }
    case kMsgCoinFree:
      strategy->_beingGivenMoney.unknown_14 = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82441B38, entityStrategyPinataAnimalIdBeingGivenMoneyMessage);

// meCoinTick(actor, value) (IDA's name; it makes the coin): a coin of the payment's size (999 under 10, 1000 under 50,
// 1001 under 100, else 1002) made at the animal's head locator one unit up, set rising and placed there. The coin.
avatar::avatarInst_s* meCoinTick(avatar::avatarInst_s* actor, float value) {
  int32_t kind;
  if (value < kSmallCoin) {
    kind = 999;
  } else if (value < kMediumCoin) {
    kind = 1000;
  } else {
    kind = value < kLargeCoin ? 1001 : 1002;
  }
  const ml::mlVec pos = HeadLocatorPos(actor);
  const ml::mlRot_s zeroRot{0.0f, 0.0f, 0.0f};
  avatar::avatarInst_s* coin = spawn::spawn_supportPinataCreateGeneralEx(actor->scene, &pos, &zeroRot, 0u, kind, 0u, 0u, kCoinSpawnFlags, 1.0f, 1.0f);
  entityAvatarPinataMoneySetMode(coin, kMoneyModeStill);
  MoneyOf(coin)->givenToHelper = 1;
  avatar::avatarPosSet(coin, &pos);
  avatar::avatarMtxBuild(coin);
  return coin;
}
DETIP_NATIVE(sub_82441EB0, meCoinTick);

// meCreateCoin(actor, coin) (IDA's name; it keeps the coin in place): the coin kept at the animal's head locator one
// unit up while the strategy's coin timer runs (its bits not 0); when it runs out the scene's shown cursor collects it
// from half its pick up distance.
void meCreateCoin(avatar::avatarInst_s* actor, avatar::avatarInst_s* coin) {
  entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
  const ml::mlVec pos = HeadLocatorPos(actor);
  avatar::avatarPosSet(coin, &pos);
  avatar::avatarMtxBuild(coin);
  float& coinTimer = strategy->_beingGivenMoney.timeTilCollectCoin;
  if (std::bit_cast<uint32_t>(coinTimer) == 0) {
    return;
  }
  const float left = coinTimer - coin->_timer.secs;
  const float timer = std::max(left, 0.0f);
  coinTimer = timer;
  if (timer != 0.0f) {
    return;
  }
  app::appScene_s* scene = coin->scene;
  entityAvatarPinataMoneyInst_s* money = MoneyOf(coin);
  money->canBeCollected = 0;
  money->distance = static_cast<float>(static_cast<double>(money->tuning.pickUpDistance) * kHalf);
  money->collector = scene != nullptr ? scene::scenePinataGetCursorShown(scene) : nullptr;
  entityAvatarPinataMoneySetMode(coin, kMoneyModeCollecting);
}
DETIP_NATIVE(sub_82441FE8, meCreateCoin);

}  // namespace detip::native::entity
