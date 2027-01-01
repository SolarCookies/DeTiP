// entity_strategy_pinata_animal_id_getdrink, native: the GetDrink strategy: a thirsty animal goes for a drink. The
// drink itself is the Drink sub strategy's (entity_strategy_pinata_animal_drink.cpp); GetDrink finds the water, starts
// the drink and gives up after 80 seconds (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_getdrink.cpp).

#include <bit>
#include <limits>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdGetDrink = 1104;
constexpr int32_t kStrategyIdAfterInterrupt = 1212;  // tried when the drink is interrupted (interrupt 0x10040000)
constexpr float kBlockTime = 10.0f;     // 0x8210A9F4
constexpr float kGiveUpTime = 80.0f;    // 0x821616C8

// The modes (the strategy's sub state).
constexpr int32_t kModeEnd = 40;
constexpr int32_t kModeDone = 43;
constexpr int32_t kModeDrinking = 44;
constexpr int32_t kModeExit = 48;
constexpr int32_t kModeStart = 135;

// The Drink sub strategy's modes.
constexpr uint32_t kDrinkModeApproach = 1;
constexpr uint32_t kDrinkModeAbort = 5;

constexpr uint32_t kInterruptDrink = 0x10040000;
constexpr int32_t kRegionGarden = 3;  // supportPinataAvatarGetGardenRegionAtPosition: in the garden
constexpr int32_t kPathsFailing = 1;  // the strategy's _next.when while the animal's paths keep failing
constexpr uint32_t kHasFlagsDrink = 0x4;
constexpr uint32_t kBodyTired = 1120;
constexpr uint32_t kBodyFlies = 1053;
constexpr uint32_t kBodyLandsNear = 1062;
constexpr uint32_t kBodyInGarden = 1139;

constexpr uint32_t kPartitionMaskDrink = 128;
constexpr uint32_t kSourceTypeMask = 0xF0000000;
constexpr uint32_t kSourceTypeDrink = 0x90000000;
constexpr int32_t kTypeDrink = 9;

void CloseSource(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* source = strategy->_drink.foodSource;
  if (source != nullptr) {
    scene::scenePinataFoodSourceCloseRef(source);
    strategy->_drink.foodSource = nullptr;
  }
}

// Mode 43, the drink done: the source closed and the animal stands.
void SetModeDone(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = kModeDone;
  actor::actorMindInst_s* mind = Mind(strategy);
  CloseSource(strategy);
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
}

// meDrinkSomething(strategy, actor, food): food when it is a drink source, else the closest drink source anywhere (in
// the animal's garden region, or outside it for an animal whose body's +1053 and +1139 are both clear); null for none.
scene::scenePinataFoodSource_s* meDrinkSomething([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, scene::scenePinataFoodSource_s* food) {
  if (food != nullptr && (food->flags & kSourceTypeMask) == kSourceTypeDrink) {
    return food;
  }
  actor::actorBodyInst_s* body = ActorBody(actor);
  const int32_t outside = (BodyFlagAt(body, kBodyFlies) == 0 && BodyFlagAt(body, kBodyInGarden) == 0) ? 1 : 0;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  scene::scenePinataFoodSourceSearch_s search = {};
  search.rejectAnswer = outside;
  search.region = static_cast<uint32_t>(kRegionGarden);
  search.exclusive = outside == 0 ? 1 : 0;
  search.type = kTypeDrink;
  scene::scenePartitionInst_s* entry = scene::scenePartitionFindClosest(app::appSceneGetPartitionCubeWorkspace(actor->scene), &pos, 0, kPartitionMaskDrink, scene::meCheckTypeCallback, &search, std::numeric_limits<float>::max());
  return entry != nullptr ? static_cast<scene::scenePinataFoodSource_s*>(static_cast<void*>(entry->object)) : nullptr;
}
DETIP_NATIVE(sub_8245D758, meDrinkSomething);

}  // namespace

// entityStrategyPinataAnimalIdGetDrinkCanDo(strategy): 1 for an animal that drinks, rested or in the garden, whose
// paths have not kept failing (or are flagged failing already).
float entityStrategyPinataAnimalIdGetDrinkCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kHasFlagsDrink) == 0) {
    return 0.0f;
  }
  const uint32_t type = actor->_pinata.tagClass;
  actor::actorBodyInst_s* body = ActorBody(actor);
  const bool rested = (type == 0 || type == 2) && body != nullptr && BodyFlagAt(body, kBodyTired) == 0;
  if (!rested && support::supportPinataAvatarGetGardenRegionAtPosition(actor) != kRegionGarden) {
    return 0.0f;
  }
  if (strategy->_next.when != kPathsFailing && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) != 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8245D220, entityStrategyPinataAnimalIdGetDrinkCanDo);

// entityStrategyPinataAnimalIdGetDrinkIntendToDo(strategy): 1 when there is something to drink (the offered food or
// the closest water); it becomes the drink's intended source, marked directed while a directed command runs.
float entityStrategyPinataAnimalIdGetDrinkIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* food = strategy->_selectorTryToDoTargets.foodSource;
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  scene::scenePinataFoodSource_s* source = meDrinkSomething(strategy, Actor(strategy), food);
  if (source == nullptr) {
    return 0.0f;
  }
  strategy->_drink.wasDirected = strategy->_directed.current.isSet != 0 ? 1u : 0u;
  entityStrategyPinataAnimalDrinkSetIntendedFoodSource(strategy, source);
  return 1.0f;
}
DETIP_NATIVE(sub_8245D2D8, entityStrategyPinataAnimalIdGetDrinkIntendToDo);

// entityStrategyPinataAnimalIdGetDrink_meSetMode(strategy, mode): mode 43 closes the source and stands the animal;
// mode 135 starts the drink (the Drink sub strategy approaching the source's avatar, 80 seconds to give up) and moves
// on to mode 44.
void entityStrategyPinataAnimalIdGetDrink_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) == kModeDone) {
    SetModeDone(strategy);
    return;
  }
  if (static_cast<int32_t>(mode) != kModeStart) {
    return;
  }
  actor::actorMindGoalListClear(ActorMind(actor));
  strategy->_drink.target = static_cast<scene::scenePinataFoodSource_s*>(strategy->_drink.foodSource)->avatar;
  entityStrategyPinataAnimalDrink_meSetMode(strategy, kDrinkModeApproach);
  strategy->idTimer = kGiveUpTime;
  strategy->subState = kModeDrinking;
}
DETIP_NATIVE(sub_8245D3B0, entityStrategyPinataAnimalIdGetDrink_meSetMode);

// entityStrategyPinataAnimalIdGetDrinkExitInterrupted(strategy): the drink aborted, its source closed; the animal
// stands quickly (goal 36) and the strategy ends (mode 48).
void entityStrategyPinataAnimalIdGetDrinkExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  entityStrategyPinataAnimalDrink_meSetMode(strategy, kDrinkModeAbort);
  CloseSource(strategy);
  actor::actorMindGoalListClear(mind);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = kModeExit;
}
DETIP_NATIVE(sub_8245D4B8, entityStrategyPinataAnimalIdGetDrinkExitInterrupted);

// entityStrategyPinataAnimalIdGetDrinkTick(strategy): an undirected drink interrupted (0x10040000) tries strategy 1212
// or picks something else; a flyer that is not landing near and is outside the garden region picks something else.
// While drinking, the drink ends when the Drink sub strategy is done or the 80 seconds run out; once the goals are done
// the animal picks something else.
void entityStrategyPinataAnimalIdGetDrinkTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptDrink) != 0 && strategy->_drink.wasDirected == 0) {
    if (TryToDo(strategy, kStrategyIdAfterInterrupt) == 0) {
      DoSomething(strategy);
    }
    return;
  }
  if (BodyFlagAt(body, kBodyFlies) != 0 && BodyFlagAt(body, kBodyLandsNear) == 0 && support::supportPinataAvatarGetGardenRegionAtPosition(actor) != kRegionGarden) {
    DoSomething(strategy);
    return;
  }
  switch (strategy->subState) {
    case kModeDrinking: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalDrinkTick(strategy, &result) != 0) {
        SetModeDone(strategy);
        return;
      }
      if (std::bit_cast<uint32_t>(strategy->idTimer) == 0) {
        return;
      }
      strategy->idTimer = RunDown(strategy->idTimer, actor->_timer.secs);
      if (strategy->idTimer == 0.0f) {
        SetModeDone(strategy);
      }
      return;
    }
    case kModeEnd:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_drink.foodSource != nullptr) {
        scene::scenePinataFoodSourceCloseRef(strategy->_drink.foodSource);
        strategy->_drink.foodSource = nullptr;
      }
      DoSomething(strategy);
      return;
    case kModeDone:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8245D550, entityStrategyPinataAnimalIdGetDrinkTick);

// entityStrategyPinataAnimalIdGetDrinkInit(strategy): GetDrink is blocked for 10 seconds; the drink starts (mode 135).
void entityStrategyPinataAnimalIdGetDrinkInit(entityStrategyPinataAnimalInst_s* strategy) {
  BlockForTime(strategy, kStrategyIdGetDrink, kBlockTime);
  entityStrategyPinataAnimalIdGetDrink_meSetMode(strategy, kModeStart);
}
DETIP_NATIVE(sub_8245D370, entityStrategyPinataAnimalIdGetDrinkInit);

// entityStrategyPinataAnimalIdGetDrinkRelease(strategy): GetDrink blocked for 10 seconds, the sub state cleared.
void entityStrategyPinataAnimalIdGetDrinkRelease(entityStrategyPinataAnimalInst_s* strategy) {
  BlockForTime(strategy, kStrategyIdGetDrink, kBlockTime);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8245D478, entityStrategyPinataAnimalIdGetDrinkRelease);

}  // namespace detip::native::entity
