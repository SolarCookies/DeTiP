// custom strategies, native only: the program of the --strategy test option (strategy_demo.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_demo.h"

#include <utility>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"

namespace detip::native::entity::custom {

namespace {

constexpr int32_t kStrategyGroom = 1113;
constexpr int32_t kTagClassPlant = 5;  // BifPlant

Step Named(const char* name, StepKind kind) {
  return {.name = name, .label = name, .kind = kind};
}

}  // namespace

void AddFaultyProgram() {
  Program program;
  program.key = "demo:Faulty";
  program.mod = "demo";
  program.asset = program.key;
  program.like = kStrategyGroom;
  Step find = Named("find a plant", StepKind::kFind);
  find.tagClass = kTagClassPlant;
  Step walk = Named("walk without the time for it", StepKind::kWalk);
  walk.fail = kStepNext;
  walk.timeLimit = 1.0f;
  Step round = Named("round", StepKind::kBranch);
  round.then = round.fail = 3;
  Step andRound = Named("and round", StepKind::kBranch);
  andRound.then = andRound.fail = 2;
  program.steps = {find, walk, round, andRound};
  Add(std::move(program), Checks::kSkip);
}

}  // namespace detip::native::entity::custom
