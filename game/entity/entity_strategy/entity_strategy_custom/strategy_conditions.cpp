// custom strategies, native only: the conditions of the programs (strategy_conditions.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_conditions.h"

#include <algorithm>

#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

constexpr float kSecondsPerHour = 3600.0f;

bool IsWithin(const Condition& condition, float value) {
  return value >= condition.least && value <= condition.most;
}

// Whether the garden's hour is in the condition's; from 20 to 6 goes over midnight.
bool IsHour(entityStrategyPinataAnimalInst_s* strategy, const Condition& condition) {
  const float hour = app::appSceneGetClockState(Actor(strategy)->scene)->time / kSecondsPerHour;
  return condition.least <= condition.most ? IsWithin(condition, hour) : hour >= condition.least || hour <= condition.most;
}

}  // namespace

bool Passes(entityStrategyPinataAnimalInst_s* strategy, const VariableValues& variables, const Condition& condition) {
  const auto passes = [&](const Condition& part) { return Passes(strategy, variables, part); };
  avatar::avatarInst_s* const target = strategy->_now.target;
  switch (condition.kind) {
    case ConditionKind::kAll:
      return std::ranges::all_of(condition.parts, passes);
    case ConditionKind::kAny:
      return std::ranges::any_of(condition.parts, passes);
    case ConditionKind::kNot:
      return std::ranges::none_of(condition.parts, passes);
    case ConditionKind::kBodyFlag:
      return (pinataactor::PinataBodyOf(Body(strategy))->flags[condition.index] != 0) == condition.wanted;
    case ConditionKind::kHasTarget:
      return (target != nullptr) == condition.wanted;
    case ConditionKind::kChance:
      return actor::RandomUnit() < condition.most;
    case ConditionKind::kTargetDistance:
      return target != nullptr && IsWithin(condition, avatar::avatarPosGetDistanceToAvatar(Actor(strategy), target));
    case ConditionKind::kHour:
      return IsHour(strategy, condition);
    case ConditionKind::kHappiness:
      return IsWithin(condition, static_cast<float>(entityBodyPinataHappyMeterGetValue(EntityPinataBodyOf(Body(strategy)))));
    case ConditionKind::kVariable:
      return IsWithin(condition, variables[condition.index]);
  }
  return false;
}

}  // namespace detip::native::entity::custom
