// entity_strategy_pinata_animal_id_seedoslookforseeds, native: Seedos looks around the garden for seeds to collect
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedoslookforseeds.cpp).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdLookForSeeds = 1205;
constexpr uint32_t kInterruptMask = 0x10000080;
constexpr const char* kPostfixLookDown = "lookdown";  // 0x8213452C
constexpr uint32_t kPostfixSize = 16;

constexpr uint32_t kStateFidget = 54;
constexpr uint32_t kStateNoPath = 56;
constexpr uint32_t kStateSearch = 89;
constexpr uint32_t kStateWalk = 102;

constexpr uint32_t kRegionTypeGarden = 2;
constexpr uint32_t kRegionTypeExcluded = 3;
constexpr uint32_t kRegionFlagSearchExcluded = 4;
constexpr uint32_t kSearchKind = 4;

constexpr float kFidgetMin = 2.0f;      // 0x820E6F80
constexpr float kFidgetMax = 4.0f;      // 0x8216118C
constexpr float kWalkMinRange = 48.0f;  // 0x82161844
constexpr float kWalkMaxRange = 256.0f;  // 0x821611CC

// The garden's first region of a type (the regions of the garden's scene), or null.
scene::sceneRegion_s* FindRegion(garden::gardenMain_s* garden, uint32_t type) {
  return app::appSceneFindRegionById(garden::gardenMainGetScene(garden), type);
}

// The fidget: the goals replaced by the fidget transition, then a wait of 2 to 4 seconds.
void AddFidget(actor::actorMindInst_s* mind) {
  actor::actorMindGoalListClear(mind);
  AddTransitionGoal(mind, kTransitionFidget);
  AddWaitGoal(mind, kFidgetMin, kFidgetMax);
}

}  // namespace

// entityStrategyPinataAnimalIdSeedosLookForSeedsInit(strategy): a look time picked between the parameters' least and
// most, the surface costs set without crossing boundaries, the body's anim postfix looking down, and the walk starts
// (102).
void entityStrategyPinataAnimalIdSeedosLookForSeedsInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const auto* params = reinterpret_cast<const SeedosLookForSeedsParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdLookForSeeds));
  const float roll = actor::RandomUnit();
  const float low = params->lookTimeMin;
  const float span = params->lookTimeMax - low;
  strategy->idTimer = low + span * roll;
  AdjustSurfaceCosts(ActorMind(actor), 0);
  actor::actorBodyInst_s* body = ActorBody(actor);
  body->_anim.animPostfixSet = 1;
  CopyName(body->_anim.animPostfix, kPostfixSize, kPostfixLookDown);
  entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, kStateWalk);
}
DETIP_NATIVE(sub_82493058, entityStrategyPinataAnimalIdSeedosLookForSeedsInit);

// entityStrategyPinataAnimalIdSeedosLookForSeedsTick(strategy): the look timer runs down. Walking (102), once it is out
// Seedos stops looking and tries to go home; arrived he searches (89); interrupted, or failing to get there, he walks
// again unless pathing has failed a lot, when he fidgets (54). After a search or a fidget, once the goals are done, he
// walks again (56 at once).
void entityStrategyPinataAnimalIdSeedosLookForSeedsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask);
  if (std::bit_cast<uint32_t>(strategy->idTimer) != 0) {
    const float left = strategy->idTimer - actor->_timer.secs;
    strategy->idTimer = std::max(left, 0.0f);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateFidget:
    case kStateSearch:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, kStateWalk);
      }
      return;
    case kStateNoPath:
      entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, kStateWalk);
      return;
    case kStateWalk: {
      if (!(strategy->idTimer > 0.0f)) {
        Body(strategy)->_anim.animPostfixSet = 0;
        support::supportPinataHelperTryToGoHome(strategy);
        return;
      }
      uint32_t reached = 0;
      const bool moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0;
      if (!moved && interrupted == 0) {
        return;
      }
      if (moved && interrupted == 0 && reached != 0) {
        entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, kStateSearch);
        return;
      }
      avatar::avatarInst_s* walker = Actor(strategy);
      if (support::supportPinataAStarHasPathingFailedLots(walker) == 0) {
        entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, kStateWalk);
        return;
      }
      strategy->subState = static_cast<int32_t>(kStateFidget);
      AddFidget(ActorMind(walker));
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82493178, entityStrategyPinataAnimalIdSeedosLookForSeedsTick);

// entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(strategy, subState): 102 walks to a free spot 48 to 256
// from Seedos in the garden (the excluded region marked for the search and lifted after), or without one he goes home;
// 89 bends down and picks up a seed or, half the time, nothing; 54 fidgets.
void entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateFidget) {
    AddFidget(mind);
    return;
  }
  if (subState == kStateSearch) {
    AddTransitionThenStand(mind, kTransitionBendDown);
    const bool nothing = ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), 0.5f) != 0;
    AddTransitionThenStand(mind, nothing ? kTransitionPickUpNothing : kTransitionPickUp);
    return;
  }
  if (subState != kStateWalk) {
    return;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* grid = avatarGetPathObjectSurfaces(actor);
  const float size = body->actor->scale.z * body->radius;
  garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
  const ml::mlVec pos = AvatarPos(actor);
  // Retail quirk: without an excluded region the original marks the flags of guest address 0 plus the offsets; natively
  // nothing is marked then.
  scene::sceneRegion_s* excluded = FindRegion(garden, kRegionTypeExcluded);
  if (excluded != nullptr) {
    const uint32_t flags = *scene::sceneRegionGetFlags(excluded) | kRegionFlagSearchExcluded;
    *scene::sceneRegionGetFlags(excluded) = flags;
    uint32_t* allUnits = scene::sceneRegionWorkspaceGetAllUnitsFlags(scene::sceneRegionGetWorkspace(excluded));
    *allUnits |= flags;
  }
  const scene::sceneRegion_s* region = FindRegion(garden, kRegionTypeGarden);
  ml::mlVec spot{};
  const int32_t found = scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(app::appSceneGetAStarWorkspace(scene), nullptr, &pos, kWalkMinRange, kWalkMaxRange, size, region, nullptr, &spot, kSearchKind, 0, size, grid, 0, 0);
  garden::gardenRegionSetExclusionRegion(garden, kRegionTypeExcluded, 0);
  if (found == 0) {
    Body(strategy)->_anim.animPostfixSet = 0;
    support::supportPinataHelperTryToGoHome(strategy);
    return;
  }
  entityStrategyPinataAnimalMoveContext_s move;
  DefaultMoveContext(&move, strategy);
  move.urgency = 0.5f;
  move.allowClipping = 1;
  move.radiusThreshold = -1.0f;
  meMoveToPosition(&move, &spot);
}
DETIP_NATIVE(sub_824933C8, entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState);

// entityStrategyPinataAnimalIdSeedosLookForSeedsRelease(strategy): the body's anim postfix dropped.
void entityStrategyPinataAnimalIdSeedosLookForSeedsRelease(entityStrategyPinataAnimalInst_s* strategy) {
  Body(strategy)->_anim.animPostfixSet = 0;
}
DETIP_NATIVE(sub_82493160, entityStrategyPinataAnimalIdSeedosLookForSeedsRelease);

}  // namespace detip::native::entity
