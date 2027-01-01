// entity_strategy_pinata_animal_id_guardegg, native: the GuardEgg strategy: a parent guards its egg.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr uint32_t kBodyGuards = 1139;  // the body still wants to guard

constexpr uint32_t kSubStateGoToEgg = 3;
constexpr uint32_t kSubStateDefend = 37;

constexpr int32_t kStrategyIdGuardEgg = 1116;
constexpr int32_t kStrategyIdFight = 1105;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgWantsGuarding = 626;

constexpr float kBlockSeconds = 5.0f;  // also the guard timer
constexpr float kScareAmount = 8.0f;

// objMsg_e 269: the food source an avatar is (+4).
struct MsgGetFoodSource {
  obj::objMsg_s header;
  Ptr<scene::scenePinataFoodSource_s> source;  // +0x04
};

// objMsg_e 626: whether an egg wants guarding (+4, answered).
struct MsgWantsGuarding {
  obj::objMsg_s header;
  int32_t answer;  // +0x04
};

// The guarding gives up: GuardEgg blocked for 5 seconds and the animal picks something else to do.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdGuardEgg, kBlockSeconds);
  DoSomething(strategy);
}

// The parent settles by its egg: the guard timer set and the rest transition played (37). False when the goal could
// not be added.
bool StartDefending(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kSubStateDefend;
  strategy->_egg.timer = kBlockSeconds;
  return AddTransitionGoal(Mind(strategy), kTransitionRest) != nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdGuardEgg_meSetSubState(strategy, subState): 3 walks to the egg (or gives up without
// one), 37 rests beside it.
void entityStrategyPinataAnimalIdGuardEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateGoToEgg) {
    avatar::avatarInst_s* egg = strategy->_egg.currentEgg;
    if (egg == nullptr) {
      GiveUp(strategy);
      return;
    }
    // The move: mask 3, urgency 1, not starting quickly, the rest as the default context.
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.urgency = 1.0f;
    context.startMovingQuickly = 0;
    entityStrategyPinataAnimalMoveToAvatarX(&context, egg);
  } else if (subState == kSubStateDefend) {
    if (!StartDefending(strategy)) {
      GiveUp(strategy);
    }
  }
}
DETIP_NATIVE(sub_82468448, entityStrategyPinataAnimalIdGuardEgg_meSetSubState);

// entityStrategyPinataAnimalIdGuardEggTick(strategy): while the body wants to guard and the egg is there, the walk to
// it goes on until it ends (then the parent rests by it, or gives up when the walk failed), and the resting parent
// defends the egg.
void entityStrategyPinataAnimalIdGuardEggTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (FlagAt(Actor(strategy), kBodyGuards) == 0) {
    DoSomething(strategy);
    return;
  }
  if (strategy->_egg.currentEgg == nullptr) {
    GiveUp(strategy);
    return;
  }
  const int32_t subState = strategy->subState;
  if (subState == static_cast<int32_t>(kSubStateGoToEgg)) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
      if (reached != 0) {
        return;
      }
      GiveUp(strategy);
      return;
    }
    if (!StartDefending(strategy)) {
      GiveUp(strategy);
    }
  } else if (subState == static_cast<int32_t>(kSubStateDefend)) {
    if (entityStrategyPinataAnimalIdGuardEgg_meDefendTick(strategy) == 0) {
      DoSomething(strategy);
    }
  }
}
DETIP_NATIVE(sub_82468338, entityStrategyPinataAnimalIdGuardEggTick);

// entityStrategyPinataAnimalIdGuardEgg_meDefendTick(strategy): when something is eating the egg (the eater of the
// food source the egg answers 269 with), the parent picks a fight with it, or failing that the smaller of the two is
// scared away from the bigger. Always 1.
int32_t entityStrategyPinataAnimalIdGuardEgg_meDefendTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* egg = strategy->_egg.currentEgg;
  MsgGetFoodSource msg{};  // the original leaves +4 as its frame had it; the handler answers it
  obj::objMsgInit(&msg.header, kMsgGetFoodSource);
  actor::SendMsg(egg, &msg.header);
  scene::scenePinataFoodSource_s* source = msg.source;
  if (source == nullptr || scene::scenePinataFoodSourceGetValid(source) == 0) {
    return 1;
  }
  avatar::avatarInst_s* eater = source->claimedBy;
  if (eater == nullptr || support::supportPinataAnimalTryToFight(actor, eater, kStrategyIdFight) != 0) {
    return 1;
  }
  const int32_t eaterSize = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(eater));
  const int32_t actorSize = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor));
  ml::mlVec pos;
  if (actorSize < eaterSize) {
    avatar::avatarPosGet(eater, &pos);
    support::supportPinataMsg_Send_SetScared(actor, &pos, eater, 1, kScareAmount);
  } else {
    avatar::avatarPosGet(actor, &pos);
    support::supportPinataMsg_Send_SetScared(eater, &pos, actor, 1, kScareAmount);
  }
  return 1;
}
DETIP_NATIVE(sub_82468588, entityStrategyPinataAnimalIdGuardEgg_meDefendTick);

// entityStrategyPinataAnimalIdGuardEggInit(strategy): the guarding starts (sub state 3).
void entityStrategyPinataAnimalIdGuardEggInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdGuardEgg_meSetSubState(strategy, kSubStateGoToEgg);
}
DETIP_NATIVE(sub_82468330, entityStrategyPinataAnimalIdGuardEggInit);

// entityStrategyPinataAnimalIdGuardEggCanDo(strategy): 1 when the animal has an egg that wants guarding (it answers
// message 626 at +4).
float entityStrategyPinataAnimalIdGuardEggCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* egg = strategy->_egg.currentEgg;
  float result = 0.0f;
  if (egg != nullptr) {
    MsgWantsGuarding msg;
    obj::objMsgInit(&msg.header, kMsgWantsGuarding);
    msg.answer = 0;
    actor::SendMsg(egg, &msg.header);
    if (msg.answer != 0) {
      result = 1.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_824682A0, entityStrategyPinataAnimalIdGuardEggCanDo);

}  // namespace detip::native::entity
