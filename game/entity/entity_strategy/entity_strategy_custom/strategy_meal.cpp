// custom strategies, native only: the eat step (strategy_meal.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_meal.h"

#include <utility>

#include "game/entity/entity_strategy/entity_strategy_decl_eat.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id04.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

constexpr int32_t kAnimalClass = 0;
constexpr uint32_t kFlagTimeToEat = 39;  // TimeLineShouldEat

// _now.when and _next.when: food the animal is given. By itself a resident goes for sweets and bad seeds only.
constexpr int32_t kOffered = 1;
constexpr uint32_t kEatByDiet = 2;  // the requirement the food has to meet

// The eat's modes (entity_strategy_pinata_animal_eat.cpp). It ends in the bite after the last one, or coughing up what it
// had, and in done when it came to nothing.
constexpr int32_t kModeBite = 8;
constexpr int32_t kModeDone = 9;
constexpr int32_t kModeCoughUp = 11;

// Asks GetFood for the food, or for the closest there is, as an order of the player does
// (entity_strategy_pinata_animal_directed.cpp): outside its meal times an animal only takes sweets. GetFood leaves its choice,
// with a reference to it, as the intended food source.
bool ChooseFood(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* offered) {
  uint8_t& timeToEat = pinataactor::PinataBodyOf(Body(strategy))->flags[kFlagTimeToEat];
  const uint8_t wasTimeToEat = std::exchange(timeToEat, uint8_t{1});
  const int32_t next = std::exchange(strategy->_next.when, kOffered);
  strategy->_selectorTryToDoTargets.foodSource = offered;
  const bool chosen = entityStrategyPinataAnimalIdGetFoodCanDo(strategy) > 0.0f && entityStrategyPinataAnimalIdGetFoodIntendToDo(strategy) > 0.0f;
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  strategy->_next.when = next;
  timeToEat = wasTimeToEat;
  return chosen;
}

}  // namespace

bool StartMeal(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* food) {
  scene::scenePinataFoodSource_s* const offered = food != nullptr && food->_pinata.tagClass != kAnimalClass ? support::supportPinataMsg_Send_GetFoodSource(food) : nullptr;
  if ((food != nullptr && offered == nullptr) || !ChooseFood(strategy, offered)) {
    return false;
  }
  entityStrategyPinataAnimalEat_s& eat = strategy->_eat;
  eat.foodSource = eat.intendedFoodSource;
  eat.hasOpenedFoodSourceRef = 1;
  eat.intendedFoodSource = nullptr;
  eat.hasOpenedIntendedFoodSourceRef = 0;
  strategy->_now.when = kOffered;
  if (entityStrategyPinataAnimalEatBegin(strategy, kEatByDiet) == 0) {
    LeaveMeal(strategy);
    return false;
  }
  return true;
}

Meal TickMeal(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t mode = strategy->_eat.mode;
  // The food can be let go from outside (message 167), and the eat looks at it before it looks whether it is there.
  if (strategy->_eat.foodSource == nullptr && mode != kModeDone && mode != kModeCoughUp) {
    return Meal::kLeft;
  }
  uint32_t reached = 0;
  uint32_t abandoned = 0;
  if (entityStrategyPinataAnimalEatTick(strategy, &reached, &abandoned) == 0) {
    return Meal::kGoesOn;
  }
  const bool eaten = abandoned == 0 && (strategy->_eat.mode == kModeBite || strategy->_eat.mode == kModeCoughUp);
  return eaten ? Meal::kEaten : Meal::kLeft;
}

bool LeaveMeal(entityStrategyPinataAnimalInst_s* strategy) {
  const bool bitten = strategy->_eat.rememberEating != 0;
  entityStrategyPinataAnimalEatExitInterrupted(strategy);
  strategy->_now.when = 0;
  return bitten;
}

}  // namespace detip::native::entity::custom
