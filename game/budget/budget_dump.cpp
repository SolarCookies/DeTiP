// budget dump, native only (budget_dump.h).

#include "game/budget/budget_dump.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/budget/budget.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/garden/garden_types.h"
#include "game/modding/packets/ground_count.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_system.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::budget {

namespace {

// The view's sections per line in a dump: the settings tab's. The most of a tag a fill adds.
constexpr uint32_t kDumpSections = 60;
constexpr uint32_t kMostFilled = 2000;

enum class Action : uint8_t { kDump, kJournal, kFill, kType };

// One thing to do at a second: its action and, for a fill its tag, for a type change its type.
struct Due {
  uint32_t second = 0;
  Action action = Action::kDump;
  int32_t tag = 0;
  BudgetType type = BudgetType::kOriginal;
};

struct Schedule {
  std::vector<Due> due;       // still to do, in order of their seconds
  platform::Ticks start = 0;  // the game clock as the first list was given
  bool started = false;
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool ReadNumber(std::string_view text, uint32_t* number) {
  const std::from_chars_result read = std::from_chars(text.data(), text.data() + text.size(), *number);
  return read.ec == std::errc() && read.ptr == text.data() + text.size();
}

// Each entry of a comma separated list read by `entry` into a Due; all or none are added.
template <typename ReadEntry>
bool Configure(std::string_view list, ReadEntry entry) {
  std::vector<Due> read;
  while (!list.empty()) {
    const size_t comma = list.find(',');
    Due due;
    if (!entry(list.substr(0, comma), &due)) {
      return false;
    }
    read.push_back(due);
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  Schedule& wanted = Wanted();
  if (!wanted.started) {
    wanted.start = platform::GameNow();
    wanted.started = true;
  }
  wanted.due.insert(wanted.due.end(), read.begin(), read.end());
  std::stable_sort(wanted.due.begin(), wanted.due.end(), [](const Due& a, const Due& b) { return a.second < b.second; });
  return true;
}

// "<second>:<value>": the second, and the text after the colon.
bool SplitSecond(std::string_view entry, Due* due, std::string_view* value) {
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || !ReadNumber(entry.substr(0, colon), &due->second)) {
    return false;
  }
  *value = entry.substr(colon + 1);
  return true;
}

// As many of a tag as the rules let in, each added to the counts; then the refusal.
void Fill(int32_t tag) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  uint32_t added = 0;
  while (added < kMostFilled && CheckTag(tag, tagClass, CheckFrom::kTagAvailable) != 0) {
    garden::gardenBudgetAddTag(tag, tagClass);
    ++added;
  }
  const garden::gardenBudgetWorkspace_s& budget = *garden::gardenBudgetGet();
  platform::LogInfo("--budget-fill: {} more of tag {} ({}) let in under the {} type, the garden holding {} of its class; then refused with message {}", added, tag, support::supportPinataTagName(tag), TypeKey(CurrentType()), budget.typeCounts[tagClass], budget.refusedMessage);
}

// The mods' packets on the garden's ground, each beside the base it counts as (modding/packets/ground_count.h).
void LogModsGround() {
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  const modding::packets::Ground* const ground = garden != nullptr ? garden::gardenMainGetLinkedDiggableSurface(garden) : nullptr;
  if (ground == nullptr) {
    return;
  }
  for (const modding::packets::GroundCount& count : modding::packets::CountGround(ground)) {
    platform::LogInfo("budget: {} covers {:.2f} percent of the ground, {} vertices of its {}", count.packet->path, count.share * 100.0f, count.vertices, modding::packets::NameOf(count.packet->base));
  }
}

void SetType(BudgetType type) {
  std::string whyNot;
  if (SetCurrentType(type, &whyNot)) {
    platform::LogInfo("--budget-type: the garden's type is {}", TypeKey(CurrentType()));
  } else {
    platform::LogInfo("--budget-type: {} refused: {}", TypeKey(type), whyNot);
  }
}

}  // namespace

bool budgetDumpConfigure(std::string_view list) {
  return Configure(list, [](std::string_view entry, Due* due) {
    due->action = Action::kDump;
    return ReadNumber(entry, &due->second);
  });
}

bool budgetJournalConfigure(std::string_view second) {
  return Configure(second, [](std::string_view entry, Due* due) {
    due->action = Action::kJournal;
    return ReadNumber(entry, &due->second);
  });
}

bool budgetFillConfigure(std::string_view list) {
  return Configure(list, [](std::string_view entry, Due* due) {
    std::string_view value;
    uint32_t tag = 0;
    due->action = Action::kFill;
    if (!SplitSecond(entry, due, &value) || !ReadNumber(value, &tag) || !tags::IsTag(static_cast<int32_t>(tag))) {
      return false;
    }
    due->tag = static_cast<int32_t>(tag);
    return true;
  });
}

bool budgetTypeConfigure(std::string_view list) {
  return Configure(list, [](std::string_view entry, Due* due) {
    std::string_view value;
    due->action = Action::kType;
    return SplitSecond(entry, due, &value) && TypeFromKey(value, &due->type);
  });
}

void budgetDumpTick() {
  Schedule& wanted = Wanted();
  if (wanted.due.empty()) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as the debug options' do, so a
  // replay that sets them again later in its start sees them due on the same frames.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const double now = platform::TicksToSeconds(platform::GameNow() - from);
  while (!wanted.due.empty() && now >= static_cast<double>(wanted.due.front().second)) {
    const Due due = wanted.due.front();
    wanted.due.erase(wanted.due.begin());
    switch (due.action) {
      case Action::kDump:
        LogView(BudgetView(kDumpSections));
        LogModsGround();
        break;
      case Action::kJournal:
        platform::LogInfo("--budget-journal: the journal opens at its garden space page");
        ui::uiSystemPinataOpenJournalSpace();
        break;
      case Action::kFill:
        Fill(due.tag);
        break;
      case Action::kType:
        SetType(due.type);
        break;
    }
  }
}

}  // namespace detip::native::budget
