// settings budget page, native only (settings_budget_page.h).

#include "game/settings/settings_budget_page.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include <imgui.h>

#include "game/budget/budget.h"
#include "game/garden/garden.h"
#include "game/loc/loc_detip.h"
#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/settings/settings_canvas.h"
#include "game/settings/settings_game_options.h"
#include "game/settings/settings_row.h"
#include "game/tags/tags_dormant.h"

namespace detip::native::settings {

namespace {

// The view's sections per line on this page.
constexpr uint32_t kSections = 60;

// The room a bar row's label takes ("Item Costs 100%"), and how far over the use a bar without a capacity reaches
// (Unlimited: the scale grows with the use).
constexpr float kBarLabelWidth = 200.0f;
constexpr float kUnboundedScale = 1.25f;

// The most lines a view has.
constexpr size_t kMostLines = 3;

std::string_view Text(std::string_view key) {
  return loc::locDetipText(key);
}

// A number with its thousands apart ("3,200").
std::string Thousands(uint64_t value) {
  std::string digits = std::to_string(value);
  for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) {
    digits.insert(static_cast<size_t>(at), ",");
  }
  return digits;
}

// What the page keeps from frame to frame, as its rows are made again every frame: the highlighted section of each
// line, and the note the pointer's section gives (drawn after every row).
struct PageState {
  std::array<int, kMostLines> highlight{};
  std::string note;
  ImVec2 noteAt{0.0f, 0.0f};
  std::string refusal;  // why the last change of the type was refused, until the type changes
};

PageState& State() {
  static PageState state;
  return state;
}

bool InGarden() {
  return garden::gardenMainGetGarden() != nullptr;
}

// The label a change of the garden's type is kept under in a recording (replayNoteGameOption), and found by again.
constexpr std::string_view kTypeOptionLabel = "Budget Type";

// The garden's budget type (6.4): left and right step it down and up (not round); raising always works, lowering is
// refused while the garden is over the lower type, the help strip saying why. A change is kept in a recording as a
// game option.
class TypeRow final : public Row {
 public:
  std::string Label() const override { return std::string(Text("budget.row.type")); }
  std::string Value() const override { return std::string(budget::TypeName(budget::CurrentType())); }

  std::string Help() const override {
    if (!State().refusal.empty()) {
      return State().refusal;
    }
    if (const std::string locked = budget::TypeLockedReason(); !locked.empty()) {
      return locked;
    }
    return loc::locDetipFormat("budget.help.type", {budget::TypeName(budget::FitsType())});
  }

  bool Changeable() const override { return budget::TypeLockedReason().empty(); }

  void Step(int direction) override {
    const int rank = std::clamp(static_cast<int>(budget::CurrentType()) + direction, 0, static_cast<int>(budget::kBudgetTypes) - 1);
    const auto wanted = static_cast<budget::BudgetType>(rank);
    if (wanted == budget::CurrentType() || !Changeable()) {
      return;
    }
    std::string whyNot;
    if (!budget::SetCurrentType(wanted, &whyNot)) {
      State().refusal = whyNot;
      return;
    }
    State().refusal.clear();
    replay::replayNoteGameOption(kTypeOptionLabel, static_cast<double>(rank));
  }

  void Reset() override {}
};

// Outside a garden: the type a new garden takes (budget.default_type), "Auto" naming the type this PC gives.
class NewGardensRow final : public Row {
 public:
  std::string Label() const override { return std::string(Text("budget.row.newgardens")); }

  std::string Value() const override {
    const std::string& value = settingsText(kBudgetDefaultType);
    budget::BudgetType type = budget::BudgetType::kOriginal;
    if (budget::TypeFromKey(value, &type)) {
      return std::string(budget::TypeName(type));
    }
    return loc::locDetipFormat("budget.value.auto", {budget::TypeName(budget::NewGardenType())});
  }

  std::string Help() const override { return loc::locDetipFormat("budget.help.newgardens.row", {budget::TypeName(budget::NewGardenType())}); }
  bool Changeable() const override { return true; }

  void Step(int direction) override {
    const Setting* setting = settingsFind(kBudgetDefaultType);
    if (setting == nullptr) {
      return;
    }
    const int count = static_cast<int>(setting->choices.size());
    const auto at = std::ranges::find(setting->choices, settingsText(kBudgetDefaultType), &SettingChoice::value);
    const int index = at == setting->choices.end() ? 0 : static_cast<int>(at - setting->choices.begin());
    settingsSet(kBudgetDefaultType, setting->choices[static_cast<size_t>((index + direction + count) % count)].value);
  }

  void Reset() override {
    if (const Setting* setting = settingsFind(kBudgetDefaultType)) {
      settingsSet(kBudgetDefaultType, setting->defaultText);
    }
  }
};

// The notice of a garden saved under an older cost table (6.3).
class NoticeRow final : public Row {
 public:
  std::string Label() const override { return std::string(Text("budget.row.updated")); }
  std::string Value() const override { return {}; }
  std::string Help() const override { return std::string(Text("budget.help.updated")); }
  bool Changeable() const override { return false; }
  void Step(int) override {}
  void Reset() override {}
  std::string_view AcceptLabel() const override { return {}; }
};

// A notice of dormant objects (docs/native_tags.md 3.6): one row a missing mod ("Mymod is missing", its objects
// waiting for it), and one a mod whose objects wait for space.
class DormantRow final : public Row {
 public:
  explicit DormantRow(const tags::DormantNotice& notice) : notice_(notice) {}

  std::string Label() const override { return Format("budget.row.dormant"); }
  std::string Value() const override { return Format("budget.value.dormant"); }
  std::string Help() const override { return Format("budget.help.dormant"); }
  bool Changeable() const override { return false; }
  void Step(int) override {}
  void Reset() override {}
  std::string_view AcceptLabel() const override { return {}; }

 private:
  std::string Format(std::string_view stem) const {
    const std::string key = std::format("{}.{}", stem, notice_.reason == tags::DormantReason::kMissingMod ? "mod" : "space");
    const std::string objects = std::to_string(notice_.objects);
    return loc::locDetipFormat(key, {notice_.nameSpace, objects});
  }

  tags::DormantNotice notice_;
};

// The share of a line a number of its points is, in percent.
uint64_t PercentOf(uint64_t points, const budget::Line& line) {
  const uint64_t whole = line.capacity != 0 ? line.capacity : line.used;
  return whole != 0 ? (points * 100 + whole / 2) / whole : 0;
}

// What the help strip and the note say of a section.
std::string SectionText(const budget::Section& section, const budget::Line& line) {
  const std::string points = Thousands(section.points);
  const std::string percent = std::to_string(PercentOf(section.points, line));
  if (section.largest.empty()) {
    return loc::locDetipFormat("budget.help.section", {section.name, points, line.unit, percent, line.label});
  }
  return loc::locDetipFormat("budget.help.group", {section.name, points, line.unit, percent, line.label, section.largest});
}

// One line of the view: its label and share, then a bar of its sections where the LCD would be.
class BarRow final : public Row {
 public:
  BarRow(const budget::Line& line, size_t index) : line_(line), index_(index) {}

  std::string Label() const override {
    if (line_.capacity == 0) {
      return std::string(line_.label);
    }
    return std::format("{} {}%", line_.label, budget::LinePercent(line_));
  }

  std::string Value() const override { return {}; }

  std::string Help() const override {
    const int highlighted = Highlighted();
    if (highlighted < 0) {
      return loc::locDetipFormat("budget.help.line", {line_.label, Thousands(line_.used), Thousands(line_.capacity), line_.unit});
    }
    return SectionText(line_.sections[static_cast<size_t>(highlighted)], line_);
  }

  bool Changeable() const override { return !line_.sections.empty(); }

  void Step(int direction) override {
    if (line_.sections.empty()) {
      return;
    }
    const int count = static_cast<int>(line_.sections.size());
    int& highlight = State().highlight[index_];
    highlight = (std::clamp(highlight, 0, count - 1) + direction + count) % count;
  }

  void Reset() override {}
  float LabelWidth() const override { return kBarLabelWidth; }
  std::string_view AcceptLabel() const override { return {}; }

  bool DrawsValue(Canvas& canvas, const ImVec2& min, const ImVec2& max, bool focused) override {
    const double scale = line_.capacity != 0 ? static_cast<double>(line_.capacity) : static_cast<double>(line_.used) * kUnboundedScale;
    std::vector<Canvas::BarSection> sections;
    sections.reserve(line_.sections.size());
    for (const budget::Section& section : line_.sections) {
      sections.push_back(Canvas::BarSection{scale > 0.0 ? static_cast<float>(section.points / scale) : 0.0f, section.colour});
    }
    const float mark = line_.capacity != 0 ? static_cast<float>(static_cast<double>(line_.refuseAt) / scale) : 0.0f;
    // The section under the pointer takes the highlight and gives the note.
    if (canvas.Hovered(min, max) && !line_.sections.empty()) {
      const float at = (canvas.Pointer().x - min.x) / (max.x - min.x);
      float start = 0.0f;
      for (size_t section = 0; section < sections.size(); ++section) {
        if (at >= start && at < start + sections[section].share) {
          State().highlight[index_] = static_cast<int>(section);
          State().note = line_.sections[section].name;
          State().noteAt = ImVec2(canvas.Pointer().x + 16.0f, canvas.Pointer().y + 18.0f);
          break;
        }
        start += sections[section].share;
      }
    }
    canvas.Bar(min, max, sections, focused ? Highlighted() : -1, mark);
    return true;
  }

 private:
  int Highlighted() const {
    if (line_.sections.empty()) {
      return -1;
    }
    return std::clamp(State().highlight[index_], 0, static_cast<int>(line_.sections.size()) - 1);
  }

  budget::Line line_;
  size_t index_;
};

// A count limit near its most, as a plain value ("23 of 80").
class LimitRow final : public Row {
 public:
  explicit LimitRow(const budget::CountLimit& limit) : limit_(limit) {}

  std::string Label() const override { return limit_.label; }
  std::string Value() const override { return loc::locDetipFormat("budget.value.limit", {std::to_string(limit_.used), std::to_string(limit_.limit)}); }
  std::string Help() const override { return loc::locDetipFormat("budget.help.limit", {limit_.label, std::to_string(limit_.used), std::to_string(limit_.limit)}); }
  bool Changeable() const override { return false; }
  void Step(int) override {}
  void Reset() override {}
  std::string_view AcceptLabel() const override { return {}; }

 private:
  budget::CountLimit limit_;
};

}  // namespace

void settingsBudgetPageRows(std::vector<std::unique_ptr<Row>>& rows) {
  if (!InGarden()) {
    rows.push_back(std::make_unique<NewGardensRow>());
    return;
  }
  rows.push_back(std::make_unique<TypeRow>());
  if (budget::TableUpdatedSinceSave()) {
    rows.push_back(std::make_unique<NoticeRow>());
  }
  for (const tags::DormantNotice& notice : tags::GardenDormant().Notices()) {
    rows.push_back(std::make_unique<DormantRow>(notice));
  }
  const budget::View& view = budget::BudgetView(kSections);
  for (size_t index = 0; index < view.lines.size() && index < kMostLines; ++index) {
    rows.push_back(std::make_unique<BarRow>(view.lines[index], index));
  }
  for (const budget::CountLimit& limit : view.limits) {
    rows.push_back(std::make_unique<LimitRow>(limit));
  }
}

std::vector<GameOption> settingsGameBudgetOptions() {
  GameOption type;
  type.label = std::string(kTypeOptionLabel);
  for (uint32_t index = 0; index < budget::kBudgetTypes; ++index) {
    type.choices.emplace_back(budget::TypeName(static_cast<budget::BudgetType>(index)));
  }
  type.max = static_cast<double>(budget::kBudgetTypes - 1);
  type.step = 1.0;
  type.get = [] { return static_cast<double>(budget::CurrentType()); };
  type.set = [](double value) { budget::SetCurrentType(static_cast<budget::BudgetType>(std::clamp(static_cast<int>(value), 0, static_cast<int>(budget::kBudgetTypes) - 1)), nullptr); };
  return {std::move(type)};
}

void settingsBudgetPageDrawBeside(Canvas& canvas) {
  PageState& state = State();
  if (!state.note.empty()) {
    canvas.Note(state.noteAt, state.note);
    state.note.clear();
  }
}

}  // namespace detip::native::settings
