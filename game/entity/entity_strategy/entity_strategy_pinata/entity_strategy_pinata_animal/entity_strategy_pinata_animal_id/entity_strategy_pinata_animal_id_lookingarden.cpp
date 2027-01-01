// entity_strategy_pinata_animal_id_lookingarden, native: the LookInGarden strategy: a visitor looks into the garden
// from outside (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_lookingarden.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kStrategyLookInGarden = 1137;
constexpr int32_t kSubStateMoveOutside = 3;
constexpr int32_t kSubStateLook = 151;

// The requirement the visitor is measured against: its tag's first (requirement index 1).
constexpr uint32_t kRequirementResidency = 1;

// A residency program of a requirements unit (index 0 or 1), or in the just for fun mode the unit's just for fun
// program when it has one (the original tests the unit's +104 and takes its +108).
const requirements::reqAnimal_Structure_s* UnitProgram(const requirements::requirementsManagerUnit_s* unit, uint32_t index) {
  if (player::playerWorkspaceGetJustForFun() != 0 && unit->justForFun5 != nullptr) {
    return unit->justForFun1;
  }
  return unit->requirements[index];
}

}  // namespace

// entityStrategyPinataAnimalIdLookInGardenIntendToDo(strategy): 1 when the animal does not yet meet its tag's first
// requirement but its garden's requirements compare as close to it, else 0.
float entityStrategyPinataAnimalIdLookInGardenIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  garden::gardenMain_s* garden = pinataactor::PinataActorOf(actor)->juice.garden;
  if (requirements::requirementsMetFromTag(garden, actor->_pinata.tag, kRequirementResidency, nullptr, actor) == 0) {
    requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(actor->_pinata.tag);
    if (unit != nullptr) {
      const requirements::reqAnimal_Structure_s* first = UnitProgram(unit, 0);
      const requirements::reqAnimal_Structure_s* second = UnitProgram(unit, 1);
      // The original also passes a ninth argument on the stack that the callee never reads.
      const int32_t close = requirements::requirementsCompare(pinataactor::PinataActorOf(actor)->juice.garden, &first, &second, 0, 0, nullptr, 0, actor);
      --unit->refCount;
      if (close != 0) {
        return 1.0f;
      }
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824719A0, entityStrategyPinataAnimalIdLookInGardenIntendToDo);

// entityStrategyPinataAnimalIdLookInGarden_meSetSubState(strategy, subState): 3 moves outside the perimeter; 151 looks
// at the garden's centre for the strategy's wait, then looks disappointed and stands.
void entityStrategyPinataAnimalIdLookInGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  if (static_cast<int32_t>(subState) == kSubStateMoveOutside) {
    entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy);
    return;
  }
  if (static_cast<int32_t>(subState) != kSubStateLook) {
    return;
  }
  const auto* params = reinterpret_cast<const LookInGardenParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyLookInGarden));
  const mlVec origin = {0.0f, 0.0f, 0.0f};
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &origin, 0);
  const float waitMax = params->waitMax;
  const float waitMin = params->waitMin;
  AddWaitGoal(mind, waitMin, waitMax);
  AddTransitionThenStand(mind, kTransitionDisappoint);
}
DETIP_NATIVE(sub_82471B50, entityStrategyPinataAnimalIdLookInGarden_meSetSubState);

// entityStrategyPinataAnimalIdLookInGardenInit(strategy): the animal moves outside the perimeter (sub state 3).
void entityStrategyPinataAnimalIdLookInGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kSubStateMoveOutside;
  entityStrategyPinataAnimalGardenMoveToOutsidePerimeter(strategy);
}
DETIP_NATIVE(sub_82471A98, entityStrategyPinataAnimalIdLookInGardenInit);

// entityStrategyPinataAnimalIdLookInGardenTick(strategy): while moving (3) a finished move goes on to the look (151,
// the look marked done today) unless the move failed, which picks something else; after the look the animal picks
// something else once its goals are done.
void entityStrategyPinataAnimalIdLookInGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  if (subState == kSubStateMoveOutside) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
      return;
    }
    if (reached == 0) {
      DoSomething(strategy);
      return;
    }
    entityStrategyPinataAnimalIdLookInGarden_meSetSubState(strategy, kSubStateLook);
    strategy->_lookInGarden.doneToday = 1;
    return;
  }
  if (subState == kSubStateLook && GoalListEmpty(ActorMind(Actor(strategy)))) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_82471AA8, entityStrategyPinataAnimalIdLookInGardenTick);

}  // namespace detip::native::entity
