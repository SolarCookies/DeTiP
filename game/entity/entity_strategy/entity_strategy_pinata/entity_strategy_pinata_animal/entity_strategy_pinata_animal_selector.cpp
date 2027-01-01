// entity_strategy_pinata_animal_selector, native: the pinata animal's main strategy selector: its construction, and the
// block time a strategy is held back for after it ran.

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_selector_support.h"
#include "game/pinataactor/pinataactor_body_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kSelectorStrategyCount = 189;

// The builder's strategies.
constexpr int32_t kStrategyIdBecomeResident = 1096;
constexpr int32_t kStrategyIdBuild = 1223;
constexpr uint32_t kBodyFlagWantsToBuild = 54;  // body +1094 (pinataactorBodyInst_s.flags)

// The index of strategyId in a selector's table, -1 when it has none.
int32_t FindStrategy(const entityStrategyPinataSelector_s* selector, int32_t strategyId) {
  const uint32_t count = selector->count;
  const entityStrategyPinataSelectorEntry_s* table = selector->table;
  for (uint32_t i = 0; i < count; ++i) {
    if (table[i].id == strategyId) {
      return static_cast<int32_t>(i);
    }
  }
  return -1;
}

// Native only: the choice between what an animal does in a trap area (roaming on, among others), and how much each of the 27
// species that visit the game's own two has of it (aid_xlsdata_pinata_strategy_main).
constexpr int32_t kStrategyIdSubGardenSelectBehaviour = 1218;
constexpr uint16_t kVisitorsWeight = 300;

using MainWeights = std::array<uint16_t, kSelectorStrategyCount>;

// Native only: the weights an animal has in a scene. Any species may visit a mod's trap area, and one that visits none of the
// game's has no weight for the choice there: it would only stand about and rest after its first round. There it has a
// visitor's; everywhere else the weights are its own.
const uint16_t* WeightsInScene(const uint16_t* own, const entityStrategyPinataSelectorEntry_s* table, int32_t tag, app::appScene_s* scene) {
  if (own == nullptr || scene == nullptr || !app::IsModTrapArea(app::appSceneGetThreadId(scene))) {
    return own;
  }
  static std::map<int32_t, MainWeights> visitors;  // by species, as selectors keep the address
  MainWeights& weights = visitors[tag];
  std::copy_n(own, kSelectorStrategyCount, weights.begin());
  for (uint32_t i = 0; i < kSelectorStrategyCount; ++i) {
    if (table[i].id == kStrategyIdSubGardenSelectBehaviour) {
      weights[i] = kVisitorsWeight;
    }
  }
  return weights.data();
}

void SetBlockTime(entityStrategyPinataSelector_s* selector, int32_t index, float time) {
  selector->runtime[index].repeatFailedTimer = time;
}

}  // namespace

// entityStrategyPinataAnimalSelectorTryToDo(builder) (IDA's name; a builder scene control's, which the source file map
// places here): the builder's animal (+164) tries to become resident, else, when its body wants to build and it is not
// building already, tries to build.
void entityStrategyPinataAnimalSelectorTryToDo(scenecontrol::entitySceneControlPinataBuilderInst_s* builder) {
  avatar::avatarInst_s* const actor = builder->builderActor;
  entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
  if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdBecomeResident, &strategy->_selector) != 0) {
    return;
  }
  if (reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorBody(actor))->flags[kBodyFlagWantsToBuild] == 0) {
    return;
  }
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdBuild) {
    return;
  }
  entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdBuild, &strategy->_selector);
}
DETIP_NATIVE(sub_823AAAB8, entityStrategyPinataAnimalSelectorTryToDo);

// entityStrategyPinataAnimalSelectorConstruct(strategy, scene): the strategy's offers cleared (no entry point), then the
// main selector built from its 189 strategies, the actor's tag's weights, the main table's static runtime record and
// entries. Native only: the custom strategies come after them when there are any (strategy_animal.h), and a visitor of a mod's
// trap area has a visitor's weights (WeightsInScene).
void entityStrategyPinataAnimalSelectorConstruct(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene) {
  entityStrategyPinataSelectorDesc_s desc{};
  desc.count = kSelectorStrategyCount;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  strategy->_selectorTryToDoTargets.handle = nullptr;
  desc.staticTable = entityStrategyPinataAnimalTableStatic(kStrategyTableMain);
  desc.table = entityStrategyPinataAnimalTableEntries(kStrategyTableMain);
  desc.weights = WeightsInScene(SelectorWeights(strategy, scene, kWeightsMain), desc.table, Actor(strategy)->_pinata.tag, scene);
  strategy->_selectorTryToDoTargets.hubIdx = -1;
  entityStrategyPinataSelectorEntryInst_s* const runtime = custom::ExtendSelector(strategy, kStrategyTableMain, &desc, strategy->runtimeTable);
  entityStrategyPinataSelectorConstruct(strategy, &strategy->_selector, &desc, runtime);
}
DETIP_NATIVE(sub_824B1C90, entityStrategyPinataAnimalSelectorConstruct);

// entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, strategyId, time): the strategy held back for time
// in the first sub selector that has it (point to point, recreation, pest, sub garden, in that order), else in the
// main selector.
void entityStrategyPinataAnimalSelectorBlockStrategyForTime(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, float time) {
  entityStrategyPinataSelector_s* const subSelectors[] = {&strategy->_pointToPoint._selector, &strategy->_recreation._selector, &strategy->_pestSelectBehaviour._selector, &strategy->_subGardenSelectBehaviour._selector};
  for (entityStrategyPinataSelector_s* selector : subSelectors) {
    const int32_t index = FindStrategy(selector, strategyId);
    // The original also tests the entry's address, which is never null.
    if (index >= 0) {
      SetBlockTime(selector, index, time);
      return;
    }
  }
  entityStrategyPinataSelector_s* selector = &strategy->_selector;
  const int32_t index = FindStrategy(selector, strategyId);
  if (index >= 0) {
    SetBlockTime(selector, index, time);
  }
}
DETIP_NATIVE(sub_824B1D20, entityStrategyPinataAnimalSelectorBlockStrategyForTime);

}  // namespace detip::native::entity
