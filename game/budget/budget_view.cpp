// budget_view, native only: the budget as lines split into sections, each naming what takes it (docs/native_budget.md
// 7). Built on the game thread when asked, from the garden budget's workspace, the ledger and a walk of the garden
// scene's avatars; it writes nothing the game reads, so opening the settings or the journal cannot change a replay.

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/budget/budget.h"
#include "game/budget/budget_internal.h"
#include "game/ds/ds_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/loc/loc_detip.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::budget {

using garden::gardenBudgetWorkspace_s;

namespace {

// The 360's memory figures the Original memory line reads (as meUpdateOccupancyLevels works them out): the address
// range and the 64 MB mark; its item cost pool, the memory limit less 115,000; and its class cost pool, 1 / 8.1816566e-8
// bytes, in KiB.
constexpr uint64_t kAddressRange = 0x20000000;
constexpr uint64_t kMemoryMark = 0x4000000;
constexpr uint64_t kItemCostReserved = 115000;
constexpr uint64_t kClassCostPoolKiB = 11936;
constexpr uint32_t kKiBShift = 10;

// The marks drawn on a line, in thousandths of its capacity: the refusal (0.975) and nearly full (0.95).
constexpr uint64_t kRefuseThousandths = 975;
constexpr uint64_t kNearlyFullThousandths = 950;

// The class whose leftover count is worn (an accessory on a pinata the walk did not see).
constexpr int32_t kClassAccessory = 4;

// A count limit is listed from three quarters of it.
constexpr uint32_t kListLimitQuarters = 3;

// The categories sections are coloured and ordered by (7.3), and the tag classes of each.
enum class Category : uint8_t { kPinatas, kPlants, kBuildings, kDecorations, kItems };
inline constexpr uint32_t kCategories = 5;

Category CategoryOf(int32_t tagClass) {
  switch (tagClass) {
    case 0:   // Animal
    case 2:   // Helper
    case 12:  // Egg
      return Category::kPinatas;
    case 5:   // BifPlant
    case 6:   // BifTree
    case 7:   // Bud
    case 16:  // FlowerHead
    case 17:  // Fruit
    case 25:  // Produce
    case 28:  // Seed
    case 29:  // SeedHole
    case 36:  // Vegetable
      return Category::kPlants;
    case 13:  // Fence
    case 18:  // Home
    case 19:  // HouseBlock
    case 24:  // Paving
      return Category::kBuildings;
    case 4:   // Accessory
    case 27:  // Prop
    case 42:  // ZZToy
      return Category::kDecorations;
    default:
      return Category::kItems;
  }
}

OwnerKind KindOf(Category category) {
  switch (category) {
    case Category::kPinatas:
      return OwnerKind::kPinata;
    case Category::kPlants:
      return OwnerKind::kPlant;
    case Category::kBuildings:
      return OwnerKind::kBuilding;
    case Category::kDecorations:
      return OwnerKind::kDecoration;
    case Category::kItems:
      break;
  }
  return OwnerKind::kItem;
}

// A colour in ImGui's packing (0xAABBGGRR), opaque.
constexpr uint32_t Rgb(uint32_t red, uint32_t green, uint32_t blue) {
  return 0xFF000000u | (blue << 16) | (green << 8) | red;
}

// Each category's colour in the game's palette (the settings canvas's orange and header blue, a leaf green, a purple
// and the trace yellow), and the darker step its every other section takes.
struct CategoryColours {
  uint32_t light;
  uint32_t dark;
};

constexpr CategoryColours kColours[kCategories] = {
    {Rgb(0xEB, 0xAB, 0x0F), Rgb(0xC4, 0x86, 0x0A)},  // pinatas
    {Rgb(0x6C, 0xC2, 0x3C), Rgb(0x4A, 0x96, 0x28)},  // plants
    {Rgb(0x2F, 0x93, 0xD3), Rgb(0x0F, 0x6B, 0xA8)},  // buildings
    {Rgb(0xA8, 0x6C, 0xD4), Rgb(0x82, 0x4C, 0xAE)},  // decorations
    {Rgb(0xF4, 0xD4, 0x3C), Rgb(0xCF, 0xAE, 0x1E)},  // items
};

// The loc keys of the categories' groups of small owners ("Other pinatas (41)").
constexpr std::string_view kOtherKeys[kCategories] = {"budget.other.pinatas", "budget.other.plants", "budget.other.buildings", "budget.other.decorations", "budget.other.items"};

// UTF-16 (the game's names) as UTF-8.
std::string Utf8(std::u16string_view text) {
  std::string out;
  out.reserve(text.size());
  for (size_t index = 0; index < text.size(); ++index) {
    uint32_t code = text[index];
    if (code >= 0xD800 && code < 0xDC00 && index + 1 < text.size() && text[index + 1] >= 0xDC00 && text[index + 1] < 0xE000) {
      code = 0x10000 + ((code - 0xD800) << 10) + (text[index + 1] - 0xDC00);
      ++index;
    }
    if (code < 0x80) {
      out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (code >> 6)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (code >> 12)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (code >> 18)));
      out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
  }
  return out;
}

std::string_view Text(std::string_view key) {
  return loc::locDetipText(key);
}

// A tag's stats when the stats manager holds them already, else null. The view never loads stats: that would change
// the manager's state, which the game reads.
const stats::statsCommon_s* LoadedStats(int32_t tag) {
  const stats::statsManagerUnit_s* unit = stats::statsManagerGetWorkspace()->lookup.get()[tag].get();
  return unit != nullptr ? unit->common.get() : nullptr;
}

// Whether a tag's stats name a journal entry text the install has: only then is its loc name looked up, as looking up
// a missing text stops the game (the dirty disc screen).
bool HasJournalText(const stats::statsCommon_s* stats) {
  char name[256] = {};
  stats::statsCommonGetJournalEntryLoctextAid(stats, name);
  if (name[0] == 0) {
    return false;
  }
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return asset::assetDbExists(aid) != 0;
}

// A tag's name as the game shows it (its stats' loc name), or, when its stats are not loaded or it has no name, its tag
// name after the class ("Animal_whirlm" as "whirlm").
std::string SpeciesName(int32_t tag) {
  constexpr std::u16string_view kNoName = u"?";
  if (const stats::statsCommon_s* stats = LoadedStats(tag); stats != nullptr && HasJournalText(stats)) {
    const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats);
    if (name != nullptr && name[0] != 0 && name != kNoName) {
      return Utf8(name);
    }
  }
  const std::string_view full = support::supportPinataTagName(tag);
  const size_t underscore = full.find('_');
  return std::string(underscore != std::string_view::npos ? full.substr(underscore + 1) : full);
}

// One owner the walk found, or the rest of a tag's count it could not place (a group).
struct Owner {
  int32_t tag = 0;
  int32_t tagClass = 0;
  uint32_t count = 1;
  bool group = false;
  std::string name;
};

// The garden scene's counted pinatas and objects, each as an owner of its tag; then what is left of each tag's count
// (in crates, on its way, worn) as one group a tag. Owners are found here, never from the add calls, as some adds have
// no object yet (7.3).
std::vector<Owner> FindOwners(const gardenBudgetWorkspace_s& budget) {
  std::vector<Owner> owners;
  std::vector<uint32_t> placed(static_cast<size_t>(tags::End()), 0);
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  app::appScene_s* scene = garden != nullptr ? garden->scene.get() : nullptr;
  if (scene != nullptr) {
    for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
      avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
      if (avatar::avatarInstGetIsRemoved(avatar) != 0) {
        continue;
      }
      const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
      if (juice == nullptr || juice->garden == nullptr || !pinatajuice::pinatajuiceCountsInGardenBudget(juice)) {
        continue;
      }
      const int32_t tag = juice->tag;
      if (!tags::IsTag(tag) || placed[tag] >= PerTag().counts[tag]) {
        continue;
      }
      ++placed[tag];
      Owner owner;
      owner.tag = tag;
      owner.tagClass = juice->tagClass;
      const char16_t* given = juice->userDefinedName.get();
      owner.name = given != nullptr && given[0] != 0 ? std::format("{} ({})", Utf8(given), SpeciesName(tag)) : SpeciesName(tag);
      owners.push_back(std::move(owner));
    }
  }
  for (uint32_t tag = 1; tag < static_cast<uint32_t>(tags::End()); ++tag) {
    if (static_cast<int32_t>(tag) == tags::kSentinel || PerTag().counts[tag] <= placed[tag]) {
      continue;
    }
    Owner rest;
    rest.tag = static_cast<int32_t>(tag);
    rest.tagClass = support::supportPinataTagClassify(rest.tag);
    rest.count = PerTag().counts[tag] - placed[tag];
    rest.group = true;
    rest.name = SpeciesName(rest.tag);
    owners.push_back(std::move(rest));
  }
  return owners;
}

// What one instance of a tag (counted as its class) takes on a line, and what the first of it takes besides.
uint64_t InstanceOn(LineId line, const gardenBudgetWorkspace_s& budget, const Table& table, int32_t tag, int32_t tagClass) {
  const garden::gardenBudgetCost_s& cost = budget.costs->classes[tagClass];
  switch (line) {
    case LineId::kMemory:
      return CurrentType() == BudgetType::kOriginal ? cost.memory >> kKiBShift : InstancePoints(table, tag, tagClass)[PointLine::kMemory];
    case LineId::kItemCosts:
      return budget.budgetData->costs[tag];
    case LineId::kClassCosts:
      return (cost.cost >> kKiBShift) + (cost.memory >> kKiBShift);
    case LineId::kSimulation:
      return InstancePoints(table, tag, tagClass)[PointLine::kSimulation];
    case LineId::kDrawing:
      return InstancePoints(table, tag, tagClass)[PointLine::kDrawing];
  }
  return 0;
}

uint64_t SpeciesOn(LineId line, const gardenBudgetWorkspace_s& budget, const Table& table, int32_t tag, int32_t tagClass) {
  switch (line) {
    case LineId::kMemory:
      if (CurrentType() == BudgetType::kOriginal) {
        return (static_cast<uint64_t>(PerTag().virtualMemory[tag]) + PerTag().physical[tag]) >> kKiBShift;
      }
      return SpeciesPoints(table, tag, tagClass)[PointLine::kMemory];
    case LineId::kSimulation:
      return SpeciesPoints(table, tag, tagClass)[PointLine::kSimulation];
    case LineId::kDrawing:
      return SpeciesPoints(table, tag, tagClass)[PointLine::kDrawing];
    case LineId::kItemCosts:
    case LineId::kClassCosts:
      break;
  }
  return 0;
}

// Original's three lines (4.4): the 360's own figures, worked out as meUpdateOccupancyLevels does but kept here.
std::vector<Line> OriginalLines(const gardenBudgetWorkspace_s& budget) {
  const uint64_t free = kAddressRange - budget.audioInUse - budget.memoryInUse;
  const uint64_t over = free < kMemoryMark ? 0 : free - kMemoryMark;
  const uint64_t tags = static_cast<uint64_t>(budget.totalVirtual) + budget.totalPhysical;
  std::vector<Line> lines(3);
  lines[0].id = LineId::kMemory;
  lines[0].label = Text("budget.line.memory");
  lines[0].unit = Text("budget.unit.kib");
  lines[0].used = tags >> kKiBShift;
  lines[0].capacity = (over + tags) >> kKiBShift;
  lines[1].id = LineId::kItemCosts;
  lines[1].label = Text("budget.line.itemcosts");
  lines[1].unit = Text("budget.unit.points");
  lines[1].used = budget.totalTagCost;
  lines[1].capacity = budget.memoryLimit - kItemCostReserved;
  lines[2].id = LineId::kClassCosts;
  lines[2].label = Text("budget.line.classcosts");
  lines[2].unit = Text("budget.unit.kib");
  lines[2].used = budget.totalCosts >> kKiBShift;
  lines[2].capacity = kClassCostPoolKiB;
  return lines;
}

// The points types' three lines (4.1), from the ledger and the type's capacities.
std::vector<Line> PointLines(const Table& table, BudgetType type) {
  const TypeFigures& figures = table.types[static_cast<uint32_t>(type)];
  const Points& use = LedgerUse();
  constexpr struct {
    LineId id;
    PointLine point;
    std::string_view label;
    std::string_view unit;
  } kLines[] = {
      {LineId::kMemory, PointLine::kMemory, "budget.line.memory", "budget.unit.kib"},
      {LineId::kSimulation, PointLine::kSimulation, "budget.line.simulation", "budget.unit.points"},
      {LineId::kDrawing, PointLine::kDrawing, "budget.line.drawing", "budget.unit.points"},
  };
  std::vector<Line> lines;
  for (const auto& each : kLines) {
    Line line;
    line.id = each.id;
    line.label = Text(each.label);
    line.unit = Text(each.unit);
    line.used = use[each.point];
    line.capacity = figures.capacity[each.point];
    lines.push_back(std::move(line));
  }
  return lines;
}

// A section in the making, with the members a group holds (by tag: count and points) for its largest members' text.
struct Draft {
  Section section;
  Category category = Category::kItems;
  bool categoryGroup = false;
  std::map<int32_t, std::pair<uint32_t, uint64_t>> members;
};

void AddMember(Draft& draft, int32_t tag, uint32_t count, uint64_t points) {
  auto& member = draft.members[tag];
  member.first += count;
  member.second += points;
}

// The largest members of a group, "Whirlm x 3, Sparrowmint x 2", three at most.
std::string LargestMembers(const Draft& draft) {
  std::vector<std::pair<int32_t, std::pair<uint32_t, uint64_t>>> members(draft.members.begin(), draft.members.end());
  std::stable_sort(members.begin(), members.end(), [](const auto& a, const auto& b) { return a.second.second > b.second.second; });
  std::string text;
  for (size_t index = 0; index < members.size() && index < 3; ++index) {
    if (!text.empty()) {
      text += ", ";
    }
    text += std::format("{} x {}", SpeciesName(members[index].first), members[index].second.first);
  }
  return text;
}

// A line's sections from the owners (7.3): an owner of a narrow share (less than 1 / maxSections of the line) merged
// into its species, a species still narrow into its category's group, and while the line has more sections than
// maxSections the smallest folded into its category's group; then ordered by category, largest first, and coloured.
std::vector<Section> MakeSections(const Line& line, const std::vector<Owner>& owners, const gardenBudgetWorkspace_s& budget, const Table& table, uint32_t maxSections) {
  std::vector<Draft> drafts;
  std::vector<bool> speciesTaken(static_cast<size_t>(tags::End()), false);
  uint64_t total = 0;
  std::vector<uint64_t> points(owners.size(), 0);
  for (size_t index = 0; index < owners.size(); ++index) {
    const Owner& owner = owners[index];
    uint64_t taken = InstanceOn(line.id, budget, table, owner.tag, owner.tagClass) * owner.count;
    if (!speciesTaken[owner.tag]) {
      taken += SpeciesOn(line.id, budget, table, owner.tag, owner.tagClass);
      speciesTaken[owner.tag] = true;
    }
    points[index] = taken;
    total += taken;
  }
  if (total == 0 || maxSections == 0) {
    return {};
  }
  const uint64_t narrow = total / maxSections;
  std::map<int32_t, Draft> species;
  for (size_t index = 0; index < owners.size(); ++index) {
    const Owner& owner = owners[index];
    if (points[index] == 0) {
      continue;
    }
    const Category category = CategoryOf(owner.tagClass);
    if (points[index] >= narrow && !owner.group) {
      Draft draft;
      draft.category = category;
      draft.section.points = points[index];
      draft.section.kind = KindOf(category);
      draft.section.tag = owner.tag;
      draft.section.name = owner.name;
      drafts.push_back(std::move(draft));
      continue;
    }
    const auto [entry, added] = species.try_emplace(owner.tag);
    Draft& kind = entry->second;
    if (added) {
      kind.category = category;
      kind.section.tag = owner.tag;
      kind.section.count = 0;
      kind.section.kind = owner.group ? (owner.tagClass == kClassAccessory ? OwnerKind::kAccessory : OwnerKind::kOther) : KindOf(category);
    }
    kind.section.points += points[index];
    kind.section.count += owner.count;
    AddMember(kind, owner.tag, owner.count, points[index]);
  }
  std::array<Draft, kCategories> others;
  for (uint32_t index = 0; index < kCategories; ++index) {
    others[index].category = static_cast<Category>(index);
    others[index].categoryGroup = true;
    others[index].section.kind = KindOf(others[index].category);
    others[index].section.count = 0;
  }
  const auto fold = [&others](Draft& draft) {
    Draft& other = others[static_cast<uint32_t>(draft.category)];
    other.section.points += draft.section.points;
    other.section.count += draft.section.count;
    for (const auto& [tag, member] : draft.members) {
      AddMember(other, tag, member.first, member.second);
    }
    if (draft.members.empty()) {
      AddMember(other, draft.section.tag, draft.section.count, draft.section.points);
    }
  };
  for (auto& [tag, draft] : species) {
    const uint32_t count = draft.section.count;
    draft.section.name = count > 1 ? std::format("{} x {}", SpeciesName(tag), count) : SpeciesName(tag);
    if (draft.section.points >= narrow) {
      drafts.push_back(std::move(draft));
    } else {
      fold(draft);
    }
  }
  const auto groups = [&others] { return static_cast<size_t>(std::count_if(others.begin(), others.end(), [](const Draft& other) { return other.section.points != 0; })); };
  while (!drafts.empty() && drafts.size() + groups() > maxSections) {
    const auto smallest = std::min_element(drafts.begin(), drafts.end(), [](const Draft& a, const Draft& b) { return a.section.points < b.section.points; });
    fold(*smallest);
    drafts.erase(smallest);
  }
  for (Draft& other : others) {
    if (other.section.points == 0) {
      continue;
    }
    other.section.tag = other.members.size() == 1 ? other.members.begin()->first : 0;
    other.section.name = std::format("{} ({})", Text(kOtherKeys[static_cast<uint32_t>(other.category)]), other.section.count);
    other.section.largest = LargestMembers(other);
    drafts.push_back(std::move(other));
  }
  std::stable_sort(drafts.begin(), drafts.end(), [](const Draft& a, const Draft& b) {
    if (a.category != b.category) {
      return a.category < b.category;
    }
    if (a.categoryGroup != b.categoryGroup) {
      return !a.categoryGroup;
    }
    return a.section.points > b.section.points;
  });
  std::vector<Section> sections;
  uint32_t step = 0;
  Category last = Category::kItems;
  for (size_t index = 0; index < drafts.size(); ++index) {
    Draft& draft = drafts[index];
    step = index != 0 && draft.category == last ? step + 1 : 0;
    last = draft.category;
    const CategoryColours& colours = kColours[static_cast<uint32_t>(draft.category)];
    draft.section.colour = step % 2 == 0 ? colours.light : colours.dark;
    sections.push_back(std::move(draft.section));
  }
  return sections;
}

// The class limits and the rules' count limits at three quarters of their limit or more (9.1), scaled by the type's
// count factor.
std::vector<CountLimit> MakeLimits(const gardenBudgetWorkspace_s& budget, uint32_t factor) {
  std::vector<CountLimit> limits;
  if (factor == 0) {
    return limits;
  }
  const auto list = [&limits, factor](std::string label, uint32_t used, uint32_t limit) {
    const uint32_t scaled = limit * factor;
    if (scaled != 0 && used * 4 >= scaled * kListLimitQuarters) {
      limits.push_back(CountLimit{std::move(label), used, scaled});
    }
  };
  for (uint32_t tagClass = 0; tagClass < garden::kBudgetClasses; ++tagClass) {
    const uint32_t limit = budget.costs->classes[tagClass].limit;
    if (limit != 0) {
      list(std::string(Text(std::format("budget.class.{}", support::supportPinataTagClassName(static_cast<int32_t>(tagClass))))), budget.typeCounts[tagClass], limit);
    }
  }
  list(std::string(Text("budget.limit.gates")), budget.gateCount, kMostGates);
  list(std::string(Text("budget.limit.toysandprops")), budget.tagLimitUnits, kMostTagLimitUnits);
  list(std::string(Text("budget.limit.lamps")), budget.lampTagCount, kMostLampTags);
  return limits;
}

View Build(uint32_t maxSections) {
  View view;
  view.type = CurrentType();
  view.serial = Serial();
  const gardenBudgetWorkspace_s& budget = *garden::gardenBudgetGet();
  if (budget.budgetData == nullptr || budget.costs == nullptr) {
    return view;
  }
  const Table& table = CurrentTable();
  view.lines = view.type == BudgetType::kOriginal ? OriginalLines(budget) : PointLines(table, view.type);
  const std::vector<Owner> owners = FindOwners(budget);
  uint64_t fullest = 0;
  Line* limiting = nullptr;
  for (Line& line : view.lines) {
    line.refuseAt = line.capacity * kRefuseThousandths / 1000;
    line.nearlyFullAt = line.capacity * kNearlyFullThousandths / 1000;
    line.sections = MakeSections(line, owners, budget, table, maxSections);
    const uint64_t share = line.capacity != 0 ? line.used * 1000000 / line.capacity : 0;
    if (line.capacity != 0 && (limiting == nullptr || share > fullest)) {
      fullest = share;
      limiting = &line;
    }
  }
  if (limiting != nullptr) {
    limiting->limiting = true;
  }
  view.limits = MakeLimits(budget, table.types[static_cast<uint32_t>(view.type)].countFactor);
  return view;
}

struct Cache {
  uint32_t maxSections = 0;
  View view;
  bool built = false;
};

}  // namespace

const View& BudgetView(uint32_t maxSections) {
  static std::vector<Cache> caches;
  for (Cache& cache : caches) {
    if (cache.maxSections == maxSections) {
      if (!cache.built || cache.view.serial != Serial() || cache.view.type != CurrentType()) {
        cache.view = Build(maxSections);
        cache.built = true;
      }
      return cache.view;
    }
  }
  caches.push_back(Cache{maxSections, Build(maxSections), true});
  return caches.back().view;
}

uint32_t LinePercent(const Line& line) {
  if (line.capacity == 0) {
    return 0;
  }
  return static_cast<uint32_t>((line.used * 100 + line.capacity / 2) / line.capacity);
}

std::string_view TypeName(BudgetType type) {
  switch (type) {
    case BudgetType::kOriginal:
      return Text("budget.type.original");
    case BudgetType::kLarge:
      return Text("budget.type.large");
    case BudgetType::kHuge:
      return Text("budget.type.huge");
    case BudgetType::kUnlimited:
      return Text("budget.type.unlimited");
  }
  return {};
}

void LogView(const View& view) {
  platform::LogInfo("budget: view of a {} garden (serial {}), {} lines", TypeName(view.type), view.serial, view.lines.size());
  for (const Line& line : view.lines) {
    platform::LogInfo("budget:   {}: {} of {} {} ({}%){}, refused at {}, {} sections", line.label, line.used, line.capacity, line.unit, LinePercent(line), line.limiting ? ", the fullest" : "", line.refuseAt, line.sections.size());
    for (const Section& section : line.sections) {
      platform::LogInfo("budget:     {} {}: tag {}, {} owners, kind {}, colour {:08X}{}{}", section.points, section.name, section.tag, section.count, static_cast<uint32_t>(section.kind), section.colour, section.largest.empty() ? "" : ", largest ", section.largest);
    }
  }
  for (const CountLimit& limit : view.limits) {
    platform::LogInfo("budget:   limit {}: {} of {}", limit.label, limit.used, limit.limit);
  }
}

}  // namespace detip::native::budget
