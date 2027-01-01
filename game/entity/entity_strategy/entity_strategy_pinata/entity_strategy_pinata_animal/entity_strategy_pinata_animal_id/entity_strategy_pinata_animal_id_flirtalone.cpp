// entity_strategy_pinata_animal_id_flirtalone, native: the FlirtAlone strategy: an animal flirts by itself (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_flirtalone.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateFlirt = 134;
constexpr int32_t kSubStateDone = 160;
constexpr uint32_t kRequirementFlirt = 3;  // the flirt requirement of the tag's requirements unit (+12)
constexpr uint32_t kBonusFlirt = 7;        // the accessories' bonus the requirement is given

}  // namespace

// entityStrategyPinataAnimalIdFlirtAloneInit(strategy): the flirting starts (sub state 134).
void entityStrategyPinataAnimalIdFlirtAloneInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdFlirtAlone_meSetSubState(strategy, kSubStateFlirt);
}
DETIP_NATIVE(sub_8245B488, entityStrategyPinataAnimalIdFlirtAloneInit);

// entityStrategyPinataAnimalIdFlirtAloneTick(strategy): once the flirt's goals are done (160) the animal does
// something else.
void entityStrategyPinataAnimalIdFlirtAloneTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  actor::actorMindInst_s* mind = Mind(strategy);
  if (subState == kSubStateFlirt) {
    if (GoalListEmpty(mind)) {
      strategy->subState = kSubStateDone;
    }
  } else if (subState == kSubStateDone) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_8245B490, entityStrategyPinataAnimalIdFlirtAloneTick);

// entityStrategyPinataAnimalIdFlirtAloneCanDo(strategy): 1 for a grown animal whose flirt requirement (its tag's
// requirements unit +12) is met, given its accessories' bonus 7.
float entityStrategyPinataAnimalIdFlirtAloneCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float result = 0.0f;
  if (actor->_pinata.isMature != 0) {
    pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
    const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
    const requirements::reqAnimal_Structure_s* requirement = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[kRequirementFlirt]) : nullptr;
    int32_t bonus = pinataactor::pinataactorAccessoryGetBonus(actor, kBonusFlirt);
    if (requirements::requirementsMet(juice->garden, requirement, nullptr, 0, actor, &bonus) != 0) {
      result = 1.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_8245B3F8, entityStrategyPinataAnimalIdFlirtAloneCanDo);

// entityStrategyPinataAnimalIdFlirtAlone_meSetSubState(strategy, subState): sub state 134 plays the flirt transition
// and waits until the animal stands.
void entityStrategyPinataAnimalIdFlirtAlone_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  if (static_cast<int32_t>(subState) != kSubStateFlirt) {
    return;
  }
  AddTransitionThenStand(mind, kTransitionFlirt);
}
DETIP_NATIVE(sub_8245B358, entityStrategyPinataAnimalIdFlirtAlone_meSetSubState);

}  // namespace detip::native::entity
