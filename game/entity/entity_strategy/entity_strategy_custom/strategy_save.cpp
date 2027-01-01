// custom strategies, native only: what a save keeps of them (strategy_save.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_save.h"

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_beside.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_meal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/serialise/serialise.h"
#include "platform/platform_log.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

using json = nlohmann::json;

// The structure in the animal's strategy, a text of this format.
constexpr const char* kStructureName = "customStrategies";
constexpr uint32_t kStructureType = 6023;
constexpr const char* kBytesName = "bytes";
constexpr const char* kTextName = "text";
constexpr uint32_t kMostBytes = 1u << 16;
constexpr int64_t kFormat = 1;

// A run as a save has it, by names: the program may be another by the time it is read.
struct SavedRun {
  std::string strategy;
  int64_t version = 0;
  json step;                               // its name, or its place among the steps when it has none
  float seconds = 0.0f;
  std::map<std::string, float> variables;
  std::vector<std::pair<json, float>> beside;  // the effects and sounds that go on: the step each is of, and the seconds left
  bool left = false;                       // it could not go on after a load
};

struct Kept {
  std::optional<SavedRun> run;
  std::map<std::string, float> blocked;  // seconds by key
  bool fresh = false;                    // read, and the animal has not ticked since

  bool Empty() const { return !run && blocked.empty(); }
};

// By address, only ever looked up and never walked, as the animals' own states (strategy_animal.cpp).
std::unordered_map<const entityStrategyPinataAnimalInst_s*, Kept>& All() {
  static std::unordered_map<const entityStrategyPinataAnimalInst_s*, Kept> all;
  return all;
}

const json& FieldOf(const json& object, const char* name) {
  static const json none;
  const auto found = object.is_object() ? object.find(name) : object.end();
  return object.is_object() && found != object.end() ? *found : none;
}

float NumberOf(const json& value) {
  return value.is_number() ? value.get<float>() : 0.0f;
}

std::map<std::string, float> NumbersOf(const json& object) {
  std::map<std::string, float> numbers;
  if (object.is_object()) {
    for (const auto& [name, value] : object.items()) {
      numbers[name] = NumberOf(value);
    }
  }
  return numbers;
}

json SavedStepOf(const Program& program, int32_t step) {
  const std::string& name = program.steps[step].name;
  return name.empty() ? json(step) : json(name);
}

SavedRun SavedRunOf(const Run& run, const Program& program) {
  SavedRun saved{.strategy = program.key, .version = program.version, .step = SavedStepOf(program, run.step), .seconds = run.seconds};
  for (const Beside& beside : SavedBeside(run, program)) {
    saved.beside.emplace_back(SavedStepOf(program, beside.step), beside.left);
  }
  for (size_t i = 0; i < program.variables.size(); ++i) {
    saved.variables[program.variables[i].name] = run.variables[i];
  }
  return saved;
}

// The place of a saved step in the program, -1 when it has none such.
int32_t StepOf(const Program& program, const json& step) {
  const auto found = step.is_string() ? std::ranges::find(program.steps, step.get_ref<const std::string&>(), &Step::name) : program.steps.end();
  if (found != program.steps.end()) {
    return static_cast<int32_t>(found - program.steps.begin());
  }
  const int64_t index = step.is_number_integer() ? step.get<int64_t>() : -1;
  return index >= 0 && index < static_cast<int64_t>(program.steps.size()) ? static_cast<int32_t>(index) : -1;
}

// What a save has to keep for the animal: what waits since the last load, with the run and the blocked times of now.
Kept KeptNow(const entityStrategyPinataAnimalInst_s* strategy) {
  const auto found = All().find(strategy);
  Kept kept = found != All().end() ? found->second : Kept{};
  const AnimalState* const state = StateOf(strategy);
  if (state == nullptr) {
    return kept;
  }
  if (state->run.id != 0 && !state->run.ending) {
    kept.run = SavedRunOf(state->run, *Find(state->run.id));
  }
  for (int32_t id = kFirstId; const Program* const program = Find(id); ++id) {
    if (const float seconds = BlockedFor(*state, id); seconds > 0.0f) {
      kept.blocked[program->key] = seconds;
    }
  }
  return kept;
}

std::string TextOf(const Kept& kept) {
  json text = {{"format", kFormat}};
  if (const std::optional<SavedRun>& run = kept.run) {
    text["run"] = {{"strategy", run->strategy}, {"version", run->version}, {"step", run->step}, {"seconds", run->seconds}};
    if (!run->variables.empty()) {
      text["run"]["variables"] = run->variables;
    }
    for (const auto& [step, seconds] : run->beside) {
      text["run"]["beside"].push_back({{"step", step}, {"left", seconds}});
    }
    if (run->left) {
      text["run"]["left"] = true;
    }
  }
  if (!kept.blocked.empty()) {
    text["blocked"] = kept.blocked;
  }
  return text.dump();
}

Kept ReadText(const std::string& text) {
  const json read = json::parse(text, nullptr, false);
  Kept kept{.fresh = true};
  if (FieldOf(read, "format") != json(kFormat)) {
    return kept;
  }
  const json& run = FieldOf(read, "run");
  if (const json& key = FieldOf(run, "strategy"); key.is_string()) {
    const json& version = FieldOf(run, "version");
    kept.run = SavedRun{.strategy = key.get<std::string>(), .version = version.is_number_integer() ? version.get<int64_t>() : 0, .step = FieldOf(run, "step"), .seconds = NumberOf(FieldOf(run, "seconds")), .variables = NumbersOf(FieldOf(run, "variables")), .left = FieldOf(run, "left") == json(true)};
    for (const json& beside : FieldOf(run, "beside")) {
      kept.run->beside.emplace_back(FieldOf(beside, "step"), NumberOf(FieldOf(beside, "left")));
    }
  }
  kept.blocked = NumbersOf(FieldOf(read, "blocked"));
  return kept;
}

int32_t Text_Serialise(serialise::serialiseStream_s* stream, std::string* text) {
  uint32_t bytes = static_cast<uint32_t>(text->size());
  serialise::RWInt(stream, &bytes, kBytesName);
  serialise::RWBlock(stream, text->data(), bytes, kTextName);
  return 1;
}

// The structure's text, empty when the save has none for the animal.
std::string ReadStructure(serialise::serialiseStream_s* stream) {
  const serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kStructureType, kStructureName, 1);
  uint32_t bytes = 0;
  if (node == nullptr || serialise::serialiseTreeNodeGetInt(node->firstChild, kBytesName, &bytes, 0) == nullptr || bytes > kMostBytes) {
    return {};
  }
  std::string text(bytes, '\0');
  return serialise::serialiseTreeNodeGetBlock(node->firstChild, kTextName, text.data(), bytes, 0) != nullptr ? text : std::string();
}

// The animal goes on in the saved run, after its step when that was `done`. False when it cannot.
bool Resume(entityStrategyPinataAnimalInst_s* strategy, const SavedRun& saved, bool done) {
  const int32_t tag = Actor(strategy)->_pinata.tag;
  const int32_t id = IdOf(saved.strategy);
  const Program* const program = Find(id);
  const int32_t savedStep = program != nullptr ? StepOf(*program, saved.step) : -1;
  const int32_t step = savedStep >= 0 && done ? NextStep(*program, savedStep, true) : savedStep;
  const char* why = nullptr;
  if (program == nullptr) {
    why = "there is no such strategy now";
  } else if (program->version != saved.version || savedStep < 0) {
    why = "the strategy has changed";
  } else if (step == kStepEnd) {
    why = "that was its last";
  } else if (static_cast<int32_t>(strategy->_strategy.strategyId) != kStandId || strategy->_controller != nullptr) {
    why = "it does something else already";
  }
  if (why != nullptr) {
    platform::LogInfo("strategy {}: tag {} was saved at step {} and chooses again: {}", saved.strategy, tag, saved.step.dump(), why);
    return false;
  }
  Run run;
  run.step = step;
  run.seconds = saved.seconds;
  run.variables = StartValues(*program);
  for (size_t i = 0; i < program->variables.size(); ++i) {
    if (const auto value = saved.variables.find(program->variables[i].name); value != saved.variables.end()) {
      run.variables[i] = value->second;
    }
  }
  for (const auto& [name, left] : saved.beside) {
    if (const int32_t of = StepOf(*program, name); of >= 0 && IsBeside(program->steps[of])) {
      run.beside.push_back({.step = of, .left = left});
    }
  }
  StateOf(strategy)->resumed = run;
  // Stand lets go of the target as it ends, and the strategy that starts gets the next one.
  strategy->_next = strategy->_now;
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(id));
  platform::LogInfo("strategy {}: tag {} goes on at {}, {:.2f} s in", saved.strategy, tag, program->steps[step].label, saved.seconds);
  return true;
}

}  // namespace

void SerialiseKept(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* strategy) {
  if (stream->streamType == serialise::kStreamRead) {
    if (const std::string text = ReadStructure(stream); !text.empty()) {
      All()[strategy] = ReadText(text);
    }
  } else if (stream->streamType == serialise::kStreamWrite) {
    if (const Kept kept = KeptNow(strategy); !kept.Empty()) {
      std::string text = TextOf(kept);
      serialise::RWStructure(stream, &text, kStructureName, kStructureType, 0, Text_Serialise);
    }
  }
}

void ResumeKept(entityStrategyPinataAnimalInst_s* strategy) {
  const auto found = All().empty() ? All().end() : All().find(strategy);
  if (found == All().end() || !found->second.fresh) {
    return;
  }
  Kept& kept = found->second;
  kept.fresh = false;
  std::erase_if(kept.blocked, [strategy](const std::pair<const std::string, float>& each) {
    const int32_t id = IdOf(each.first);
    if (id != 0) {
      Block(strategy, id, each.second);
    }
    return id != 0;
  });
  // The game saves the meal of an animal that was eating, but not that it was the program's: the food is let go, with the
  // mod or without it. The step begins again, unless the food was bitten already.
  const bool wasEating = kept.run && static_cast<int32_t>(strategy->_strategy.strategyId) == kStandId && strategy->_eat.foodSource != nullptr;
  const bool eaten = wasEating && LeaveMeal(strategy);
  if (kept.run && !kept.run->left) {
    const SavedRun run = *kept.run;
    kept.run->left = true;
    Resume(strategy, run, eaten);  // starting a run drops the one left
  }
  if (const auto now = All().find(strategy); now != All().end() && now->second.Empty()) {
    All().erase(now);
  }
}

void DropLeftRun(const entityStrategyPinataAnimalInst_s* strategy) {
  if (const auto found = All().find(strategy); found != All().end()) {
    found->second.run.reset();
  }
}

void ForgetKept(const entityStrategyPinataAnimalInst_s* strategy) {
  if (!All().empty()) {
    All().erase(strategy);
  }
}

}  // namespace detip::native::entity::custom
