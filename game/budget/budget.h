#pragma once

// budget, native only: the garden budget's one way in (docs/native_budget.md). Every check of the game's garden budget
// goes through here: the guest's own entry points (SpaceCheck1, gardenBudgetGetIsTagAvailable, the item check,
// CheckSpace, SpaceCheck2) forward to these, and the copies of the space check the original inlines for fixed tags
// call them directly. Under the Original type they run the 360's converted code unchanged; the cheat No Garden Limits
// lifts them as one override.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::budget {

// The budget types, in rank order (docs/native_budget.md 4.5).
enum class BudgetType : uint8_t { kOriginal, kLarge, kHuge, kUnlimited };
inline constexpr uint32_t kBudgetTypes = 4;

// Which of the game's checks a call stands for.
enum class CheckFrom : uint8_t {
  kSpaceCheck,    // SpaceCheck1 (sub_824DC380): the tag's own limits
  kTagAvailable,  // gardenBudgetGetIsTagAvailable (sub_824DC2B8): the counted classes' limits of the trap areas and
                  // Langston's shop first, then the space check
};

// The refusal messages a check records (gardenBudgetWorkspace_s::refusedMessage), as the tag won't fit lines read them
// (docs/native_budget.md 2.3).
inline constexpr uint32_t kRefusedNone = 0;
inline constexpr uint32_t kRefusedNoMemory = 1;
inline constexpr uint32_t kRefusedClassFull = 2;
inline constexpr uint32_t kRefusedTagLimit = 3;
inline constexpr uint32_t kRefusedCost = 4;
inline constexpr uint32_t kRefusedGates = 5;
inline constexpr uint32_t kRefusedHelpers = 6;
inline constexpr uint32_t kRefusedLimitedTags = 7;
inline constexpr uint32_t kRefusedTag757 = 8;
inline constexpr uint32_t kRefusedLamps = 9;
inline constexpr uint32_t kRefusedTag767 = 10;
inline constexpr uint32_t kRefusedTag2221 = 11;
inline constexpr uint32_t kRefusedTag798 = 12;
inline constexpr uint32_t kRefusedCountedLimited = 13;
inline constexpr uint32_t kRefusedCounted = 14;
inline constexpr uint32_t kRefusedCosts = 15;
inline constexpr uint32_t kRefusedNearlyFull = 16;

// Whether one more of tag (of its class) fits the garden: 1 when it does (the tag recorded as the last let through),
// else 0 with the refusal recorded (the tag, its class and the message).
int32_t CheckTag(int32_t tag, int32_t tagClass, CheckFrom from);

// Whether the tag an item stands for fits, and for a plant the plant's second tag (gardenBudgetGetIsItemAvailable):
// 1 when it does; else 0, the refusal recorded and the refused tag written to refusedTag when given.
int32_t CheckItem(int32_t item, int32_t* refusedTag);

// Whether the garden reads as nearly full (CheckSpace), and whether a class has run out of room (SpaceCheck2). Both
// bring the occupancy up to date first when it is out of date.
bool NearlyFull();
bool ClassNearlyFull(uint32_t tagClass);

// How full the garden is, from 0 to 0.995 (the highest occupancy level), brought up to date first when it is out of
// date. Read by the game where it weighs the fullness itself (Dedos, a produce point).
float Fullness();

// The units of the toys and props the garden may hold (the 360's 16), for the slot machine's own test.
uint32_t TagLimitUnits();

// Whether the visitor generator's limit of six visitors holds (false while No Garden Limits is on).
bool VisitorLimitHolds();

// The type of the garden that is loaded (Original outside a garden and for a garden saved before the types).
BudgetType CurrentType();

// The garden's type changed (6.4): a higher type always; a lower one only when the garden is under it on every line and
// limit, else false with the reason the help strip shows in *whyNot. Takes effect at the next check.
bool SetCurrentType(BudgetType type, std::string* whyNot);

// The lowest type whose rules the garden passes as it is now (11.2): a pure function of the counts and the table.
BudgetType FitsType();

// Why the type cannot be changed now (in a trap area or Langston's shop, outside a garden), empty when it can.
std::string TypeLockedReason();

// A new garden is made (StartNewGarden): it takes the type the budget.default_type setting resolves to (4.5.1).
void NewGardenStarted();

// A box joining another's garden takes the host garden's type from the join's garden message (11.4): the garden is
// the host's, and so is its type, which the joiner's views then show. The joiner's own garden takes its own type again
// when it loads.
void TakeHostGardenType(uint32_t type);

// The type a new garden takes: budget.default_type, or for "auto" the hardware's type resolved once at the start
// (budget.default_type_resolved, which a recording keeps).
BudgetType NewGardenType();

// Called once at the start of a run, before the recording or the replay starts: budget.default_type_resolved set to the
// type this PC's hardware gives (DeviceProfile), which a recording then keeps. A replay's types are its recording's
// instead: both settings start at Original (what a recording made before the types played with) and the replay puts the
// recording's values over them.
void ResolveDefaultType(bool replaying);

// A type's settings value ("original", "large", ...) and back; false for a text that names no type.
std::string_view TypeKey(BudgetType type);
bool TypeFromKey(std::string_view key, BudgetType* type);

// The cost table (6.1): data/budget_costs.json beside the program, read once at the start; false (the problem logged)
// when it is missing or does not read, and the program stops. Its version and its rules version, as a garden's save and
// a recording name them.
bool budgetTableLoad(const std::filesystem::path& programFolder);
uint32_t TableVersion();
uint32_t TableRules();

// What one of a mod's things takes of the garden's budget (8), where its file says it. A figure left out is that of the tag
// it is modelled on; without one the item cost is the middle one of its class's and the rest the class's own.
struct ModCosts {
  std::optional<uint32_t> item;     // the 360's item cost, which is the simulation points of the other types too
  std::optional<uint32_t> memory;   // KiB
  std::optional<uint32_t> drawing;  // points
};
// A mod tag nothing is said of here takes the figures above.
void SetModCosts(int32_t tag, const ModCosts& costs);
// The mod tags put in the cost table, which is loaded before the mods are (modding_features.cpp, once the costs are set).
void TakeModTags();
// The mod tags' item costs put behind the game's own, by tag (gardenBudgetConstruct).
void AddModItemCosts(std::vector<uint32_t>& tagCosts);

// The garden's save (6.2): its budget type, and the table and rules versions it was saved under, written and read with
// the garden's own fields (gardenMainWorkspace_Serialise). A save without them (made before the types) loads as
// Original.
void SerialiseGardenBudget(serialise::serialiseStream_s* stream);

// Whether the garden was saved under an older table than this program's (6.3), for the Budgets tab's notice.
bool TableUpdatedSinceSave();

// The points ledger (4.2), told of each change by the garden budget's workspace after its own counts moved
// (gardenBudgetAddTag, gardenBudgetRemoveTag), and cleared with it (gardenBudgetConstruct). It runs under every type.
void LedgerTagAdded(int32_t tag, int32_t tagClass);
void LedgerTagRemoved(int32_t tag, int32_t tagClass);
void LedgerCleared();

// The workspace's per tag words (docs/native_tags.md 3.3): the guest's tagCounts, tagPhysical (the memory a tag's stats
// asset takes) and tagVirtual, which it kept inside gardenBudgetWorkspace_s as 2,260 words each. Here they are a word a
// tag id, sized tags::End(), and cleared with the workspace (gardenBudgetConstruct calls PerTagCleared).
struct PerTagWords {
  std::vector<uint32_t> counts;
  std::vector<uint32_t> physical;
  std::vector<uint32_t> virtualMemory;
};
PerTagWords& PerTag();
void PerTagCleared();

// The view: a read only snapshot of the budget as lines split into sections, each naming what takes it, for the PC
// settings' Budgets tab and the journal's garden space page (docs/native_budget.md 7). Building it writes nothing the
// game reads.

// The lines a type shows: Original's are the 360's own three levels (memory, the per tag item costs, the class costs);
// the points types' are measured costs (4.1).
enum class LineId : uint8_t { kMemory, kItemCosts, kClassCosts, kSimulation, kDrawing };

// What a section stands for: its category (by the tag class) and, for what the scene walk could not name, where it is.
enum class OwnerKind : uint8_t { kPinata, kPlant, kBuilding, kDecoration, kItem, kInCrate, kComing, kAccessory, kOther };

// A section of a line: one owner, or a group of them.
struct Section {
  uint64_t points = 0;
  uint32_t colour = 0;            // its category's colour (ImGui's packing, 0xAABBGGRR), lighter or darker than its neighbour of one category
  OwnerKind kind = OwnerKind::kOther;
  int32_t tag = 0;                // the tag its journal page opens; 0 for a group of several tags
  uint32_t count = 1;             // owners in it (more than 1 for a group)
  std::string name;               // UTF-8: "Lord Fudgington (Whirlm)", "Leafos", "Whirlm x 12", "Other plants (41)"
  std::string largest;            // for a group of several tags, its largest members ("Whirlm x 3, Sparrowmint x 2")
};

struct Line {
  LineId id = LineId::kMemory;
  std::string_view label;         // "Memory", "Item Costs", ...
  std::string_view unit;          // "KiB", "points"
  uint64_t used = 0;
  uint64_t capacity = 0;          // 0 under Unlimited: no capacity
  uint64_t refuseAt = 0;          // 0.975 of capacity, drawn as a mark
  uint64_t nearlyFullAt = 0;      // 0.95 of capacity
  bool limiting = false;          // the line that refuses first (the fullest)
  std::vector<Section> sections;  // categories in a fixed order, largest first within each
};

// A count limit at 75% of its limit or more: a class's limit, or one of the rules' ("Gates", "Toys and props").
struct CountLimit {
  std::string label;
  uint32_t used = 0;
  uint32_t limit = 0;
};

struct View {
  BudgetType type = BudgetType::kOriginal;
  std::vector<Line> lines;
  std::vector<CountLimit> limits;
  uint32_t serial = 0;            // the budget's serial it was built at; changes whenever any of it changes
};

// The view, built on the game thread when asked and kept until the budget changes. maxSections caps each line (60 for
// the settings tab, 24 for the journal); smaller owners are grouped (7.3).
const View& BudgetView(uint32_t maxSections);

// A line's share in percent (0 to 100 and over), for labels.
uint32_t LinePercent(const Line& line);

// The type's name as the UI shows it ("Original", "Large", ...).
std::string_view TypeName(BudgetType type);

// The view written to the log (--budget-dump).
void LogView(const View& view);

}  // namespace detip::native::budget
