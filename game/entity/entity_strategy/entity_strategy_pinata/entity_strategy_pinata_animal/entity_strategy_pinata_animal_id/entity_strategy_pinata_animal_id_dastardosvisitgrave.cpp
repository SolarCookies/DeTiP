// entity_strategy_pinata_animal_id_dastardosvisitgrave, native: the DastardosVisitGrave strategy: Dastardos walks to
// the grave, breaking through what is in his way.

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
constexpr int32_t kStrategyIdCollectSickAnimal = 1070;  // DastardosCollectSickAnimal
constexpr uint32_t kBodyFlagAvoid = 1114;               // set as the walk starts

// The walk breaks through anything in the way: the path ignores what can be broken through, and the mind may.
void BreakThrough(avatar::avatarInst_s* actor) {
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, 0.0f, 1);  // 0x8215C724
  AnimalMind(actor)->_pathIgnore.treatIgnoredAsExtraCost = 1;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosVisitGraveCanDo(strategy): 1 for Dastardos when there is a grave to visit (the
// workspace's +32), else 0.
float entityStrategyPinataAnimalIdDastardosVisitGraveCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (Tag(actor) == kTagDastardos && *scenecontrol::entitySceneControlPinataDastardosWorkspaceGetGrave(Dastardos(actor)) != nullptr) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8244B788, entityStrategyPinataAnimalIdDastardosVisitGraveCanDo);

// entityStrategyPinataAnimalIdDastardosVisitGraveInit(strategy): the actor's rampage hits (+3884) cleared; the visit
// starts (sub state 3).
void entityStrategyPinataAnimalIdDastardosVisitGraveInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  PinataActorPart(actor)->rampageHits = 0;
  strategy->subState = static_cast<int32_t>(kSubStateWalk);
  entityStrategyPinataAnimalIdDastardosVisitGrave_meSetSubState(strategy, kSubStateWalk);
}
DETIP_NATIVE(sub_8244B7C8, entityStrategyPinataAnimalIdDastardosVisitGraveInit);

// entityStrategyPinataAnimalIdDastardosVisitGraveTick(strategy): on the walk to the grave Dastardos goes to collect a
// sick animal when he can, else walks on, breaking through what is in his way; at the grave he is done (hits enabled
// again), a failed walk starts again. Done, his ai picks what he does next.
void entityStrategyPinataAnimalIdDastardosVisitGraveTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t subState = strategy->subState;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  if (subState == static_cast<int32_t>(kSubStateDone)) {
    scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
    return;
  }
  if (subState != static_cast<int32_t>(kSubStateWalk)) {
    return;
  }
  if (support::supportPinataHelperDastardosCanCollectSickAnimal(workspace) != 0) {
    // Retail quirk: without a controller its actor's strategy is read from guest address 2408; here nothing is tried.
    avatar::avatarInst_s* dastardos = DastardosActor(workspace);
    if (dastardos != nullptr) {
      entityStrategyPinataAnimalInst_s* theirs = ActorStrategy(dastardos);
      entityStrategyPinataSelectorTryToDo(theirs, kStrategyIdCollectSickAnimal, &theirs->_selector);
    }
    return;
  }
  BreakThrough(actor);
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  if (reached != 0) {
    actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
    strategy->subState = static_cast<int32_t>(kSubStateDone);
    support::supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, 1);
    return;
  }
  entityStrategyPinataAnimalIdDastardosVisitGrave_meSetSubState(strategy, kSubStateWalk);
}
DETIP_NATIVE(sub_8244B7E8, entityStrategyPinataAnimalIdDastardosVisitGraveTick);

// entityStrategyPinataAnimalIdDastardosVisitGrave_meSetSubState(strategy, subState): the walk turns his hits off and
// sends him to the grave (crossing boundaries, to a destination not made safe), breaking through what is in his way;
// done turns his hits back on.
void entityStrategyPinataAnimalIdDastardosVisitGrave_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Dastardos(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateDone) {
    support::supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, 1);
    return;
  }
  if (subState != kSubStateWalk) {
    return;
  }
  support::supportPinataActorMindGoalAdd_SetHitsEnabledX(mind, 0);
  ml::mlVec grave;
  avatar::avatarPosGet(*scenecontrol::entitySceneControlPinataDastardosWorkspaceGetGrave(workspace), &grave);
  BodyFlag(actor, kBodyFlagAvoid) = 1;
  AdjustSurfaceCosts(mind, 1);
  BreakThrough(actor);
  entityStrategyPinataAnimalMoveContext_s move;
  WalkContext(&move, strategy);
  move.decel = 0;
  move.isWillingToCrossBoundaries = 1;
  move.makeDestinationSafe = 0;
  meMoveToPosition(&move, &grave);
}
DETIP_NATIVE(sub_8244B900, entityStrategyPinataAnimalIdDastardosVisitGrave_meSetSubState);

}  // namespace detip::native::entity
