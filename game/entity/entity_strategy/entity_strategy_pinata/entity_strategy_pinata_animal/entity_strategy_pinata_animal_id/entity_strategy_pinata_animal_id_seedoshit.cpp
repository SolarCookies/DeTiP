// entity_strategy_pinata_animal_id_seedoshit, native: Seedos hit by the player: he drops seeds and goes home (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedoshit.cpp).

#include <bit>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/generator/generator.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kStateHit = 119;
constexpr uint32_t kBodyHittable = 1069;  // body flag byte
constexpr int32_t kStrategyAfterHit = 1185;
constexpr int32_t kStrategySeedosWarpToPerimeter = 1209;

// Seedos's bit in the helpers' flags (the word at 0x83DBEDA8; his bit from the helpers' table, 0x82BA6CE8).
constexpr uint32_t kSeedosHitFlag = 0x1000;

constexpr uint32_t kAbilityA = 59;
constexpr uint32_t kAbilityB = 61;
constexpr uint32_t kSpaceKindSeed = 28;

constexpr float kLeaveChance = std::bit_cast<float>(0x3F666666u);  // 0x82048198: 0.9

// meThrowSeedsAfterImpact(actor, hitType): Seedos drops the seeds a hit knocks out of him, each a seed tag his
// player's seed generator picks, made when the tag is usable. When the garden has no room for a seed he leaves instead
// (strategy 1209, SeedosWarpToPerimeter) nine times in ten. Nonzero when the last seed was made (the seed creation's
// answer, as stage 1 returns it), else 0.
uint32_t meThrowSeedsAfterImpact(avatar::avatarInst_s* actor, uint32_t hitType) {
  player::playerInst_s* player = SeedPlayer();
  const int32_t points = player::playerInstGetPointsBlock(player) != 0 ? static_cast<int32_t>(player::playerInstGetPoints(player)) : 0;
  uint32_t seed = 0;
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  const int32_t count = scenecontrol::entitySceneControlPinataSeedosGetSeedsThisHit(garden, static_cast<int32_t>(hitType));
  if (garden::SpaceCheck2(kSpaceKindSeed) != 0) {
    const float roll = actor::RandomUnit();
    if (!(roll > kLeaveChance)) {
      entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
      entityStrategyPinataSelectorTryToDo(strategy, kStrategySeedosWarpToPerimeter, &strategy->_selector);
      return 0;
    }
  }
  for (int32_t left = count; left > 0; --left) {
    const int32_t tag = generator::generatorSeedGeneratorGetSeedTag(pinataactor::PinataActorOf(actor)->juice.garden, points, 0);
    if (support::supportPinataTagIsUsable(tag) != 0) {
      seed = support::supportPinataAvatarSeedCreateFromHelper(tag, actor);
    }
  }
  return seed;
}
DETIP_NATIVE(sub_824924E8, meThrowSeedsAfterImpact);

}  // namespace

// entityStrategyPinataAnimalIdSeedosHit_meSetSubState(strategy, state): the hit state. Once hit five times he leaves at
// once (strategy 1209); before that abilities 59 and 61 are switched off, he plays the hit transition until standing
// and drops his seeds.
void entityStrategyPinataAnimalIdSeedosHit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, [[maybe_unused]] uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(kStateHit);
  if (seedos->runtime.timesHit >= 5) {
    entityStrategyPinataSelectorTryToDo(strategy, kStrategySeedosWarpToPerimeter, &strategy->_selector);
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityA, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityB, 0);
  AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
  AddTransitionThenStand(mind, kTransitionHit);
  meThrowSeedsAfterImpact(actor, SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden)->runtime.lastHitType);
}
DETIP_NATIVE(sub_824923E8, entityStrategyPinataAnimalIdSeedosHit_meSetSubState);

// entityStrategyPinataAnimalIdSeedosHitInit(strategy): the body not hittable again, Seedos marked hit, then the hit
// state.
void entityStrategyPinataAnimalIdSeedosHitInit(entityStrategyPinataAnimalInst_s* strategy) {
  BodyFlag(Body(strategy), kBodyHittable) = 0;
  uint32_t* flags = player::playerGetHelpersTalkingFlags();
  *flags |= kSeedosHitFlag;
  entityStrategyPinataAnimalIdSeedosHit_meSetSubState(strategy, kStateHit);
}
DETIP_NATIVE(sub_824922F0, entityStrategyPinataAnimalIdSeedosHitInit);

// entityStrategyPinataAnimalIdSeedosHitRelease(strategy): Seedos no longer marked hit.
void entityStrategyPinataAnimalIdSeedosHitRelease([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t* flags = player::playerGetHelpersTalkingFlags();
  *flags &= ~kSeedosHitFlag;
}
DETIP_NATIVE(sub_82492328, entityStrategyPinataAnimalIdSeedosHitRelease);

// entityStrategyPinataAnimalIdSeedosHitTick(strategy): once the hit's goals are done, abilities 59 and 61 enabled; if
// he was hit once he tries strategy 1185, else (or when that fails) he goes home.
void entityStrategyPinataAnimalIdSeedosHitTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (strategy->subState != static_cast<int32_t>(kStateHit)) {
    return;
  }
  if (!GoalListEmpty(ActorMind(actor))) {
    return;
  }
  garden::gardenMain_s* garden = app::appSceneGetGarden(actor->scene);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityA, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityB, 1);
  if (SeedosOf(garden)->runtime.timesHit == 1 && entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterHit, &strategy->_selector) != 0) {
    return;
  }
  support::supportPinataHelperTryToGoHome(strategy);
}
DETIP_NATIVE(sub_82492350, entityStrategyPinataAnimalIdSeedosHitTick);

}  // namespace detip::native::entity
