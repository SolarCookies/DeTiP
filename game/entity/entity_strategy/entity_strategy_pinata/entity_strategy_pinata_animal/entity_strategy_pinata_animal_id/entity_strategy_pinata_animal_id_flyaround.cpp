// entity_strategy_pinata_animal_id_flyaround, native: the FlyAround strategy: a flying animal flies about (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_flyaround.cpp).

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr float kLandTime = 60.0f;        // 0x821611C0
constexpr float kLongFlightOdds = 0.2f;   // 0x820C92DC
constexpr float kShortFlight = 5.0f;      // 0x820E6E90
constexpr float kLongFlight = 10.0f;      // 0x8210A9F4
constexpr float kLandRadius = 150.0f;     // 0x82161730
constexpr float kLandMinTime = 20.0f;     // 0x8215C718
constexpr float kLandMaxTime = 40.0f;     // 0x820E6E9C

constexpr uint32_t kBodyFlies = 1053;     // the body flies by itself
constexpr uint32_t kBodyInGarden = 1139;
constexpr uint32_t kBodyAtGardenEdge = 1140;
constexpr uint32_t kHasFlagsFly = 0x2;    // the juice's runtime flags: the kind can fly

// The requirements of the tag's requirements unit the flight ends on: +4 (or the just for fun +108 while +104 is set)
// and +20 (or the just for fun +104 itself).
constexpr uint32_t kRequirementFirst = 1;
constexpr uint32_t kRequirementSecond = 5;

int32_t RequirementMet(avatar::avatarInst_s* actor, const requirements::reqAnimal_Structure_s* requirement) {
  return requirements::requirementsMet(Juice(actor)->garden, requirement, nullptr, 0, actor, nullptr);
}

// A destination near the animal for its landing (in the region the flight keeps), within the land radius.
int32_t SelectLandPoint(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* pos) {
  return support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, pos, 0, strategy->_flyAround.flyRegion, 0, 1, 0.0f, kLandRadius);
}

// meShouldAbortFlying(strategy): 0 for a body that flies by itself; else 1 when the first requirement (+4, or +108 in
// just for fun when +104 is set; skipped when the strategy's +3856 is set) or the second (+20, or +104 itself in just
// for fun) is met.
int32_t meShouldAbortFlying(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (BodyFlagAt(ActorBody(actor), kBodyFlies) != 0) {
    return 0;
  }
  const bool justForFun = player::playerInstGetJustForFunFlag() != 0;
  if (strategy->_visit.hasTriedToVisit == 0) {
    const requirements::requirementsManagerUnit_s* unit = Juice(actor)->requirementsUnit;
    const requirements::reqAnimal_Structure_s* requirement = nullptr;
    if (unit != nullptr) {
      requirement = justForFun && unit->justForFun5 != nullptr ? unit->justForFun1 : unit->requirements[kRequirementFirst];
    }
    if (RequirementMet(actor, requirement) != 0) {
      return 1;
    }
  }
  const requirements::requirementsManagerUnit_s* unit = Juice(actor)->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = nullptr;
  if (unit != nullptr) {
    requirement = justForFun ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->justForFun5) : nullptr;
    if (requirement == nullptr) {
      requirement = unit->requirements[kRequirementSecond];
    }
  }
  return RequirementMet(actor, requirement) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8245B8F8, meShouldAbortFlying);

}  // namespace

// entityStrategyPinataAnimalIdFlyAroundInit(strategy): the animal flies about for 5 to 10 seconds (one time in five 10
// to 20), then lands near where it is (crossing reluctant surfaces when it has to) or, with nowhere to land, anywhere.
void entityStrategyPinataAnimalIdFlyAroundInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityMindPinataAnimalInst_s* animalMind = AnimalMind(actor);
  strategy->_flyAround.aborted = 0;
  const float odds = actor::RandomUnit();
  const float span = odds > kLongFlightOdds ? kShortFlight : kLongFlight;
  const float time = span + actor::RandomUnit() * span;
  actor::actorMindGoal_s* fly = support::supportPinataActorMindGoalAdd_FlyAroundX(mind, time);
  strategy->_flyAround.flyRegion = BodyFlagAt(ActorBody(actor), kBodyFlies) != 0 ? 3 : 2;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 0);
  ml::mlVec landing;
  bool found = SelectLandPoint(strategy, &landing, &pos) != 0;
  if (!found) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(animalMind, 1);
    found = SelectLandPoint(strategy, &landing, &pos) != 0;
  }
  if (found) {
    support::supportPinataActorMindGoalAdd_LandAtPointX(mind, &landing, 0, kLandMinTime, kLandMaxTime);
  }
  const int32_t region = strategy->_flyAround.flyRegion;
  AddLandAnywhere(mind, region, kLandTime, found ? 1u : 0u, 1);
  GoalAs<actor::actorMindGoal_FlyAround_s>(fly)->extra.flyRegion = strategy->_flyAround.flyRegion;
}
DETIP_NATIVE(sub_8245B560, entityStrategyPinataAnimalIdFlyAroundInit);

// entityStrategyPinataAnimalIdFlyAroundCanDo(strategy): 1 for an animal that can fly whose body's fly block timer is
// not running, else 0.
float entityStrategyPinataAnimalIdFlyAroundCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kHasFlagsFly) == 0) {
    return 0.0f;
  }
  if (EntityBody(ActorBody(actor))->noFlyTimer > 0.0f) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8245B4D0, entityStrategyPinataAnimalIdFlyAroundCanDo);

// entityStrategyPinataAnimalIdFlyAroundIntendToDo(strategy): 0 when the flight should be aborted, else 1.
float entityStrategyPinataAnimalIdFlyAroundIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return meShouldAbortFlying(strategy) != 0 ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_8245B518, entityStrategyPinataAnimalIdFlyAroundIntendToDo);

// entityStrategyPinataAnimalIdFlyAroundRelease(strategy): reluctant surfaces avoided again; an animal neither in the
// garden nor at its edge is warped to the nearest safe point of region 2.
void entityStrategyPinataAnimalIdFlyAroundRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 0);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (BodyFlagAt(body, kBodyInGarden) != 0 || BodyFlagAt(body, kBodyAtGardenEdge) != 0) {
    return;
  }
  ml::mlVec safe;
  support::supportPinataActorGetNearestSafeInRegion(actor, &safe, 2, 0, 1);
  support::supportPinataActorPosWarp(actor, &safe);
}
DETIP_NATIVE(sub_8245B7D0, entityStrategyPinataAnimalIdFlyAroundRelease);

// entityStrategyPinataAnimalIdFlyAroundTick(strategy): once the flight should end the animal lands anywhere (in the
// flight's region, within 60), once only; when its goals are done it picks something else.
void entityStrategyPinataAnimalIdFlyAroundTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  if (strategy->_flyAround.aborted == 0 && meShouldAbortFlying(strategy) != 0) {
    actor::actorMindGoalListClear(mind);
    const int32_t region = strategy->_flyAround.flyRegion;
    AddLandAnywhere(mind, region, kLandTime, 0, 1);
    strategy->_flyAround.aborted = 1;
  }
  if (GoalListEmpty(Mind(strategy))) {
    DoSomething(strategy);
  }
}
DETIP_NATIVE(sub_8245B848, entityStrategyPinataAnimalIdFlyAroundTick);

}  // namespace detip::native::entity
