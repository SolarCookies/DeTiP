// budget_mods, native only: what the mods' things take of the garden's budget (docs/native_budget.md 8). The game's cost
// tables name no mod tag, so each one's figures are what its file says, and where it says nothing those of the tag it is
// modelled on or of its class. Without mods nothing here has a tag to work on.

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "game/budget/budget.h"
#include "game/budget/budget_internal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::budget {

namespace {

std::map<int32_t, ModCosts>& Said() {
  static std::map<int32_t, ModCosts> costs;
  return costs;
}

ModCosts SaidOf(int32_t tag) {
  const auto found = Said().find(tag);
  return found != Said().end() ? found->second : ModCosts{};
}

// The middle one of what the game's tags of a class cost, by `costOf`, those that cost nothing (its unused tags) left out.
// 0 for a class whose tags all do.
template <typename CostOf>
uint64_t MiddleCost(int32_t tagClass, CostOf&& costOf) {
  std::vector<uint64_t> costs;
  for (const int32_t tag : tags::ClassTags(tagClass)) {
    if (tag >= tags::kBaseEnd) {
      break;
    }
    if (const uint64_t cost = costOf(tag); cost != 0) {
      costs.push_back(cost);
    }
  }
  if (costs.empty()) {
    return 0;
  }
  std::ranges::sort(costs);
  return costs[(costs.size() - 1) / 2];
}

// A mod tag's item cost, from the game's by `costOf`.
template <typename CostOf>
uint64_t ItemCost(int32_t tag, CostOf&& costOf) {
  if (const std::optional<uint32_t> said = SaidOf(tag).item) {
    return *said;
  }
  const int32_t base = tags::BehaviourTag(tag);
  return base < tags::kBaseEnd ? costOf(base) : MiddleCost(support::supportPinataTagClassify(tag), costOf);
}

void Name(Costs& costs, PointLine line, uint64_t points) {
  costs.points[line] = points;
  costs.named = static_cast<uint8_t>(costs.named | (1u << static_cast<uint32_t>(line)));
}

// Every mod tag, given to `each`.
template <typename Each>
void EachModTag(Each&& each) {
  for (int32_t tag = tags::kFirstModTag; tag < tags::End(); ++tag) {
    each(tag);
  }
}

}  // namespace

void SetModCosts(int32_t tag, const ModCosts& costs) {
  Said()[tag] = costs;
}

void AddModItemCosts(std::vector<uint32_t>& tagCosts) {
  EachModTag([&tagCosts](int32_t tag) {
    tagCosts[static_cast<size_t>(tag)] = static_cast<uint32_t>(ItemCost(tag, [&tagCosts](int32_t gameTag) -> uint64_t { return tagCosts[static_cast<size_t>(gameTag)]; }));
  });
}

void AddModEntries(Table& table) {
  table.tags.resize(static_cast<size_t>(tags::End()));
  EachModTag([&table](int32_t tag) {
    const int32_t base = tags::BehaviourTag(tag);
    Entry entry = base < tags::kBaseEnd ? table.tags[static_cast<size_t>(base)] : Entry{};
    Name(entry.instance, PointLine::kSimulation, ItemCost(tag, [&table](int32_t gameTag) { return table.tags[static_cast<size_t>(gameTag)].instance.points[PointLine::kSimulation]; }));
    const ModCosts said = SaidOf(tag);
    if (said.memory) {
      Name(entry.instance, PointLine::kMemory, *said.memory);
    }
    if (said.drawing) {
      Name(entry.instance, PointLine::kDrawing, *said.drawing);
    }
    table.tags[static_cast<size_t>(tag)] = entry;
  });
}

}  // namespace detip::native::budget
