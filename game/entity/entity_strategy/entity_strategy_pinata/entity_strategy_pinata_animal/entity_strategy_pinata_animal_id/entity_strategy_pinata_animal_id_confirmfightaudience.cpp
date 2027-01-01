// entity_strategy_pinata_animal_id_confirmfightaudience, native: the ConfirmFightAudience strategy: an animal invited
// to watch a fight accepts. The retail only CollectCoins strategy's message handling sits here, before it in link
// order (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_confirmfightaudience.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// CollectCoins' sub states.
constexpr int32_t kSubStateCheer = 24;
constexpr int32_t kSubStateCollect = 29;
constexpr int32_t kSubStateIdle = 43;
constexpr int32_t kSubStateFindCoins = 91;
constexpr int32_t kSubStateNextCoin = 125;

// The messages of an avatar going away (+4 the avatar).
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarSmashed = 316;
constexpr uint32_t kMsgAvatarRemoved = 317;

constexpr int32_t kClassMoney = 22;       // supportPinataTagClassify's class of a coin (entityAvatarPinataMoney)
constexpr uint32_t kSearchAttributeMoney = 2048;
constexpr int32_t kAudienceModeDone = 4;   // the fight audience's mode once it is over

// A message about an avatar (+4).
struct entityMsgCoinAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// The coin list's blocks: one avatar each.
using CoinBlock = Ptr<avatar::avatarInst_s>;

// The fight audience controller that invited the animal (kept in the strategy's fight audience slot).
scenecontrol::entitySceneControlPinataFightAudienceInst_s* Invite(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<scenecontrol::entitySceneControlPinataFightAudienceInst_s*>(static_cast<avatar::avatarInst_s*>(strategy->_fightAudience.fightAudience));
}

}  // namespace

// entityStrategyPinataAnimalIdCollectCoinsMessage(strategy, msg): an avatar going away (160, 316, 317) is forgotten as
// a coin.
void entityStrategyPinataAnimalIdCollectCoinsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != kMsgAvatarGone && id != kMsgAvatarSmashed && id != kMsgAvatarRemoved) {
    return;
  }
  entityStrategyPinataAnimalIdCollectCoins_meForgetCoin(strategy, reinterpret_cast<entityMsgCoinAvatar_s*>(msg)->avatar);
}
DETIP_NATIVE(sub_82445720, entityStrategyPinataAnimalIdCollectCoinsMessage);

// entityStrategyPinataAnimalIdCollectCoins_meForgetCoin(strategy, coin) (name proposed): a coin (class 22) taken off the
// coin list (every entry of it, the walk going on over the shifted list as in the original) and off the target.
void entityStrategyPinataAnimalIdCollectCoins_meForgetCoin(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* coin) {
  if (static_cast<int32_t>(coin->_pinata.tagClass) != kClassMoney) {
    return;
  }
  ds::dsList2_s* coins = &strategy->_collectCoins.coinList;
  uint8_t* const end = coins->top;
  for (uint8_t* entry = coins->base; entry < end; entry += sizeof(CoinBlock)) {
    if (static_cast<avatar::avatarInst_s*>(*reinterpret_cast<CoinBlock*>(entry)) == coin) {
      ds::dsList2RemoveBlock(coins, entry);
    }
  }
  if (static_cast<avatar::avatarInst_s*>(strategy->_collectCoins.selectedCoin) == coin) {
    strategy->_collectCoins.selectedCoin = nullptr;
  }
}
DETIP_NATIVE(sub_82445CC8, entityStrategyPinataAnimalIdCollectCoins_meForgetCoin);

// entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, subState) (retail only, name proposed): 24 cheers
// and waits to stand, 29 sends the coin reached flying to the player, 91 stands and looks for coins, 125 heads for the
// next coin or, with none left, idles in 43.
void entityStrategyPinataAnimalIdCollectCoins_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateCheer:
      AddTransitionThenStand(mind, kTransitionCheer);
      break;
    case kSubStateCollect: {
      avatar::avatarInst_s* coin = strategy->_collectCoins.selectedCoin;
      entityAvatarPinataMoneyInst_s* money = MoneyOf(coin);
      money->givenToHelper = 1;
      app::appScene_s* scene = coin->scene;
      money->canBeCollected = 0;
      money->distance = money->tuning.pickUpDistance * 0.5f;
      // The cursor that collects the coin: the one the scene's pinata workspace shows (its cursor targets' +20).
      money->collector = scene != nullptr ? scene::scenePinataGetCursorShown(scene) : nullptr;
      entityAvatarPinataMoneySetMode(coin, kMoneyModeCollecting);
      break;
    }
    case kSubStateFindCoins:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      entityStrategyPinataAnimalIdCollectCoins_meFindCoins(strategy);
      break;
    case kSubStateNextCoin:
      if (strategy->_collectCoins.coinList.listSize == 0) {
        strategy->subState = kSubStateIdle;
      } else {
        entityStrategyPinataAnimalIdCollectCoins_meMoveToNextCoin(strategy);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82445758, entityStrategyPinataAnimalIdCollectCoins_meSetSubState);

// entityStrategyPinataAnimalIdCollectCoins_meFindCoins(strategy) (retail only, name proposed): the coin list rebuilt
// with every money avatar (class 22) in the animal's range, then the animal heads for the last one found, or cheers
// when there is none.
void entityStrategyPinataAnimalIdCollectCoins_meFindCoins(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  const scene::scenePinataSearchFlags_s flags = {kSearchAttributeMoney, 0, 0};
  // Retail quirk: without a stats record the original reads its range from guest address 1296; here it is 0.
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const float range = stats != nullptr ? *stats::statsActorCommonGetRange(stats) : 0.0f;
  const int32_t match[2] = {kClassMoney, 1};
  ds::dsList2_s* coins = &strategy->_collectCoins.coinList;
  ds::dsList2ConstructX(coins, static_cast<int32_t>(sizeof(CoinBlock)), 0, 0);
  // The original tests the class it just stored against 46 (a tag still to classify); 22 never is, so only the class's
  // type decides.
  const uint32_t typeOne = scene::scenePinataClassType(kClassMoney) == 1 ? 1u : 0u;
  scene::meFindClose(scene, actor, nullptr, typeOne, scene::meMatchPinataClass, match, &flags, 0, range, nullptr, 1, nullptr, nullptr, coins);
  entityStrategyPinataAnimalIdCollectCoins_meSetSubState(strategy, coins->listSize != 0 ? kSubStateNextCoin : kSubStateCheer);
}
DETIP_NATIVE(sub_82445A80, entityStrategyPinataAnimalIdCollectCoins_meFindCoins);

// entityStrategyPinataAnimalIdCollectCoins_meMoveToNextCoin(strategy) (retail only, name proposed): the last coin of the
// list becomes the target, the animal walks to it without decelerating, and the coin leaves the list.
void entityStrategyPinataAnimalIdCollectCoins_meMoveToNextCoin(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_collectCoins.selectedCoin = nullptr;
  ds::dsList2_s* coins = &strategy->_collectCoins.coinList;
  if (coins->listSize == 0) {
    return;
  }
  uint8_t* block = static_cast<uint8_t*>(coins->top) - sizeof(CoinBlock);
  avatar::avatarInst_s* coin = *reinterpret_cast<CoinBlock*>(block);
  strategy->_collectCoins.selectedCoin = coin;
  ml::mlVec pos;
  avatar::avatarPosGet(coin, &pos);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.decel = 0;
  meMoveToPosition(&context, &pos);
  ds::dsList2RemoveBlock(coins, block);
}
DETIP_NATIVE(sub_82445BE8, entityStrategyPinataAnimalIdCollectCoins_meMoveToNextCoin);

// entityStrategyPinataAnimalIdConfirmFightAudienceCanDo(strategy): 0 for an animal whose kind fights (its stats'
// +2336); else 1 with an invite, 0 without.
float entityStrategyPinataAnimalIdConfirmFightAudienceCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  // Retail quirk: without a stats record the original reads guest address 2336; here the kind does not fight.
  const stats::statsActorCommon_s* stats = ActorStats(Actor(strategy));
  if (stats != nullptr && stats::statsActorCommonGetKindFights(stats) != 0) {
    return 0.0f;
  }
  const int64_t invited = strategy->_fightAudience.fightAudience != nullptr ? 1 : 0;
  return static_cast<float>(static_cast<double>(invited));
}
DETIP_NATIVE(sub_82445D40, entityStrategyPinataAnimalIdConfirmFightAudienceCanDo);

// entityStrategyPinataAnimalIdConfirmFightAudienceIntendToDo(strategy): 1 with an invite, else 0.
float entityStrategyPinataAnimalIdConfirmFightAudienceIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_fightAudience.fightAudience != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82445DA0, entityStrategyPinataAnimalIdConfirmFightAudienceIntendToDo);

// entityStrategyPinataAnimalIdConfirmFightAudienceTick(strategy): an open invite (a fight set, its mode not 4) the
// animal accepts is done with; otherwise the invite is dropped, the controller cleared and the animal does something
// else.
void entityStrategyPinataAnimalIdConfirmFightAudienceTick(entityStrategyPinataAnimalInst_s* strategy) {
  scenecontrol::entitySceneControlPinataFightAudienceInst_s* invite = Invite(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  if (invite != nullptr && invite->fight2Controller != nullptr && invite->mode != kAudienceModeDone && scenecontrol::meAcceptInvite(invite, actor) != 0) {
    strategy->_fightAudience.fightAudience = nullptr;
    return;
  }
  strategy->_fightAudience.fightAudience = nullptr;
  entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82445DC8, entityStrategyPinataAnimalIdConfirmFightAudienceTick);

}  // namespace detip::native::entity
