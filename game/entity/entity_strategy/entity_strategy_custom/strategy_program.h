#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md): the program of a strategy a mod adds. A program is
// plain data: who may choose it and how often, what may interrupt it, and a list of steps (find a flower, walk to it,
// cheer) that the runner (strategy_runner.h) follows for the animal. Programs are given to the registry
// (strategy_registry.h) before the first animal is made and never change after.

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/table/table_types.h"

namespace detip::native::entity::custom {

// What a condition asks: of other conditions, of the animal that runs the program, of its target or of the garden.
enum class ConditionKind : uint8_t {
  kAll,             // every one of `parts` passes; without parts it always does
  kAny,             // one of `parts` passes
  kNot,             // none of `parts` passes
  kBodyFlag,        // the body flag `index` is as `wanted`
  kHasTarget,       // whether there is a target is as `wanted`
  kChance,          // a draw of the game's random numbers falls below `most` (0 to 1)
  kTargetDistance,  // these four: the number is from `least` to `most`
  kHour,            // the garden's hour, 0 to 24; `least` above `most` goes over midnight
  kHappiness,       // the animal's happiness, minus 13 to 13
  kVariable,        // the run's variable `index`
};

struct Condition {
  ConditionKind kind = ConditionKind::kAll;
  std::vector<Condition> parts = {};
  uint32_t index = 0;  // a pinata body flag (pinataactor_body_flag_names.h), or a place in Program::variables
  bool wanted = true;
  float least = -std::numeric_limits<float>::infinity();
  float most = std::numeric_limits<float>::infinity();
};

enum class StepKind : uint8_t {
  kFind,      // the closest avatar in the garden of one of some tags or of a tag class becomes the target
  kWalk,      // walks to the front of the target
  kFace,      // turns to the target
  kPlay,      // plays an action, to its end or for a time
  kWait,      // lets a time pass
  kStand,     // gets standing
  kBranch,    // goes on at `then` when the condition passes, else at `fail`
  kSet,       // a variable becomes a number
  kAdd,       // a number is added to a variable
  kEat,       // goes to the target and eats it, or the closest food it accepts
  kFollow,    // keeps near the target for a time
  kEffect,    // particles on the animal, which go on beside the steps after it
  kSound,     // a sound of the animal, which goes on beside the steps after it
  kFly,       // flies to the target and lands in front of it
  kFlyAbout,  // flies about for a time and lands
  kLand,      // lands, when it is in the air
  kSay,       // says something in a bubble over its head, which goes on beside the steps after it
};

// The place of an effect that is not on one of the model's joints: where the animal stands.
inline constexpr int32_t kAtFeet = -1;

// Where a step leads besides the index of another step.
inline constexpr int32_t kStepNext = -1;  // the one after it; after the last the program ends
inline constexpr int32_t kStepEnd = -2;   // the program ends

struct Step {
  std::string name;        // as its author named it, empty without
  std::string label = {};  // as messages call it: `step 3 "sniff"`
  StepKind kind = StepKind::kWait;
  int32_t then = kStepNext;
  int32_t fail = kStepEnd;
  float timeLimit = 0.0f;  // seconds until the step fails, 0 for its kind's own limit

  // kFind: some tags or a class, and how far it looks (0 for the whole garden).
  std::vector<int32_t> tags = {};
  int32_t tagClass = -1;
  float radius = 0.0f;

  // kPlay: the action by its name without the prefix ("Cheer", supportPinataActorStateTransition_e). The step fails for a
  // species without an animation for it (only some helpers have one for "Dance").
  std::string action = {};

  // kWait, kFollow, kFlyAbout: the time, drawn between the two. kPlay: how long the action is held, 0 to let it end by itself (some
  // never do). kEffect, kSound, kSay: after how long it is stopped, 0 to let it go on until its own end or the program's.
  float timeMin = 0.0f;
  float timeMax = 0.0f;

  Condition condition = {};  // kBranch

  // kSet, kAdd
  uint32_t variable = 0;
  float amount = 0.0f;

  bool anyFood = false;  // kEat: the closest food of the animal's diet, not the target

  // kEffect: the asset of a particle effect, the joint of the model it is at by its reference (db::dbJointMap_s), and its
  // size. kSound: the name of a cue, and how loud it is, 0 to 1.
  std::string asset = {};
  int32_t joint = kAtFeet;
  float scale = 1.0f;
  bool endless = false;  // it has no end of its own

  // kSay: the words, and where in the asset they stand ("steps[2].text"), which their translations go by.
  std::string text = {};
  std::string textPlace = {};
};

// The interrupt method that leaves the interrupt to the strategy: a program goes on at a step of its own.
inline constexpr int32_t kMethodHandledByCurrent = 4;

// What the strategy does with one interrupt, in place of what the strategy it is like does.
struct InterruptRule {
  uint32_t interrupt = 0;  // the interrupt's index (0 to 38)
  table::interruptHandlerDefinition_s definition{};
  int32_t step = kStepEnd;  // with kMethodHandledByCurrent, the step the program goes on at
};

struct Variable {
  std::string name;
  float value = 0.0f;  // what a run starts with
};

// The strategies the animal picks from by weight. Every program is in the main table, so it can always be started; its
// weight counts in the group it names.
using Group = entityStrategyPinataAnimalTableId_e;

struct Program {
  std::string key;        // "modname:Behaviour/VisitFlowers"; saves name it by this
  std::string mod;        // the mod and its asset, for the reports (fabric/report.h)
  std::string asset;
  int32_t version = 1;    // a saved run goes on only in the version that started it
  int32_t like = 0;       // the game's strategy it takes its flags, tag classes and interrupts from (1113 for Groom)
  Group group = kStrategyTableRecreation;
  bool forAnimals = true;
  bool forHelpers = false;
  uint16_t defaultWeight = 0;                         // for every species without a weight of its own
  std::vector<std::pair<int32_t, uint16_t>> weights;  // by species tag
  float blockTime = 0.0f;    // how long it stays blocked after its target was not found
  float cooldown = 0.0f;     // how long it stays blocked after it ended by itself
  float interruptedCooldown = 0.0f;  // and after an interrupt or another strategy cut it short
  float timeLimit = 120.0f;  // the whole program's seconds
  std::vector<uint32_t> required;  // body flags asked for besides those of `like`
  std::vector<uint32_t> forbidden;
  Condition when;  // has to pass before it is considered; it may not ask about a target
  std::vector<InterruptRule> interrupts;
  std::vector<Variable> variables;
  std::vector<Step> steps;
};

inline constexpr size_t kMaxSteps = 128;
inline constexpr size_t kMaxVariables = 16;
inline constexpr float kMaxProgramSeconds = 600.0f;

// What the variables of a run hold, by their place in Program::variables.
using VariableValues = std::array<float, kMaxVariables>;
VariableValues StartValues(const Program& program);

// The seconds a step may take: its own limit, or its kind's.
float StepTimeLimit(const Step& step);

// The step a step leads to, kStepEnd when the program ends there.
int32_t NextStep(const Program& program, int32_t index, bool passed);

// The full name of an action ("supportPinataActorStateTransition_Dance").
std::string ActionName(const std::string& action);

// What is wrong with a program, one line each and naming the step; empty when it can run.
std::vector<std::string> Check(const Program& program);

}  // namespace detip::native::entity::custom
