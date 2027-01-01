// entity_strategy_pinata_animal_id_seedosaftertalk, native: what Seedos does once the player talked to him (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedosaftertalk.cpp).

#include "core/native.h"

#include <algorithm>
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator/generator.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kAbilityTalk = 19;
constexpr uint32_t kStateLeave = 43;
constexpr uint32_t kStateTalked = 134;

constexpr int32_t kNoSeed = 1;                 // the seed tag that means none
constexpr int32_t kTagGiftSeed = 441;          // the seed of a player with stat 9218
constexpr uint32_t kStatGiftSeed = 9218;
constexpr int32_t kStrategySeedosInspectPlants = 1204;
constexpr uint32_t kMsgAnimEvent = 11;         // its action's kind the event id
constexpr uint16_t kAnimEventThrow = 85;
constexpr uint32_t kMsgCanTalk = 582;          // +4 cleared: he cannot be talked to

// Message 582: whether the avatar can be talked to (+4).
struct MsgCanTalk_s {
  obj::objMsg_s header;
  uint32_t canTalk;
};

}  // namespace

// entityStrategyPinataAnimalIdSeedosAfterTalkInit(strategy): the talk counted (a pending speech dropped from his
// speechbank), the seed he gives chosen (441 for a player with stat 9218, else one his player's seed generator
// picks), its assets loaded and his talk ability disabled; then he reacts to the talk (134).
void entityStrategyPinataAnimalIdSeedosAfterTalkInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = app::appSceneGetGarden(actor->scene);
  player::playerInst_s* player = SeedPlayer();
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(garden);
  ++seedos->runtime.timesTalked;
  int32_t speech = -1;
  if (seedos->runtime.waitingForFirstTalk != 0) {
    seedos->runtime.waitingForFirstTalk = 0;
    speech = 0;
  } else if (seedos->runtime.waitingForSecondTalk != 0) {
    seedos->runtime.waitingForSecondTalk = 0;
    speech = 1;
  }
  if (speech >= 0) {
    avatar::avatarInst_s* helper = seedos->seedosActor;
    if (helper != nullptr && pinataactor::PinataActorOf(helper)->speechbank != nullptr) {
      pinataactor::pinataactorSpeechbankInstRemoveType0(pinataactor::PinataActorOf(helper)->speechbank, static_cast<uint32_t>(speech));
    }
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatGiftSeed, SeedPlayer()) != 0) {
    strategy->_seedosThrowSeed.seedTag = kTagGiftSeed;
  } else {
    const int32_t points = player::playerInstGetPointsBlock(player) != 0 ? static_cast<int32_t>(player::playerInstGetPoints(player)) : 0;
    strategy->_seedosThrowSeed.seedTag = generator::generatorSeedGeneratorGetSeedTag(garden, points, 0);
  }
  char name[128];
  uint8_t aid[8];
  stats::statsCommonGetStatsAidFromTag(strategy->_seedosThrowSeed.seedTag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerInitLoadUnit(&strategy->propLoadUnit.unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, &strategy->propLoadUnit.unit, 0, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTalk, 0);
  entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState(strategy, kStateTalked);
}
DETIP_NATIVE(sub_82491C60, entityStrategyPinataAnimalIdSeedosAfterTalkInit);

// entityStrategyPinataAnimalIdSeedosAfterTalkMessage(strategy, msg): his throw (anim event 85) makes the chosen seed,
// and a second one for a player with stat 9218; while this runs he cannot be talked to (582).
void entityStrategyPinataAnimalIdSeedosAfterTalkMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgCanTalk) {
    reinterpret_cast<MsgCanTalk_s*>(msg)->canTalk = 0;
    return;
  }
  if (id != kMsgAnimEvent || static_cast<const actor::actorStrategyActionData_s*>(reinterpret_cast<MsgAction_s*>(msg)->action)->kind != kAnimEventThrow) {
    return;
  }
  const int32_t tag = strategy->_seedosThrowSeed.seedTag;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (tag == kNoSeed) {
    return;
  }
  support::supportPinataAvatarSeedCreateFromHelper(tag, actor);
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatGiftSeed, SeedPlayer()) != 0) {
    support::supportPinataAvatarSeedCreateFromHelper(strategy->_seedosThrowSeed.seedTag, actor);
  }
}
DETIP_NATIVE(sub_82491E70, entityStrategyPinataAnimalIdSeedosAfterTalkMessage);

// entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState(strategy, state): 134 throws a seed when he gives one
// (else he goes on as 43); 43 inspects the plants while he has talks left and is not going home, else he tries to go
// home.
void entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateTalked) {
    if (entityStrategyPinataAnimalIdSeedosAfterTalk_meShouldGiveSeed(strategy) != 0) {
      AddTransitionThenStand(mind, kTransitionThrow);
      return;
    }
    strategy->subState = static_cast<int32_t>(kStateLeave);
  } else if (state != kStateLeave) {
    return;
  }
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(app::appSceneGetGarden(Actor(strategy)->scene));
  if (seedos->runtime.timesTalked < seedos->numTalksBeforeLeave && seedos->runtime.isGoingHome == 0) {
    entityStrategyPinataSelectorTryToDo(strategy, kStrategySeedosInspectPlants, &strategy->_selector);
  } else {
    support::supportPinataHelperTryToGoHome(strategy);
  }
}
DETIP_NATIVE(sub_82491F40, entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState);

// entityStrategyPinataAnimalIdSeedosAfterTalk_meShouldGiveSeed(strategy): 1 when a seed is due for sure (the watered
// bonus, which is then used up), else by chance: the garden's chance for his talk count (capped at 5).
uint32_t entityStrategyPinataAnimalIdSeedosAfterTalk_meShouldGiveSeed(entityStrategyPinataAnimalInst_s* strategy) {
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(pinataactor::PinataActorOf(Actor(strategy))->juice.garden);
  if (!(seedos->runtime.wateredBonusTimer <= 0.0f)) {  // ble: a NaN counts as due
    seedos->runtime.wateredBonusTimer = 0.0f;
    return 1;
  }
  int32_t talks = seedos->runtime.timesTalked;
  talks = std::min(talks, 5);
  // The chances are read from +224 by the talk count: the word before seedAfterTalkChances for no talk yet.
  const float chance = talks == 0 ? seedos->runSpeeds[scenecontrol::kSeedosPerHit - 1] : seedos->seedAfterTalkChances[talks - 1];
  const float roll = actor::RandomUnit();
  return roll > chance ? 0 : 1;
}
DETIP_NATIVE(sub_82492058, entityStrategyPinataAnimalIdSeedosAfterTalk_meShouldGiveSeed);

// entityStrategyPinataAnimalIdSeedosAfterTalkRelease(strategy): the talk assets freed and the talk ability enabled.
void entityStrategyPinataAnimalIdSeedosAfterTalkRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->propLoadUnit.unit);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityTalk, 1);
}
DETIP_NATIVE(sub_82491DF8, entityStrategyPinataAnimalIdSeedosAfterTalkRelease);

// entityStrategyPinataAnimalIdSeedosAfterTalkTick(strategy): once the talk's goals are done, Seedos leaves.
void entityStrategyPinataAnimalIdSeedosAfterTalkTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != static_cast<int32_t>(kStateTalked)) {
    return;
  }
  if (!GoalListEmpty(Mind(strategy))) {
    return;
  }
  entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState(strategy, kStateLeave);
}
DETIP_NATIVE(sub_82491E40, entityStrategyPinataAnimalIdSeedosAfterTalkTick);

}  // namespace detip::native::entity
