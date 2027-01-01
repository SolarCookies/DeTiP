#pragma once

// budget, native only: what the budget module's files share (docs/native_budget.md 4 to 7): the cost table, the points
// ledger and the serial the view is cached by. Not for the game's code, which goes through budget.h.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/budget/budget.h"

namespace detip::native::budget {

// The 360's count limits of the rules (2.3), which the points types scale by their count factor: the tags with lamps,
// the disco control (767), the gates and the units of the toys and props.
inline constexpr uint32_t kMostLampTags = 8;
inline constexpr uint32_t kMostDiscoControls = 8;
inline constexpr uint32_t kMostGates = 9;
inline constexpr uint32_t kMostTagLimitUnits = 16;

// The points types' three lines (4.1), as the cost table and the ledger index them.
enum class PointLine : uint8_t { kMemory, kSimulation, kDrawing };
inline constexpr uint32_t kPointLines = 3;

// Points on each of the three lines. Unsigned 64 bit integers; no floating point reaches a rule.
struct Points {
  std::array<uint64_t, kPointLines> line{};

  uint64_t& operator[](PointLine id) { return line[static_cast<uint32_t>(id)]; }
  uint64_t operator[](PointLine id) const { return line[static_cast<uint32_t>(id)]; }
};

// A table entry's points: the lines it names (a tag's entry may name only some, the rest taken from its class's).
struct Costs {
  Points points;
  uint8_t named = 0;  // bit n set: line n is named

  bool Names(PointLine id) const { return (named >> static_cast<uint32_t>(id)) & 1u; }
};

// What one tag or class costs: once, when the first of a tag is in the garden (species), and for each one (instance).
struct Entry {
  Costs species;
  Costs instance;
};

// A type's figures: the count factor its scaled limits are multiplied by (0: no count limit) and each line's capacity
// (0: none). Original's capacities are only reported (its rules are the 360's code).
struct TypeFigures {
  uint32_t countFactor = 1;
  Points capacity;
};

// A graphics adapter's class (4.5.1); unknown counts as low.
enum class GpuClass : uint8_t { kUnknown, kLow, kMid, kHigh };

// A row of the table's adapters: a vendor ("nvidia", "amd", "intel") and a name the adapter's name holds.
struct GpuClassRow {
  std::string vendor;
  std::string name;
  GpuClass gpuClass = GpuClass::kUnknown;
};

// A row of the new garden thresholds (newGardenDefault) or of the comfortable figures: the type a device meeting every
// minimum gets. The last row has no minimum.
struct DeviceRow {
  BudgetType type = BudgetType::kOriginal;
  uint32_t memoryGiB = 0;
  uint32_t threads = 0;
  GpuClass gpuClass = GpuClass::kUnknown;
};

// What this PC has, as the rows compare it.
struct DeviceProfile_s {
  uint32_t memoryGiB = 0;
  uint32_t threads = 0;
  GpuClass gpuClass = GpuClass::kUnknown;
};

// The cost table (6.1, data/budget/budget_costs.json): its versions and hash, the types' figures, the device
// rows and the points of every class and of the tags that differ from their class.
struct Table {
  uint32_t format = 0;
  uint32_t version = 0;
  uint32_t rules = 0;
  uint64_t hash = 0;           // of the file's bytes (FNV-1a), what a garden and a recording name the table by
  std::array<TypeFigures, kBudgetTypes> types{};
  std::vector<DeviceRow> newGardenDefault;
  std::vector<DeviceRow> comfortable;
  std::vector<GpuClassRow> gpuClasses;
  std::vector<Entry> classes;  // by tag class
  std::vector<Entry> tags;     // by tag id; an entry naming no line takes its class's
};

// The mod tags' entries put behind the game's, from what their mods say and the game's own entries (budget_mods.cpp).
void AddModEntries(Table& table);

// The table the rules use, loaded at the start (budgetTableLoad).
const Table& CurrentTable();

// This PC's profile (read once), and the type the rows give it.
DeviceProfile_s DeviceProfile();
BudgetType DeviceType(const DeviceProfile_s& profile, const std::vector<DeviceRow>& rows);

// One tag's points counted as tagClass: its species part and its instance part.
Points SpeciesPoints(const Table& table, int32_t tag, int32_t tagClass);
Points InstancePoints(const Table& table, int32_t tag, int32_t tagClass);

// The garden's use of each line, kept by the ledger from the tags the workspace counts.
const Points& LedgerUse();

// The serial the view is cached by: raised by every change of the budget (a tag added or removed, the type changed, a
// table loaded).
uint32_t Serial();
void Touch();

}  // namespace detip::native::budget
