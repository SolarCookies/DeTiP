#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md): what an animal keeps for them. The animal's own
// structure is part of the saves and has room for the game's strategies only, so the longer block timers and weights,
// and the running program, are kept beside it, by the address of its strategy. Without programs nothing is kept and
// every function here returns at once.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::entity::custom {

// An effect, a sound or a bubble that goes on beside the steps of a run (strategy_beside.h).
struct Beside {
  int32_t step = 0;      // the one that started it
  uint32_t shown = 0;    // kEffect: the avatar's emitter. kSay: the scene of the bubble. 0 for one that could not start
  float left = 0.0f;     // the seconds until it is stopped, for a step that says when
};

// The program an animal runs (strategy_runner.h).
struct Run {
  int32_t id = 0;  // the custom strategy running, 0 for none
  int32_t step = 0;
  bool starting = false;     // the step has to be started, not asked how it does
  uint32_t actionState = 0;  // kPlay: the body state the action was reached in, 0 until then
  bool standingUp = false;   // kPlay: the action was held for its time
  bool ending = false;       // interrupted, so the animal only stands up, or over
  float seconds = 0.0f;      // since the program started, or since it was interrupted
  float stepSeconds = 0.0f;  // since the step started
  float stepLength = 0.0f;   // kWait, kFollow, kFlyAbout and a held kPlay: the time drawn
  bool eating = false;       // kEat: a meal is under way (strategy_meal.h)
  int32_t foodsTried = 0;    // kEat: the foods the animal set out for, or could not
  bool pursuing = false;     // kFollow: the animal is on its way to the target, not standing by it
  float arrivedAt = 0.0f;    // kFollow: the stepSeconds it last came to a stand at
  float closest = 0.0f;      // kFollow: the closest to the target it has come to a stand, 0 before the first time
  bool flying = false;       // a flight or a landing of the steps is under way (strategy_flight.h)
  bool fellShort = false;    // it did not come down where it should, and lands somewhere else
  uint32_t busyTicks = 0;    // ticks in a row that took as many steps as one may
  uint64_t raised = 0;       // the interrupts with a step of their own that were raised in the last tick, a bit for each
  std::vector<Beside> beside;
  VariableValues variables{};
};

// A selector's block timers and weights with room for the programs, and the animal's own timers they stand in for.
struct SelectorState {
  std::vector<entityStrategyPinataSelectorEntryInst_s> timers;
  std::vector<uint16_t> weights;
  entityStrategyPinataSelectorEntryInst_s* own = nullptr;
  uint32_t ownCount = 0;
};

struct AnimalState {
  std::array<SelectorState, 6> selectors;       // by Group
  avatar::avatarInst_s* foundTarget = nullptr;  // what the program about to start found; used in the same tick
  std::optional<Run> resumed;                   // the saved run a strategy about to start goes on with (strategy_save.h)
  Run run;
};

// A selector about to be built takes the programs in: desc gets the longer table and weights, and the timers to build
// it with are returned. Without programs desc and the timers stay the animal's own.
entityStrategyPinataSelectorEntryInst_s* ExtendSelector(entityStrategyPinataAnimalInst_s* strategy, Group table, entityStrategyPinataSelectorDesc_s* desc, entityStrategyPinataSelectorEntryInst_s* timers);

// What is kept for the animal, null without programs.
AnimalState* StateOf(const entityStrategyPinataAnimalInst_s* strategy);

// The animal goes, or a new one takes its place.
void Forget(const entityStrategyPinataAnimalInst_s* strategy);

// The program blocked for the animal for a time, in every table that has it; one blocked for longer already stays so.
void Block(entityStrategyPinataAnimalInst_s* strategy, int32_t id, float seconds);

// The longest a program is still blocked for the animal in any table, 0 when it is not.
float BlockedFor(const AnimalState& state, int32_t id);

// The strategy id a save gets: a save has to load without the mod, so a custom strategy is saved as Stand.
int32_t SavedId(int32_t id);

// While one lives, the animal holds what a save of it should: its own block timers, and Stand about to end in place of
// a custom strategy. It gives everything back at its end; after a read it takes the timers read instead.
class SaveScope {
 public:
  SaveScope(const serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* strategy);
  ~SaveScope();
  SaveScope(const SaveScope&) = delete;
  SaveScope& operator=(const SaveScope&) = delete;

 private:
  entityStrategyPinataAnimalInst_s* strategy_;
  AnimalState* state_;
  bool reading_;
  int32_t activeIndex_ = 0;
  int32_t priority_ = 0;
  int32_t subState_ = 0;
};

}  // namespace detip::native::entity::custom
