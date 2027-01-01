// entity_strategy_pinata_animal_id_dastardostalktoruffians, native: the DastardosTalkToRuffians strategy: Dastardos
// walks to a spot in his region and talks to his ruffians.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr uint32_t kSubStateWalk = 3;
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateTalk = 137;
constexpr int32_t kRegionWithin = 2;      // the region the spot is in
constexpr int32_t kRegionExclude = 3;     // the one it is not in
constexpr float kNearPointFactor = 6.0f;  // 0x821319B0

// The first region whose first word (stage 1 calls it the type; it is the region's id) is `id`, or null.
const scene::sceneRegion_s* FindRegion(scene::sceneRegionWorkspace_s* regions, int32_t id) {
  ds::dsList2_s* list = scene::sceneRegionWorkspaceGetRegionList(regions);
  for (const uint8_t* entry = list->base; entry < static_cast<const uint8_t*>(list->top); entry += list->blockSize) {
    const auto* region = reinterpret_cast<const scene::sceneRegion_s*>(entry);
    if (static_cast<int32_t>(scene::sceneRegionGetRegionId(region)) == id) {
      return region;
    }
  }
  return nullptr;
}

// Talking to the ruffians: the talk transition, then a wait until he stands.
void StartTalk(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(kSubStateTalk);
  AddTransitionGoal(ActorMind(actor), kTransitionTalkToRuffians);
  AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosTalkToRuffiansInit(strategy): the strategy starts in sub state 3.
void entityStrategyPinataAnimalIdDastardosTalkToRuffiansInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDastardosTalkToRuffians_meSetSubState(strategy, kSubStateWalk);
}
DETIP_NATIVE(sub_8244AA28, entityStrategyPinataAnimalIdDastardosTalkToRuffiansInit);

// entityStrategyPinataAnimalIdDastardosTalkToRuffiansTick(strategy): 3 hands him back to his ai when no spot was found
// (and goes on walking regardless), and once there talks (137) or, when the walk failed, hands him back; 137 hands him
// back once the talk is over.
void entityStrategyPinataAnimalIdDastardosTalkToRuffiansTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (subState == static_cast<int32_t>(kSubStateWalk)) {
    const ml::mlVec& spot = strategy->_dastardosTalkToRuffians.destPos;
    if (spot.x == 0.0f && spot.y == 0.0f && spot.z == 0.0f) {  // 0x8215C724
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
    }
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
      return;
    }
    if (reached == 0) {
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    }
    if (GoalListEmpty(ActorMind(actor))) {
      StartTalk(strategy);
    }
  } else if (subState == static_cast<int32_t>(kSubStateTalk)) {
    if (GoalListEmpty(ActorMind(actor))) {
      scenecontrol::entitySceneControlPinataDastardosWorkspace_s* again = Dastardos(actor);
      strategy->subState = static_cast<int32_t>(kSubStateDone);
      scenecontrol::entitySceneControlPinataDastardosDoSomething(again);
    }
  }
}
DETIP_NATIVE(sub_8244AA30, entityStrategyPinataAnimalIdDastardosTalkToRuffiansTick);

// entityStrategyPinataAnimalIdDastardosTalkToRuffians_meSetSubState(strategy, subState): 3 picks a random spot of the
// region 2 outside region 3 (looked up in the regions of the garden's scene), a safe point near it, and walks there
// (the spot cleared when either fails); 43 hands him back to his ai; 137 talks to the ruffians.
void entityStrategyPinataAnimalIdDastardosTalkToRuffians_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  actor::actorBodyInst_s* body = ActorBody(actor);
  garden::gardenMain_s* garden = Garden(actor);
  strategy->subState = static_cast<int32_t>(subState);
  ml::mlVec& spot = strategy->_dastardosTalkToRuffians.destPos;
  if (subState == kSubStateWalk) {
    scene::sceneRegionWorkspace_s* regions = scene::appSceneGetRegionWorkspace(garden::gardenMainGetScene(garden));
    const scene::sceneRegion_s* within = FindRegion(regions, kRegionWithin);
    const scene::sceneRegion_s* exclude = FindRegion(regions, kRegionExclude);
    ml::mlVec point;
    if (scene::sceneRegionGetRandomPosInRegion(scene::appSceneGetRegionWorkspace(scene), within, exclude, &point) != 0) {
      const float radius = BodySize(body) * kNearPointFactor;
      if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &point, 1, 0, 0, 0, 0.0f, radius) != 0) {
        entityStrategyPinataAnimalMoveContext_s move;
        meMoveToPosition(WalkContext(&move, strategy), &spot);
        return;
      }
    }
    spot = {};
  } else if (subState == kSubStateDone) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(garden::gardenMainGetDastardosWorkspace(garden));
  } else if (subState == kSubStateTalk) {
    AddTransitionGoal(ActorMind(actor), kTransitionTalkToRuffians);
    AddWaitForBodyFlag(ActorMind(actor), kBodyFlagIsStanding, 1);
  }
}
DETIP_NATIVE(sub_8244AB80, entityStrategyPinataAnimalIdDastardosTalkToRuffians_meSetSubState);

}  // namespace detip::native::entity
