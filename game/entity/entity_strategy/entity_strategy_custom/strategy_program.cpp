// custom strategies, native only: the checks of a program (strategy_program.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

#include <algorithm>
#include <format>

#include "game/pinataactor/pinataactor_body_flag_names.h"
#include "game/support/support_pinata_actor.h"

namespace detip::native::entity::custom {

namespace {

constexpr float kStepSeconds = 15.0f;
constexpr float kWalkSeconds = 60.0f;
constexpr float kEatSeconds = 90.0f;
constexpr float kFlySeconds = 120.0f;  // the goals of a flight run out of time one after the other before this

// The game's strategies, the ones with a row of interrupts.
constexpr int32_t kFirstGameStrategy = static_cast<int32_t>(table::kInterruptFirstStrategyId);
constexpr int32_t kLastGameStrategy = kFirstGameStrategy + table::kInterruptStrategies - 1;

constexpr int32_t kLastMethod = static_cast<int32_t>(table::kInterruptHandlerMethodCount) - 1;

bool IsGameStrategy(int32_t id) {
  return id >= kFirstGameStrategy && id <= kLastGameStrategy;
}

// A step that can be over in the tick it starts in: it looks something up, or finds itself there already.
bool MayNotWait(const Step& step) {
  return step.kind != StepKind::kPlay && step.kind != StepKind::kWait && step.kind != StepKind::kStand;
}

bool IsStep(const Program& program, int32_t index) {
  return index >= 0 && index < static_cast<int32_t>(program.steps.size());
}

bool LeadsSomewhere(const Program& program, int32_t target) {
  return target == kStepNext || target == kStepEnd || IsStep(program, target);
}

// Whether a condition or a part of it asks about the target.
bool AsksForTarget(const Condition& condition) {
  return condition.kind == ConditionKind::kHasTarget || condition.kind == ConditionKind::kTargetDistance || std::ranges::any_of(condition.parts, AsksForTarget);
}

bool NeedsTarget(const Step& step) {
  return step.kind == StepKind::kWalk || step.kind == StepKind::kFace || step.kind == StepKind::kFollow || step.kind == StepKind::kFly || (step.kind == StepKind::kEat && !step.anyFood) || (step.kind == StepKind::kBranch && AsksForTarget(step.condition));
}

void CheckCondition(const Program& program, const Condition& condition, const std::string& where, std::vector<std::string>& problems) {
  if (condition.kind == ConditionKind::kBodyFlag && pinataactor::BodyFlagName(condition.index).empty()) {
    problems.push_back(std::format("{}: there is no body flag {}", where, condition.index));
  }
  if (condition.kind == ConditionKind::kVariable && condition.index >= program.variables.size()) {
    problems.push_back(std::format("{}: there is no variable {}", where, condition.index));
  }
  if (condition.kind == ConditionKind::kChance && !(condition.most >= 0.0f && condition.most <= 1.0f)) {
    problems.push_back(std::format("{}: a chance is from 0 to 1, not {}", where, condition.most));
  }
  if (condition.kind != ConditionKind::kHour && !(condition.least <= condition.most)) {
    problems.push_back(std::format("{}: nothing is both at least {} and at most {}", where, condition.least, condition.most));
  }
  for (const Condition& part : condition.parts) {
    CheckCondition(program, part, where, problems);
  }
}

void CheckStep(const Program& program, const Step& step, std::vector<std::string>& problems) {
  if (!LeadsSomewhere(program, step.then) || !LeadsSomewhere(program, step.fail)) {
    problems.push_back(std::format("{}: it leads to a step that does not exist", step.label));
  }
  if (!(step.timeLimit >= 0.0f)) {
    problems.push_back(std::format("{}: its time limit is below 0", step.label));
  }
  switch (step.kind) {
    case StepKind::kFind:
      if (step.tags.empty() == (step.tagClass < 0)) {
        problems.push_back(std::format("{}: it has to look for some tags or for one tag class", step.label));
      }
      break;
    case StepKind::kPlay:
      if (support::supportPinataActorStateGetTransitionFromDb(ActionName(step.action).c_str()) == 0) {
        problems.push_back(std::format("{}: there is no action \"{}\"", step.label, step.action));
      }
      if (!(step.timeMin >= 0.0f && step.timeMax >= step.timeMin)) {
        problems.push_back(std::format("{}: its times are not in order", step.label));
      }
      break;
    case StepKind::kEffect:
    case StepKind::kSound:
      if (step.asset.empty() || !(step.scale > 0.0f)) {
        problems.push_back(std::format("{}: there is nothing to see or hear of it", step.label));
      }
      break;
    case StepKind::kSay:
      if (step.text.empty()) {
        problems.push_back(std::format("{}: it says nothing", step.label));
      }
      break;
    case StepKind::kFollow:
      if (!(step.timeMin >= 0.0f && step.timeMax >= step.timeMin && step.timeMax > 0.0f)) {
        problems.push_back(std::format("{}: it follows for no time", step.label));
      }
      break;
    case StepKind::kFlyAbout:
      if (!(step.timeMin >= 0.0f && step.timeMax >= step.timeMin && step.timeMax > 0.0f)) {
        problems.push_back(std::format("{}: it flies for no time", step.label));
      }
      break;
    case StepKind::kWait:
      if (!(step.timeMin >= 0.0f && step.timeMax >= step.timeMin && step.timeMax > 0.0f)) {
        problems.push_back(std::format("{}: it waits for nothing", step.label));
      }
      break;
    case StepKind::kBranch:
      CheckCondition(program, step.condition, step.label, problems);
      break;
    case StepKind::kSet:
    case StepKind::kAdd:
      if (step.variable >= program.variables.size()) {
        problems.push_back(std::format("{}: there is no variable {}", step.label, step.variable));
      }
      break;
    case StepKind::kWalk:
    case StepKind::kFace:
    case StepKind::kStand:
    case StepKind::kEat:
    case StepKind::kFly:
    case StepKind::kLand:
      break;
  }
}

void CheckInterrupt(const Program& program, const InterruptRule& rule, std::vector<std::string>& problems) {
  if (rule.interrupt >= static_cast<uint32_t>(table::kInterruptIds)) {
    problems.push_back(std::format("there is no interrupt {}", rule.interrupt));
  }
  const int32_t method = rule.definition.handlerMethod;
  if (method < 1 || method > kLastMethod) {
    problems.push_back(std::format("interrupt {}: method {} is not one a custom strategy can have", rule.interrupt, method));
  }
  if (method == kMethodHandledByCurrent && !IsStep(program, rule.step)) {
    problems.push_back(std::format("interrupt {}: it goes on at a step that does not exist", rule.interrupt));
  }
  const int32_t next = static_cast<int32_t>(rule.definition.defaultNextStrategy);
  if (next != kStrategyIdNone && !IsGameStrategy(next)) {
    problems.push_back(std::format("interrupt {}: {} is not a strategy of the game", rule.interrupt, next));
  }
}

enum class Visit : uint8_t { kNew, kOpen, kDone };

// The step a way through steps that may all be over at once comes back to, kStepEnd when each way waits or ends. `visits`
// holds what is known already.
int32_t FindLoop(const Program& program, int32_t index, std::vector<Visit>& visits) {
  if (index == kStepEnd || !MayNotWait(program.steps[index]) || visits[index] == Visit::kDone) {
    return kStepEnd;
  }
  if (visits[index] == Visit::kOpen) {
    return index;
  }
  visits[index] = Visit::kOpen;
  int32_t loop = FindLoop(program, NextStep(program, index, true), visits);
  if (loop == kStepEnd) {
    loop = FindLoop(program, NextStep(program, index, false), visits);
  }
  visits[index] = Visit::kDone;
  return loop;
}

void CheckLoops(const Program& program, std::vector<std::string>& problems) {
  std::vector<Visit> visits(program.steps.size(), Visit::kNew);
  for (size_t i = 0; i < program.steps.size(); ++i) {
    if (const int32_t loop = FindLoop(program, static_cast<int32_t>(i), visits); loop != kStepEnd) {
      problems.push_back(std::format("{}: the steps come back to it without ever waiting; put a wait, a stand or an action on the way", program.steps[loop].label));
      return;
    }
  }
}

// Every step has to be led to by the first one or by an interrupt: one that is not is a slip of its author.
void CheckReached(const Program& program, std::vector<std::string>& problems) {
  std::vector<bool> reached(program.steps.size(), false);
  std::vector<int32_t> open = {0};
  for (const InterruptRule& rule : program.interrupts) {
    if (rule.definition.handlerMethod == kMethodHandledByCurrent) {
      open.push_back(rule.step);
    }
  }
  while (!open.empty()) {
    const int32_t index = open.back();
    open.pop_back();
    if (index == kStepEnd || reached[index]) {
      continue;
    }
    reached[index] = true;
    open.push_back(NextStep(program, index, true));
    open.push_back(NextStep(program, index, false));
  }
  for (size_t i = 0; i < reached.size(); ++i) {
    if (!reached[i]) {
      problems.push_back(std::format("{}: no step leads to it", program.steps[i].label));
    }
  }
}

}  // namespace

VariableValues StartValues(const Program& program) {
  VariableValues values{};
  std::ranges::transform(program.variables, values.begin(), &Variable::value);
  return values;
}

float StepTimeLimit(const Step& step) {
  if (step.timeLimit > 0.0f) {
    return step.timeLimit;
  }
  switch (step.kind) {
    case StepKind::kWalk:
      return kWalkSeconds;
    case StepKind::kEat:
      return kEatSeconds;
    case StepKind::kFly:
    case StepKind::kLand:
      return kFlySeconds;
    case StepKind::kFlyAbout:
      return step.timeMax + kFlySeconds;
    case StepKind::kPlay:
    case StepKind::kWait:
    case StepKind::kFollow:
      return step.timeMax + kStepSeconds;
    default:
      return kStepSeconds;
  }
}

int32_t NextStep(const Program& program, int32_t index, bool passed) {
  const Step& step = program.steps[index];
  const int32_t target = passed ? step.then : step.fail;
  const int32_t next = target == kStepNext ? index + 1 : target;
  return next >= 0 && next < static_cast<int32_t>(program.steps.size()) ? next : kStepEnd;
}

std::string ActionName(const std::string& action) {
  return "supportPinataActorStateTransition_" + action;
}

std::vector<std::string> Check(const Program& program) {
  std::vector<std::string> problems;
  if (!IsGameStrategy(program.like)) {
    problems.push_back(std::format("it is like {}, which is no strategy of the game", program.like));
  }
  if (!(program.timeLimit > 0.0f && program.timeLimit <= kMaxProgramSeconds)) {
    problems.push_back(std::format("its time limit is not above 0 and up to {} seconds", kMaxProgramSeconds));
  }
  for (const std::vector<uint32_t>* flags : {&program.required, &program.forbidden}) {
    for (const uint32_t flag : *flags) {
      if (pinataactor::BodyFlagName(flag).empty()) {
        problems.push_back(std::format("there is no body flag {}", flag));
      }
    }
  }
  if (!program.forAnimals && !program.forHelpers) {
    problems.push_back("it is allowed for neither animals nor helpers");
  }
  if (program.variables.size() > kMaxVariables) {
    problems.push_back(std::format("it has {} variables, more than {}", program.variables.size(), kMaxVariables));
  }
  CheckCondition(program, program.when, "when", problems);
  if (AsksForTarget(program.when)) {
    problems.push_back("when: there is no target yet to ask about");
  }
  if (program.steps.empty() || program.steps.size() > kMaxSteps) {
    problems.push_back(std::format("it has {} steps, not 1 to {}", program.steps.size(), kMaxSteps));
  }
  for (const InterruptRule& rule : program.interrupts) {
    CheckInterrupt(program, rule, problems);
  }
  for (const Step& step : program.steps) {
    CheckStep(program, step, problems);
  }
  const auto needs = std::ranges::find_if(program.steps, NeedsTarget);
  if (needs != program.steps.end() && std::ranges::none_of(program.steps, [](const Step& step) { return step.kind == StepKind::kFind; })) {
    problems.push_back(std::format("{}: it needs a target, and no step finds one", needs->label));
  }
  // The ways through the steps can only be followed once each leads somewhere.
  if (problems.empty()) {
    CheckLoops(program, problems);
    CheckReached(program, problems);
  }
  return problems;
}

}  // namespace detip::native::entity::custom
