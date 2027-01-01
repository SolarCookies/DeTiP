// custom strategies, native only: the runner of the programs (strategy_runner.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_runner.h"

#include "fabric/report.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_beside.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_conditions.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_save.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_steps.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id06.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "platform/platform_log.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

// The watchdog: the steps one tick may take, and the ticks in a row that may take as many.
constexpr uint32_t kStepsPerTick = 16;
constexpr uint32_t kBusyTicks = 4;
constexpr float kFaultBlockSeconds = 300.0f;

// The steps of one tick the trace names; a program that goes round without waiting would fill the log.
constexpr uint32_t kTracedSteps = 4;

// How long an interrupted animal gets to stand up before it does something else anyway.
constexpr float kEndingSeconds = 10.0f;

constexpr uint32_t kInterruptsPerGroup = 28;

bool gTrace = false;

// The program is over and the animal picks something else, but not the same until its cooldown is over: the run is gone
// when this returns.
void End(entityStrategyPinataAnimalInst_s* strategy, Run& run) {
  run.ending = true;
  Block(strategy, run.id, Find(run.id)->cooldown);
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}

// The program was cut short: what it holds is given back, and its shorter cooldown starts.
void CutShort(entityStrategyPinataAnimalInst_s* strategy, Run& run, const char* how) {
  const Program& program = *Find(run.id);
  if (gTrace) {
    platform::LogInfo("strategy {}: tag {} at {:.2f} s: {}", program.key, Actor(strategy)->_pinata.tag, run.seconds, how);
  }
  LetGo(strategy, run, program);
  Block(strategy, run.id, program.interruptedCooldown);
  run.ending = true;
}

void Fault(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  fabric::Error(program.mod, program.asset, "{}: it took {} steps a tick for {} ticks without waiting; the animal drops the strategy for {} seconds", program.steps[run.step].label, kStepsPerTick, kBusyTicks, kFaultBlockSeconds);
  CountFault(run.id);
  StopStep(strategy, run);
  Block(strategy, run.id, kFaultBlockSeconds);
  End(strategy, run);
}

void TraceStep(const entityStrategyPinataAnimalInst_s* strategy, const Run& run, const Program& program) {
  if (gTrace) {
    platform::LogInfo("strategy {}: tag {} at {:.2f} s: {}", program.key, Actor(strategy)->_pinata.tag, run.seconds, program.steps[run.step].label);
  }
}

// The step's result taken on through the steps after it until one waits, as many as a tick may take. The run may be
// gone when this returns.
void Follow(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, Result result) {
  uint32_t taken = 0;
  while (result != Result::kWaiting) {
    const int32_t next = NextStep(program, run.step, result == Result::kPassed);
    if (next == kStepEnd) {
      if (gTrace) {
        platform::LogInfo("strategy {}: tag {} at {:.2f} s: ended after {} ({})", program.key, Actor(strategy)->_pinata.tag, run.seconds, program.steps[run.step].label, result == Result::kPassed ? "passed" : "failed");
      }
      End(strategy, run);
      return;
    }
    run.step = next;
    if (taken == kStepsPerTick) {
      run.starting = true;  // in the next tick
      ++run.busyTicks;
      if (run.busyTicks == kBusyTicks) {
        Fault(strategy, run, program);
      }
      return;
    }
    ++taken;
    if (run.busyTicks == 0 && taken <= kTracedSteps) {
      TraceStep(strategy, run, program);
    }
    result = StartStep(strategy, run, program);
  }
  run.busyTicks = 0;
}

// The step an interrupt takes the program to, kStepEnd without one. The game raises an interrupt in every tick its cause
// lasts (water is poured over the animal), so only the first of them counts, and none while its step is under way.
int32_t InterruptedTo(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  const uint64_t before = run.raised;
  run.raised = 0;
  int32_t step = kStepEnd;
  for (const InterruptRule& rule : program.interrupts) {
    const uint32_t mask = ((rule.interrupt / kInterruptsPerGroup + 1) << kInterruptsPerGroup) | (1u << (rule.interrupt % kInterruptsPerGroup));
    if (rule.definition.handlerMethod != kMethodHandledByCurrent || entityStrategyPinataAnimalInterruptHandleSingle(strategy, mask) == 0) {
      continue;
    }
    const uint64_t bit = uint64_t{1} << rule.interrupt;
    run.raised |= bit;
    if (step == kStepEnd && (before & bit) == 0 && rule.step != run.step) {
      step = rule.step;
    }
  }
  return step;
}

}  // namespace

float CanDo(entityStrategyPinataAnimalInst_s* strategy, int32_t id) {
  const Program* const program = Find(id);
  if (program == nullptr || IsOff(id)) {
    return 0.0f;
  }
  return Passes(strategy, StartValues(*program), program->when) ? 1.0f : 0.0f;
}

float IntendToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t id) {
  const Program* const program = Find(id);
  AnimalState* const state = StateOf(strategy);
  if (program == nullptr || state == nullptr) {
    return 0.0f;
  }
  // A program that starts by looking for something is only wanted when that is there.
  const Step& first = program->steps.front();
  state->foundTarget = first.kind == StepKind::kFind ? FindTarget(strategy, first) : nullptr;
  return first.kind != StepKind::kFind || state->foundTarget != nullptr || NextStep(*program, 0, false) != kStepEnd ? 1.0f : 0.0f;
}

void Init(entityStrategyPinataAnimalInst_s* strategy) {
  AnimalState* const state = StateOf(strategy);
  const int32_t id = static_cast<int32_t>(strategy->_strategy.strategyId);
  const Program* const program = Find(id);
  if (state == nullptr || program == nullptr) {
    return;
  }
  // The steps go on from the next tick: a strategy must not end itself while it is being started.
  Run& run = state->run;
  run = state->resumed.value_or(Run{.variables = StartValues(*program)});
  run.id = id;
  run.starting = true;
  if (!state->resumed) {
    strategy->_now.target = state->foundTarget;
    TraceStep(strategy, run, *program);
    // The first step's search was made already as the strategy was chosen.
    if (program->steps.front().kind == StepKind::kFind) {
      const int32_t next = NextStep(*program, 0, strategy->_now.target != nullptr);
      run.step = next != kStepEnd ? next : 0;
    }
  }
  RestartBeside(strategy, run, *program);
  state->resumed.reset();
  state->foundTarget = nullptr;
  DropLeftRun(strategy);
}

void Tick(entityStrategyPinataAnimalInst_s* strategy) {
  AnimalState* const state = StateOf(strategy);
  // A scene control that holds the animal (a meeting, a cutscene) drives it alone.
  if (state == nullptr || state->run.id == 0 || strategy->_controller != nullptr) {
    return;
  }
  Run& run = state->run;
  const Program& program = *Find(run.id);
  const float seconds = Actor(strategy)->_timer.secs;
  run.seconds += seconds;
  run.stepSeconds += seconds;
  TickBeside(strategy, run, program, seconds);
  if (run.ending) {
    // The interrupt picks what comes next once the animal stands; this is for one that never does.
    if (run.seconds > kEndingSeconds) {
      StopStep(strategy, run);
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
    return;
  }
  if (run.seconds > program.timeLimit) {
    fabric::Warn(program.mod, program.asset, "{}: the strategy ran for more than its {} seconds and was ended there", program.steps[run.step].label, program.timeLimit);
    StopStep(strategy, run);
    End(strategy, run);
    return;
  }
  if (const int32_t to = InterruptedTo(strategy, run, program); to != kStepEnd) {
    StopStep(strategy, run);
    run.step = to;
    run.starting = true;
  }
  const Step& step = program.steps[run.step];
  Result result;
  if (run.starting) {
    run.starting = false;
    TraceStep(strategy, run, program);
    result = StartStep(strategy, run, program);
  } else {
    result = PollStep(strategy, run, program);
    if (result == Result::kWaiting && run.stepSeconds > StepTimeLimit(step)) {
      if (gTrace) {
        platform::LogInfo("strategy {}: tag {} at {:.2f} s: {} ran out of its {} seconds", program.key, Actor(strategy)->_pinata.tag, run.seconds, step.label, StepTimeLimit(step));
      }
      StopStep(strategy, run);
      result = Result::kFailed;
    }
  }
  Follow(strategy, run, program, result);
}

void Release(entityStrategyPinataAnimalInst_s* strategy) {
  if (AnimalState* const state = StateOf(strategy)) {
    if (state->run.id != 0 && !state->run.ending) {
      CutShort(strategy, state->run, "another strategy took its place");
    } else if (const Program* const program = Find(state->run.id)) {
      LetGo(strategy, state->run, *program);
    }
    state->run = {};
  }
  strategy->subState = 0;
}

void ExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  if (AnimalState* const state = StateOf(strategy)) {
    CutShort(strategy, state->run, "interrupted");
    state->run.seconds = 0.0f;
  }
  entityStrategyPinataAnimalIdStandAndEnd(strategy);
}

void SetTrace(bool trace) {
  gTrace = trace;
}

}  // namespace detip::native::entity::custom
