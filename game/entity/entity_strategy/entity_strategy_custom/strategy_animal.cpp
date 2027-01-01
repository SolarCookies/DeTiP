// custom strategies, native only: what an animal keeps for them beside its own structure (strategy_animal.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"

#include <algorithm>
#include <memory>
#include <unordered_map>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_beside.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_save.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/tags/tags.h"

namespace detip::native::entity::custom {

namespace {

// The sub state of a Stand under way (entity_strategy_pinata_animal_id_stand.cpp): it ends once the goals are done.
constexpr int32_t kSubStateStand = 134;

// By address, only ever looked up and never walked: the order of the addresses must not reach the game.
std::unordered_map<const entityStrategyPinataAnimalInst_s*, std::unique_ptr<AnimalState>>& Animals() {
  static std::unordered_map<const entityStrategyPinataAnimalInst_s*, std::unique_ptr<AnimalState>> animals;
  return animals;
}

// The weight of a program for a species in a table; it only counts in the table of its group. A mod's species without a
// weight of its own has that of the species it is modelled on.
uint16_t WeightOf(const Program& program, Group table, int32_t tag) {
  if (program.group != table) {
    return 0;
  }
  const uint16_t* const weight = tags::FindOwnOrBase(tag, [&program](int32_t key) -> const uint16_t* {
    const auto it = std::find_if(program.weights.begin(), program.weights.end(), [key](const std::pair<int32_t, uint16_t>& each) { return each.first == key; });
    return it != program.weights.end() ? &it->second : nullptr;
  });
  return weight != nullptr ? *weight : program.defaultWeight;
}

int32_t IndexOf(const entityStrategyPinataSelector_s& selector, int32_t id) {
  for (uint32_t i = 0; i < selector.count; ++i) {
    if (selector.table[i].id == id) {
      return static_cast<int32_t>(i);
    }
  }
  return -1;
}

// Calls `visit` with the block timer of a program in every table that has it.
template <typename State, typename Visit>
void ForEachTimer(State& state, int32_t id, Visit visit) {
  const Program* const program = Find(id);
  for (uint32_t table = 0; table < state.selectors.size(); ++table) {
    auto& selector = state.selectors[table];
    for (uint32_t i = 0; i < AddedCount(static_cast<Group>(table)); ++i) {
      const size_t index = selector.ownCount + i;
      if (index < selector.timers.size() && &AddedProgram(static_cast<Group>(table), i) == program) {
        visit(selector.timers[index].repeatFailedTimer);
      }
    }
  }
}

}  // namespace

AnimalState* StateOf(const entityStrategyPinataAnimalInst_s* strategy) {
  if (!Any()) {
    return nullptr;
  }
  const auto it = Animals().find(strategy);
  return it != Animals().end() ? it->second.get() : nullptr;
}

void Forget(const entityStrategyPinataAnimalInst_s* strategy) {
  ForgetKept(strategy);
  if (!Any()) {
    return;
  }
  if (const auto found = Animals().find(strategy); found != Animals().end()) {
    if (const Program* const program = Find(found->second->run.id)) {
      ForgetBeside(found->second->run, *program);
    }
    Animals().erase(found);
  }
}

entityStrategyPinataSelectorEntryInst_s* ExtendSelector(entityStrategyPinataAnimalInst_s* strategy, Group table, entityStrategyPinataSelectorDesc_s* desc, entityStrategyPinataSelectorEntryInst_s* timers) {
  Freeze();
  if (!Any()) {
    return timers;
  }
  std::unique_ptr<AnimalState>& state = Animals()[strategy];
  if (state == nullptr) {
    state = std::make_unique<AnimalState>();
  }
  const uint32_t ownCount = desc->count;
  GrowTable(table, desc);
  SelectorState& selector = state->selectors[table];
  // An animal's selectors are built once when it is read and again as it joins its scene: its timers go on.
  if (selector.own == nullptr) {
    selector.own = timers;
    selector.ownCount = ownCount;
    selector.timers.assign(timers, timers + ownCount);
    selector.timers.resize(desc->count);
  }
  const uint16_t* const ownWeights = desc->weights;
  if (ownWeights != nullptr) {
    const int32_t tag = strategy::Actor(strategy)->_pinata.tag;
    selector.weights.assign(ownWeights, ownWeights + ownCount);
    for (uint32_t i = 0; i < AddedCount(table); ++i) {
      selector.weights.push_back(WeightOf(AddedProgram(table, i), table, tag));
    }
    desc->weights = selector.weights.data();
  }
  return selector.timers.data();
}

void Block(entityStrategyPinataAnimalInst_s* strategy, int32_t id, float seconds) {
  if (AnimalState* const state = StateOf(strategy)) {
    ForEachTimer(*state, id, [seconds](float& timer) { timer = std::max(timer, seconds); });
  }
}

float BlockedFor(const AnimalState& state, int32_t id) {
  float longest = 0.0f;
  ForEachTimer(state, id, [&longest](const float& timer) { longest = std::max(longest, timer); });
  return longest;
}

int32_t SavedId(int32_t id) {
  return IsCustom(id) ? kStandId : id;
}

SaveScope::SaveScope(const serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* strategy) : strategy_(strategy), state_(StateOf(strategy)), reading_(stream->streamType == serialise::kStreamRead || stream->streamType == serialise::kStreamReadStub) {
  if (state_ == nullptr || reading_) {
    return;
  }
  for (SelectorState& selector : state_->selectors) {
    std::copy_n(selector.timers.begin(), selector.ownCount, selector.own);
  }
  entityStrategyPinataSelector_s& main = strategy->_selector;
  activeIndex_ = main.staticTableActiveEntryIndex;
  priority_ = main.priorityNextStrategy;
  subState_ = strategy->subState;
  if (state_->run.id != 0) {
    main.staticTableActiveEntryIndex = IndexOf(main, kStandId);
    strategy->subState = kSubStateStand;
  }
  if (IsCustom(priority_)) {
    main.priorityNextStrategy = kStrategyIdNone;
  }
}

SaveScope::~SaveScope() {
  if (state_ == nullptr) {
    return;
  }
  if (reading_) {
    for (SelectorState& selector : state_->selectors) {
      std::copy_n(selector.own, selector.ownCount, selector.timers.begin());
    }
    return;
  }
  strategy_->_selector.staticTableActiveEntryIndex = activeIndex_;
  strategy_->_selector.priorityNextStrategy = priority_;
  strategy_->subState = subState_;
}

}  // namespace detip::native::entity::custom
