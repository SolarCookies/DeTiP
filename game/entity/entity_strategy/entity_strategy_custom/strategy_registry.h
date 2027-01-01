#pragma once

// custom strategies, native only (docs/native_fabric_strategies.md): the set of programs mods gave. It is open until
// the first animal builds its selectors and fixed from then on; the programs then have ids of their own, from 10001 in
// the order of their keys, so the same set gives the same ids however it was loaded. The game's own ids end at 1239,
// and an id is never saved (strategy_animal.h).

#include <cstdint>
#include <string>
#include <string_view>

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_program.h"

namespace detip::native::entity::custom {

inline constexpr int32_t kFirstId = 10001;

// The strategy that stands in for a custom one where only the game's own can go: a save, an interrupt row.
inline constexpr int32_t kStandId = 1215;

inline bool IsCustom(int32_t id) {
  return id >= kFirstId;
}

// kSkip takes a program its checks refuse: only the test of the watchdog does that.
enum class Checks : uint8_t { kAll, kSkip };

// A program added to the set. False, with the reasons in the log, when its checks refuse it, its key is taken or the
// set is fixed already.
bool Add(Program program, Checks checks = Checks::kAll);

// Whether any program was added. Without one nothing of the game's own tables is touched.
bool Any();

// No more programs; their ids are given. Done by the first selector built.
void Freeze();

// The program of a custom id, null for any other id.
const Program* Find(int32_t id);

// The id of a key once the set is fixed, 0 when there is none.
int32_t IdOf(std::string_view key);

// The name of any strategy id for the log: the key of a custom one, the game's own name, or the number.
std::string NameOf(int32_t id);

// The interrupt definition a custom strategy gives for an interrupt, null when it leaves it to the one it is like.
const table::interruptHandlerDefinition_s* InterruptOverride(int32_t id, uint32_t interrupt);

// Counts a fault of the program. One with five is off for the rest of the run, which is reported.
void CountFault(int32_t id);
bool IsOff(int32_t id);

// The table a selector is built from with the programs that belong in it added at its end: the selector's count and
// entries in desc become the longer table's. Only while there are programs.
void GrowTable(Group table, entityStrategyPinataSelectorDesc_s* desc);

// The programs a table has at its end, by their position there.
uint32_t AddedCount(Group table);
const Program& AddedProgram(Group table, uint32_t position);

// The body flags of a custom entry, copied from the strategy it is like once the main table has its own unpacked.
void UnpackFlags(entityStrategyPinataSelectorEntry_s* entry);

}  // namespace detip::native::entity::custom
