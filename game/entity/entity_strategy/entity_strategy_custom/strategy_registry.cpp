// custom strategies, native only: the set of programs and the strategy tables grown by them (strategy_registry.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <vector>

#include "fabric/report.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_runner.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id06.h"
#include "platform/platform_log.h"

namespace detip::native::entity::custom {

namespace {

constexpr uint32_t kTableCount = 6;
constexpr uint32_t kFaultsUntilOff = 5;

// One of the game's strategy tables with the programs' entries after its own.
struct GrownTable {
  std::vector<const Program*> added;
  std::vector<entityStrategyPinataSelectorEntry_s> entries;  // empty until the first selector is built from it
};

struct Registry {
  std::vector<Program> programs;  // by key once fixed; the program of id kFirstId + i
  std::vector<uint32_t> faults;   // as programs
  std::array<GrownTable, kTableCount> tables;
  bool fixed = false;
};

Registry& Set() {
  static Registry registry;
  return registry;
}

const entityStrategyPinataSelectorEntry_s* FindEntry(const std::vector<entityStrategyPinataSelectorEntry_s>& entries, int32_t id) {
  const auto it = std::find_if(entries.begin(), entries.end(), [id](const entityStrategyPinataSelectorEntry_s& entry) { return entry.id == id; });
  return it != entries.end() ? &*it : nullptr;
}

// The entry of a program: every one has the runner's functions, which know the program by the current strategy id. Its
// score slots stay empty; the selector asks the runner by the entry's id instead (CanDo and IntendToDo).
entityStrategyPinataSelectorEntry_s MakeEntry(const Program& program) {
  entityStrategyPinataSelectorEntry_s entry{};
  entry.id = IdOf(program.key);
  entry.blockTime = program.blockTime;
  entry.init = Init;
  entry.tick = Tick;
  entry.release = Release;
  entry.exitInterrupted = ExitInterrupted;
  entry.name = program.key.c_str();
  entry.allowedForType0 = program.forAnimals ? 1 : 0;
  entry.allowedForType2 = program.forHelpers ? 1 : 0;
  return entry;
}

}  // namespace

bool Add(Program program, Checks checks) {
  Registry& set = Set();
  if (set.fixed) {
    platform::LogWarn("strategy {}: too late, the animals have their strategies already", program.key);
    return false;
  }
  if (std::any_of(set.programs.begin(), set.programs.end(), [&](const Program& other) { return other.key == program.key; })) {
    platform::LogWarn("strategy {}: there is one of that name already", program.key);
    return false;
  }
  if (checks == Checks::kAll) {
    const std::vector<std::string> problems = Check(program);
    for (const std::string& problem : problems) {
      platform::LogWarn("strategy {}: refused: {}", program.key, problem);
    }
    if (!problems.empty()) {
      return false;
    }
  }
  set.programs.push_back(std::move(program));
  return true;
}

bool Any() {
  return !Set().programs.empty();
}

void Freeze() {
  Registry& set = Set();
  if (set.fixed) {
    return;
  }
  set.fixed = true;
  std::sort(set.programs.begin(), set.programs.end(), [](const Program& a, const Program& b) { return a.key < b.key; });
  set.faults.assign(set.programs.size(), 0);
  for (const Program& program : set.programs) {
    set.tables[kStrategyTableMain].added.push_back(&program);
    if (program.group != kStrategyTableMain) {
      set.tables[program.group].added.push_back(&program);
    }
  }
}

const Program* Find(int32_t id) {
  const Registry& set = Set();
  const size_t index = static_cast<size_t>(id - kFirstId);
  return IsCustom(id) && set.fixed && index < set.programs.size() ? &set.programs[index] : nullptr;
}

int32_t IdOf(std::string_view key) {
  const Registry& set = Set();
  const auto it = std::lower_bound(set.programs.begin(), set.programs.end(), key, [](const Program& program, std::string_view wanted) { return program.key < wanted; });
  if (!set.fixed || it == set.programs.end() || it->key != key) {
    return 0;
  }
  return kFirstId + static_cast<int32_t>(std::distance(set.programs.begin(), it));
}

std::string NameOf(int32_t id) {
  if (const Program* program = Find(id)) {
    return program->key;
  }
  const char* const name = actor::actorStrategyIdGetName(static_cast<uint32_t>(id));
  return name != nullptr ? name : std::format("strategy {}", id);
}

const table::interruptHandlerDefinition_s* InterruptOverride(int32_t id, uint32_t interrupt) {
  const Program* const program = Find(id);
  if (program == nullptr) {
    return nullptr;
  }
  const auto it = std::find_if(program->interrupts.begin(), program->interrupts.end(), [interrupt](const InterruptRule& rule) { return rule.interrupt == interrupt; });
  return it != program->interrupts.end() ? &it->definition : nullptr;
}

void CountFault(int32_t id) {
  uint32_t& faults = Set().faults[id - kFirstId];
  ++faults;
  if (faults == kFaultsUntilOff) {
    const Program& program = *Find(id);
    fabric::Error(program.mod, program.asset, "it had {} faults and is off until the game is started again", faults);
  }
}

bool IsOff(int32_t id) {
  return Set().faults[id - kFirstId] >= kFaultsUntilOff;
}

void GrowTable(Group table, entityStrategyPinataSelectorDesc_s* desc) {
  GrownTable& grown = Set().tables[table];
  if (grown.entries.empty()) {
    grown.entries.assign(desc->table.get(), desc->table.get() + desc->count);
    grown.entries.reserve(desc->count + grown.added.size());
    for (const Program* program : grown.added) {
      grown.entries.push_back(MakeEntry(*program));
    }
  }
  desc->table = grown.entries.data();
  desc->count = static_cast<uint32_t>(grown.entries.size());
}

uint32_t AddedCount(Group table) {
  return static_cast<uint32_t>(Set().tables[table].added.size());
}

const Program& AddedProgram(Group table, uint32_t position) {
  return *Set().tables[table].added[position];
}

void UnpackFlags(entityStrategyPinataSelectorEntry_s* entry) {
  const Program* const program = Find(entry->id);
  const entityStrategyPinataSelectorEntry_s* const like = program != nullptr ? FindEntry(Set().tables[kStrategyTableMain].entries, program->like) : nullptr;
  if (like == nullptr) {
    return;
  }
  std::copy(std::begin(like->required), std::end(like->required), entry->required);
  std::copy(std::begin(like->forbidden), std::end(like->forbidden), entry->forbidden);
  for (const uint32_t flag : program->required) {
    entry->required[flag] = 1;
  }
  for (const uint32_t flag : program->forbidden) {
    entry->forbidden[flag] = 1;
  }
}

}  // namespace detip::native::entity::custom
