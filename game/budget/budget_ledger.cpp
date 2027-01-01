// budget_ledger, native only: the points ledger (docs/native_budget.md 4.2).
// The ledger keeps each line's sum from the tags the garden budget's workspace counts: a tag's species part when its
// count goes from 0 to 1 (taken off again at 0), its instance part for each one. Integers only, so every machine and
// every replay sums the same.

#include <cstdint>

#include "game/budget/budget_internal.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/tags/tags.h"

namespace detip::native::budget {

namespace {

struct LedgerState {
  Points use;
  uint32_t serial = 1;
};

LedgerState& State() {
  static LedgerState state;
  return state;
}

// A tag's entry's points, each line taken from its class's entry where the tag's does not name it.
Points Resolve(const Table& table, int32_t tag, int32_t tagClass, Costs Entry::* part) {
  const Costs* own = static_cast<uint32_t>(tag) < table.tags.size() ? &(table.tags[static_cast<uint32_t>(tag)].*part) : nullptr;
  const Costs* fallback = static_cast<uint32_t>(tagClass) < table.classes.size() ? &(table.classes[static_cast<uint32_t>(tagClass)].*part) : nullptr;
  Points points;
  for (uint32_t index = 0; index < kPointLines; ++index) {
    const PointLine id = static_cast<PointLine>(index);
    if (own != nullptr && own->Names(id)) {
      points[id] = own->points[id];
    } else if (fallback != nullptr) {
      points[id] = fallback->points[id];
    }
  }
  return points;
}

void Add(Points& to, const Points& points) {
  for (uint32_t index = 0; index < kPointLines; ++index) {
    to.line[index] += points.line[index];
  }
}

// Points taken off, never below 0 (a remove the ledger did not see added, from before a table was loaded).
void Take(Points& from, const Points& points) {
  for (uint32_t index = 0; index < kPointLines; ++index) {
    from.line[index] = from.line[index] >= points.line[index] ? from.line[index] - points.line[index] : 0;
  }
}

void PerTagCleared(PerTagWords& words) {
  const size_t slots = static_cast<size_t>(tags::End());
  words.counts.assign(slots, 0u);
  words.physical.assign(slots, 0u);
  words.virtualMemory.assign(slots, 0u);
}

}  // namespace

Points SpeciesPoints(const Table& table, int32_t tag, int32_t tagClass) {
  return Resolve(table, tag, tagClass, &Entry::species);
}

Points InstancePoints(const Table& table, int32_t tag, int32_t tagClass) {
  return Resolve(table, tag, tagClass, &Entry::instance);
}

const Points& LedgerUse() {
  return State().use;
}

uint32_t Serial() {
  return State().serial;
}

void Touch() {
  ++State().serial;
}

void LedgerTagAdded(int32_t tag, int32_t tagClass) {
  const Table& table = CurrentTable();
  LedgerState& state = State();
  if (PerTag().counts[static_cast<size_t>(tag)] == 1) {
    Add(state.use, SpeciesPoints(table, tag, tagClass));
  }
  Add(state.use, InstancePoints(table, tag, tagClass));
  Touch();
}

void LedgerTagRemoved(int32_t tag, int32_t tagClass) {
  const Table& table = CurrentTable();
  LedgerState& state = State();
  Take(state.use, InstancePoints(table, tag, tagClass));
  if (PerTag().counts[static_cast<size_t>(tag)] == 0) {
    Take(state.use, SpeciesPoints(table, tag, tagClass));
  }
  Touch();
}

void LedgerCleared() {
  State().use = Points{};
  Touch();
}

namespace {

// The words, sized at their first use (a plain global, as the budget reads them for every tag it counts; the game
// thread's only).
PerTagWords gPerTag;

}  // namespace

PerTagWords& PerTag() {
  if (gPerTag.counts.empty()) [[unlikely]] {
    PerTagCleared(gPerTag);
  }
  return gPerTag;
}

void PerTagCleared() {
  PerTagCleared(PerTag());
}

}  // namespace detip::native::budget
