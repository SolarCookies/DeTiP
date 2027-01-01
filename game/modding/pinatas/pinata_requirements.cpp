#include "game/modding/pinatas/pinata_requirements.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "game/modding/things/thing_names.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_tables.h"
#include "game/requirements/requirements_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::pinatas {

namespace {

using json = nlohmann::json;

enum class Role { kTest, kJoin, kNot, kOpen, kClose };

// The fields a step has, beside its kind.
enum Takes : uint32_t { kNothing = 0, kCount = 1, kTag = 2, kGroup = 4, kGarden = 8, kWhat = 16 };

// A kind of step: its name in the files, what it is in a program and what it takes. `entry` is the game's own entry of the
// test with the values its programs most often have, a json; where the step's own go is in FillEntry.
struct StepKind {
  std::string_view name;
  Role role;
  uint32_t takes;
  std::string_view entry;
};

constexpr std::array kStepKinds = {
    StepKind{"And", Role::kJoin, kNothing, R"({"test": "And"})"},
    StepKind{"Or", Role::kJoin, kNothing, R"({"test": "Or"})"},
    StepKind{"Not", Role::kNot, kNothing, R"({"test": "Not"})"},
    StepKind{"Open", Role::kOpen, kNothing, R"({"test": "BeginSection"})"},
    StepKind{"Close", Role::kClose, kNothing, R"({"test": "EndSection", "weightLimit": 0})"},
    StepKind{"Level", Role::kTest, kCount, R"({"test": "PlayerHasAttainedLevel"})"},
    StepKind{"LocalLevel", Role::kTest, kCount, R"({"test": "LocalPlayerHasAttainedLevel"})"},
    StepKind{"GardenHas", Role::kTest, kCount | kGroup, R"({"test": "GardenContainsTagGroup", "inForest": 0, "inPerimeter": 0, "inGarden": 1, "residency": 0, "state": 1, "maturity": 1, "value": 0, "level": 0, "size": 0, "altTaggroup": "", "owner": 0, "countType": 0, "accessoryTag": 1, "weight": 0})"},
    StepKind{"HasEaten", Role::kTest, kCount | kGroup, R"({"test": "AnimalCheckEvents", "maturity": 1, "state": 1, "eventId": 9, "thisVisit": 0, "value": 0, "level": 0, "size": 0, "variant": 0, "weight": 0})"},
    StepKind{"Surface", Role::kTest, kCount | kTag, R"({"test": "GardenSurfaceCoverSingle", "unoccupied": 0})"},
    StepKind{"SurfaceMix", Role::kTest, kCount | kTag, R"({"test": "GardenSurfaceCoverMultiple", "numberPatchesReq": 1, "minimumPatchSize": 1, "unoccupied": 0})"},
    StepKind{"SurfaceGroup", Role::kTest, kCount | kGroup, R"({"test": "GardenSurfaceCoverMultipleTagGroup", "numberPatchesReq": 1, "minimumPatchSize": 1, "unoccupied": 0})"},
    StepKind{"InGarden", Role::kTest, kGarden, R"({"test": "CurrentGardenIsOfType"})"},
    StepKind{"Wearing", Role::kTest, kTag, R"({"test": "AnimalHasAccessory"})"},
    StepKind{"OnlyFor", Role::kTest, kTag, R"({"test": "SelfIsOfTag"})"},
    StepKind{"Target", Role::kTest, kTag, R"({"test": "TargetIsOfType", "residency": 0, "myResidency": 0, "state": 0, "maturityMask": 1, "when": 0, "unknown28": 0, "maxEatenToday": 0, "variant": 0})"},
    StepKind{"TargetGroup", Role::kTest, kGroup, R"({"test": "TargetIsOfTagGroup", "residency": 0, "myResidency": 0, "state": 0, "maturityMask": 1, "when": 0, "variant": 0, "altTaggroup": "", "unknown48": 0, "maxEatenToday": 0})"},
    StepKind{"Room", Role::kTest, kNothing, R"({"test": "GardenHasEnoughSpace", "number": 10})"},
    StepKind{"Never", Role::kTest, kNothing, R"({"test": "DoesNotJustComeIn"})"},
    StepKind{"SpeciesCount", Role::kTest, kCount | kTag | kWhat, R"({"test": "PlayerHasStat", "weight": 0})"},
};
constexpr std::string_view kRawStep = "Raw";
constexpr int64_t kGrown = 4;  // the maturity of a grown pinata or a mature plant

struct Named {
  std::string_view name;
  int32_t value;
};
constexpr std::array kGardens = {Named{"Main", 1}, Named{"Pinarctic", 33}, Named{"DessertDesert", 34}};
// The auto stats a SpeciesCount can ask for (pinatascriptAutoPlayerStat_e).
constexpr std::array kCounts = {Named{"Seen", 1}, Named{"Visit", 2}, Named{"Resident", 3}, Named{"Romance", 5}};

template <typename List>
std::string NamesOf(const List& list) {
  std::string names;
  for (const Named& named : list) {
    names += std::format("{}{}", names.empty() ? "" : ", ", named.name);
  }
  return names;
}

template <typename List>
const Named* FindNamed(const List& list, std::string_view name) {
  const auto found = std::ranges::find(list, name, &Named::name);
  return found != list.end() ? &*found : nullptr;
}

std::string TextOf(const json& step, const char* key) {
  const auto found = step.find(key);
  return found != step.end() && found->is_string() ? found->get<std::string>() : std::string();
}

const StepKind* KindOf(const json& step) {
  const std::string name = step.is_object() ? TextOf(step, "step") : std::string();
  const auto found = std::ranges::find(kStepKinds, name, &StepKind::name);
  return found != kStepKinds.end() ? &*found : nullptr;
}

// What a step alone lacks, empty for nothing.
std::string StepProblem(const json& step) {
  const StepKind* const kind = KindOf(step);
  if (kind == nullptr) {
    const std::string name = step.is_object() ? TextOf(step, "step") : std::string();
    return name == kRawStep ? "is a Raw step, which a pinata can't have yet" : std::format("is no kind of step: \"{}\"", name);
  }
  if ((kind->takes & kCount) != 0) {
    const auto count = step.find("count");
    if (count == step.end() || !count->is_number_integer() || count->get<int64_t>() < 0 || count->get<int64_t>() > INT32_MAX) {
      return "has no count, a whole number";
    }
  }
  if ((kind->takes & kTag) != 0 && TextOf(step, "tag").empty()) {
    return "names no tag";
  }
  if ((kind->takes & kGroup) != 0 && TextOf(step, "group").empty()) {
    return "names no tag group";
  }
  if ((kind->takes & kGarden) != 0 && FindNamed(kGardens, TextOf(step, "garden")) == nullptr) {
    return std::format("has no garden: one of {}", NamesOf(kGardens));
  }
  if ((kind->takes & kWhat) != 0 && FindNamed(kCounts, TextOf(step, "what")) == nullptr) {
    return std::format("doesn't say what it counts: one of {}", NamesOf(kCounts));
  }
  return {};
}

json Program(json entries) {
  return {{"entries", std::move(entries)}};
}

json EntryOf(std::string_view text) {
  return json::parse(text);
}

const StepKind& KindNamed(std::string_view name) {
  return *std::ranges::find(kStepKinds, name, &StepKind::name);
}

// The tag a species' count is about, and which count it is, when a stat is one of `species`' own.
std::optional<uint32_t> AutoStatOf(int64_t stat, int32_t species) {
  const int32_t animals = support::supportPinataTagClassify(species);
  for (uint32_t autoStat = 0; autoStat < pinatascript::kPinataScriptAutoStatCount; ++autoStat) {
    const int32_t tagClass = pinatascript::pinatascriptPlayerStatTableAutoClass(autoStat);
    if ((tagClass == animals || tagClass == support::kTagClassNone) && pinatascript::pinatascriptPlayerStatInstGetAutoStat(autoStat, species) == static_cast<uint64_t>(stat)) {
      return autoStat;
    }
  }
  return std::nullopt;
}

// The step's own values put into the game's entry of its test. False with *why for a name of nothing.
bool FillEntry(const json& step, const StepKind& kind, json& entry, std::string* why) {
  const int64_t count = step.value("count", int64_t{0});
  int32_t tag = tags::kNoTag;
  std::string group;
  if ((kind.takes & kTag) != 0) {
    tag = things::TagNamed(TextOf(step, "tag"));
    if (tag == tags::kNoTag) {
      *why = std::format("names the tag \"{}\", which isn't there", TextOf(step, "tag"));
      return false;
    }
  }
  if ((kind.takes & kGroup) != 0) {
    group = things::TagGroupNamed(TextOf(step, "group"));
    if (group.empty()) {
      *why = std::format("names the tag group \"{}\", which isn't there", TextOf(step, "group"));
      return false;
    }
  }
  const std::string_view name = kind.name;
  if (name == "Level" || name == "LocalLevel") {
    entry["level"] = count;
  } else if (name == "GardenHas") {
    entry["number"] = count;
    entry["taggroup"] = group;
    if (const auto grown = step.find("grown"); grown != step.end() && *grown == true) {
      entry["maturity"] = kGrown;
    }
  } else if (name == "HasEaten") {
    entry["number"] = count;
    entry["taggroup"] = group;
  } else if (name == "Surface" || name == "SurfaceMix") {
    entry["area"] = count;
    entry["tag"] = tag;
  } else if (name == "SurfaceGroup") {
    entry["area"] = count;
    entry["surfaceTagGroup"] = group;
  } else if (name == "InGarden") {
    entry["id"] = FindNamed(kGardens, TextOf(step, "garden"))->value;
  } else if (name == "Wearing" || name == "OnlyFor" || name == "Target") {
    entry["tag"] = tag;
  } else if (name == "TargetGroup") {
    entry["taggroup"] = group;
  } else if (name == "SpeciesCount") {
    entry["stat"] = pinatascript::pinatascriptPlayerStatInstGetAutoStat(static_cast<uint32_t>(FindNamed(kCounts, TextOf(step, "what"))->value), tag);
    entry["count"] = count;
  }
  return true;
}

}  // namespace

const std::vector<std::string>& RequirementNames() {
  static const std::vector<std::string> names = {"Appear", "Visit", "Eat", "Romance", "Home", "Resident", "Drink", "Initial", "PestEat", "Produce", "Evolve", "Mature", "SpecialAbility", "Variant1", "Variant2", "Variant3", "RomanceHybrid", "TrickPrimary", "TrickSecondary", "AutoTrap", "LikesFood", "LovesFood", "DislikesFood", "HatesFood", "Bait", "Unblock"};
  return names;
}

int32_t RequirementNamed(std::string_view name) {
  const auto found = std::ranges::find(RequirementNames(), name);
  return found != RequirementNames().end() ? static_cast<int32_t>(found - RequirementNames().begin()) : -1;
}

std::vector<std::string> StepProblems(const json& steps) {
  if (!steps.is_array() || steps.empty()) {
    return {"has no steps"};
  }
  std::vector<std::string> problems;
  std::vector<size_t> open;  // the brackets not closed yet
  bool wanted = true;        // a test, a Not or a bracket comes next, not a join
  const auto problem = [&problems](size_t index, std::string_view what) { problems.push_back(std::format("step {} {}", index + 1, what)); };
  for (size_t i = 0; i < steps.size(); ++i) {
    if (const std::string lacking = StepProblem(steps[i]); !lacking.empty()) {
      problem(i, lacking);
    }
    const StepKind* const kind = KindOf(steps[i]);
    const Role role = kind != nullptr ? kind->role : Role::kTest;
    const bool begins = role == Role::kTest || role == Role::kNot || role == Role::kOpen;
    if (begins && !wanted) {
      problem(i, "has no And or Or before it");
    }
    switch (role) {
      case Role::kTest:
        wanted = false;
        break;
      case Role::kNot:
        wanted = true;
        break;
      case Role::kOpen:
        open.push_back(i);
        wanted = true;
        break;
      case Role::kJoin:
        if (wanted) {
          problem(i, "has no step before it to join");
        }
        wanted = true;
        break;
      case Role::kClose:
        if (open.empty()) {
          problem(i, "closes a bracket that was never opened");
        } else {
          open.pop_back();
        }
        if (wanted) {
          problem(i, "closes a bracket with nothing to test before it");
        }
        wanted = false;
        break;
    }
  }
  for (const size_t index : open) {
    problem(index, "opens a bracket that isn't closed");
  }
  if (wanted && open.empty()) {
    problem(steps.size() - 1, "has no step after it");
  }
  return problems;
}

std::optional<json> ProgramOfSteps(const json& steps, std::string* why) {
  json entries = json::array({EntryOf(KindNamed("Open").entry)});
  for (size_t i = 0; i < steps.size(); ++i) {
    const StepKind& kind = *KindOf(steps[i]);
    json entry = EntryOf(kind.entry);
    if (!FillEntry(steps[i], kind, entry, why)) {
      *why = std::format("step {} {}", i + 1, *why);
      return std::nullopt;
    }
    entries.push_back(std::move(entry));
  }
  entries.push_back(EntryOf(KindNamed("Close").entry));
  return Program(std::move(entries));
}

std::optional<json> ProgramOfFoods(const json& names, std::string* why) {
  json steps = json::array();
  for (const json& name : names) {
    const std::string food = name.get<std::string>();
    if (!steps.empty()) {
      steps.push_back({{"step", "Or"}});
    }
    if (things::TagNamed(food) != tags::kNoTag) {
      steps.push_back({{"step", "Target"}, {"tag", food}});
    } else if (!things::TagGroupNamed(food).empty()) {
      steps.push_back({{"step", "TargetGroup"}, {"group", food}});
    } else {
      *why = std::format("\"{}\" is no tag and no tag group", food);
      return std::nullopt;
    }
  }
  return ProgramOfSteps(steps, why);
}

void AskAbout(const Species& species, json& program) {
  for (json& entry : program["entries"]) {
    const std::string test = TextOf(entry, "test");
    if ((test == "SelfIsOfTag" || test == "PlayerHasEvent") && entry["tag"] == species.base) {
      entry["tag"] = species.tag;
    } else if (test == "PlayerHasStat") {
      if (const std::optional<uint32_t> autoStat = AutoStatOf(entry["stat"].get<int64_t>(), species.base)) {
        entry["stat"] = pinatascript::pinatascriptPlayerStatInstGetAutoStat(*autoStat, species.tag);
      }
    } else if (test == "GardenContainsTagGroup" && entry["taggroup"] == species.baseGroup) {
      entry["taggroup"] = species.group;
    } else if (test == "GardenContainsTagGroup" && !species.homeGroup.empty() && entry["taggroup"] == species.baseHomeGroup) {
      entry["taggroup"] = species.homeGroup;
    } else if (test == "TargetIsOfType" && species.home != 0 && entry["tag"] == species.baseHome) {
      entry["tag"] = species.home;
    }
  }
}

}  // namespace detip::native::modding::pinatas
