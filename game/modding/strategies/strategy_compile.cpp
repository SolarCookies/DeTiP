#include "game/modding/strategies/strategy_compile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/authored/authored_model.h"
#include "fabric/content/localisation.h"
#include "game/modding/modding_species.h"
#include "game/modding/strategies/strategy_actions.h"
#include "game/modding/strategies/strategy_effects.h"
#include "game/modding/strategies/strategy_names.h"
#include "game/modding/things/thing_names.h"
#include "game/pinataactor/pinataactor_body_flag_names.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::strategies {

namespace {

using namespace entity::custom;
using json = nlohmann::json;
using Names = std::span<const std::string_view>;

constexpr int64_t kFormat = 1;
constexpr int32_t kAnimalClass = 0;
constexpr int32_t kHelperClass = 2;
constexpr double kMostWeight = 10000.0;
constexpr double kMostSeconds = kMaxProgramSeconds;
constexpr double kMostRadius = 10000.0;
constexpr double kMostNumber = 1000000.0;
constexpr double kLeastScale = 0.01;
constexpr double kMostScale = 20.0;
constexpr int kDeepestCondition = 8;
constexpr size_t kMostText = 300;
constexpr float kSaySeconds = 5.0f;  // how long a bubble stays without a time of its own
constexpr size_t kMostTags = 16;
constexpr size_t kSpeciesNamed = 3;  // how many species without an action are named one by one
constexpr size_t kMostSpeciesNamed = 12;  // how many that cannot do a step at all are named in a row
constexpr std::string_view kEverySpecies = "*";
constexpr std::string_view kGamePrefix = "tip:";
constexpr std::string_view kEnd = "end";
constexpr std::string_view kNext = "next";
constexpr std::string_view kFeet = "feet";    // the "joint" of an effect where the pinata stands
constexpr std::string_view kTheTarget = "target";  // the "food" of a meal
constexpr std::string_view kAnyFood = "any";

struct GroupName {
  std::string_view name;
  Group group;
};
constexpr std::array kGroups = {GroupName{"Main", entity::kStrategyTableMain}, GroupName{"Recreation", entity::kStrategyTableRecreation}, GroupName{"PointToPoint", entity::kStrategyTablePointToPoint}, GroupName{"Play", entity::kStrategyTablePlay}};

// The reads of a condition that answer with a number, and what the number can be.
struct NumberRead {
  std::string_view name;
  ConditionKind kind;
  double least;
  double most;
};
constexpr std::array kNumberReads = {NumberRead{"hour", ConditionKind::kHour, 0.0, 24.0}, NumberRead{"happiness", ConditionKind::kHappiness, -13.0, 13.0}, NumberRead{"target_distance", ConditionKind::kTargetDistance, 0.0, kMostRadius}};
constexpr std::string_view kTargetExists = "target_exists";

// The steps by the name in "do", and the fields each has besides those every step has.
struct StepForm {
  std::string_view name;
  StepKind kind;
  std::array<std::string_view, 5> fields;
};
constexpr std::array kStepForms = {
    StepForm{"find", StepKind::kFind, {"tags", "class", "radius"}},
    StepForm{"walk", StepKind::kWalk, {}},
    StepForm{"face", StepKind::kFace, {}},
    StepForm{"play", StepKind::kPlay, {"action", "seconds", "min", "max"}},
    StepForm{"wait", StepKind::kWait, {"seconds", "min", "max"}},
    StepForm{"stand", StepKind::kStand, {}},
    StepForm{"branch", StepKind::kBranch, {"if"}},
    StepForm{"chance", StepKind::kBranch, {"of"}},
    StepForm{"set", StepKind::kSet, {"variable", "to"}},
    StepForm{"add", StepKind::kAdd, {"variable", "by"}},
    StepForm{"eat", StepKind::kEat, {"food"}},
    StepForm{"follow", StepKind::kFollow, {"seconds", "min", "max"}},
    StepForm{"fly", StepKind::kFly, {}},
    StepForm{"fly_about", StepKind::kFlyAbout, {"seconds", "min", "max"}},
    StepForm{"land", StepKind::kLand, {}},
    StepForm{"effect", StepKind::kEffect, {"effect", "joint", "scale", "seconds"}},
    StepForm{"sound", StepKind::kSound, {"sound", "volume", "seconds"}},
    StepForm{"say", StepKind::kSay, {"text", "seconds"}},
};
constexpr std::array<std::string_view, 5> kStepFields = {"do", "name", "then", "fail", "time_limit"};

const json& FieldOf(const json& object, std::string_view name) {
  static const json none;
  const auto found = object.is_object() ? object.find(name) : object.end();
  return object.is_object() && found != object.end() ? *found : none;
}

std::string TextOf(const json& object, std::string_view name) {
  const json& value = FieldOf(object, name);
  return value.is_string() ? value.get<std::string>() : std::string();
}

template <typename Range>
std::string Joined(const Range& names) {
  std::string joined;
  for (const auto& name : names) {
    if (!name.empty()) {
      joined += joined.empty() ? "" : ", ";
      joined += name;
    }
  }
  return joined.empty() ? "nothing" : joined;
}

std::string_view WithoutGamePrefix(std::string_view name) {
  return name.starts_with(kGamePrefix) ? name.substr(kGamePrefix.size()) : name;
}

// A species of animals or helpers by its name, kNoTag for none.
int32_t PinataNamed(const std::string& name) {
  if (const int32_t species = SpeciesTagOf(WithoutGamePrefix(name)); species != tags::kNoTag) {
    return species;
  }
  const int32_t tag = things::TagNamed(name);
  return tag != tags::kNoTag && tags::Info(tag).tagClass == kHelperClass ? tag : tags::kNoTag;
}

// Every tag's name for the "did you mean", the game's and the mods'.
const std::vector<std::string>& AllTagNames() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> made;
    for (int32_t tag = tags::kNullTag + 1; tag < tags::End(); ++tag) {
      if (tags::IsTag(tag)) {
        made.push_back(tag < tags::kBaseEnd ? support::supportPinataTagName(tag) : tags::Info(tag).key);
      }
    }
    return made;
  }();
  return names;
}

class Compiler {
 public:
  Compiler(std::string_view text, Knowledge knowledge) : file_(json::parse(text, nullptr, false)), known_(knowledge == Knowledge::kEverything) {}

  Compiled Take() {
    ReadHead();
    ReadChoosing();
    ReadVariables();
    ReadSteps();
    ReadInterrupts();
    LandWhenTold();
    if (out_.problems.empty()) {
      out_.problems = Check(program_);
    }
    if (known_ && out_.problems.empty()) {
      Doubt();
    }
    return std::move(out_);
  }

 private:
  template <typename... A>
  void Problem(std::format_string<A...> format, A&&... args) {
    out_.problems.push_back(std::format(format, std::forward<A>(args)...));
  }
  template <typename... A>
  void Doubtful(std::format_string<A...> format, A&&... args) {
    if (known_) {
      out_.doubts.push_back(std::format(format, std::forward<A>(args)...));
    }
  }

  // Fields.

  void OnlyFields(const json& object, std::initializer_list<Names> allowed, const std::string& where) {
    for (const auto& [name, value] : object.items()) {
      const bool is = std::ranges::any_of(allowed, [&name](Names names) { return std::ranges::find(names, name) != names.end(); });
      if (!is) {
        std::vector<std::string_view> all;
        for (const Names names : allowed) {
          all.insert(all.end(), names.begin(), names.end());
        }
        Problem("{}: \"{}\" is no field of it. It has: {}", where, name, Joined(all));
      }
    }
  }

  // The number of a field, none when it is left out or is said to be wrong.
  std::optional<float> Number(const json& object, std::string_view name, double least, double most, const std::string& where) {
    const json& value = FieldOf(object, name);
    if (value.is_null()) {
      return std::nullopt;
    }
    if (!value.is_number() || value.get<double>() < least || value.get<double>() > most) {
      Problem("{}: \"{}\" is {}, not a number from {} to {}", where, name, value.dump(), least, most);
      return std::nullopt;
    }
    return value.get<float>();
  }

  // A field that has to name one of `names`; -1 when it does not, with the problem said.
  int32_t OneOf(const json& object, std::string_view field, std::span<const std::string> names, std::string_view what, const std::string& where) {
    const json& value = FieldOf(object, field);
    if (!value.is_string()) {
      Problem("{}: \"{}\" does not name {}", where, field, what);
      return -1;
    }
    const std::string& name = value.get_ref<const std::string&>();
    const int32_t place = PlaceOf(name, names);
    if (place < 0) {
      Problem("{}: \"{}\" is not {}{}", where, name, what, things::DidYouMean(name, names));
    }
    return place;
  }

  // What the asset is, and what it is like.
  void ReadHead() {
    if (FieldOf(file_, "format") != json(kFormat)) {
      Problem("its format is {}: this version of the game reads format {}", FieldOf(file_, "format").dump(), kFormat);
    }
    if (const json& version = FieldOf(file_, "version"); version.is_number_integer()) {
      program_.version = version.get<int32_t>();
    }
    const std::string like = TextOf(file_, "like");
    program_.like = StrategyNamed(like);
    if (program_.like == 0) {
      Problem("like \"{}\" is no strategy of the game{}", like, things::DidYouMean(like, StrategyNames()));
    }
    program_.blockTime = Number(file_, "block_time", 0.0, kMostSeconds, "its times").value_or(0.0f);
    program_.cooldown = Number(file_, "cooldown", 0.0, kMostSeconds, "its times").value_or(0.0f);
    program_.interruptedCooldown = Number(file_, "interrupted_cooldown", 0.0, kMostSeconds, "its times").value_or(0.0f);
    program_.timeLimit = Number(file_, "time_limit", 1.0, kMostSeconds, "its times").value_or(program_.timeLimit);
    ReadFlags("required", program_.required);
    ReadFlags("forbidden", program_.forbidden);
  }

  void ReadFlags(std::string_view field, std::vector<uint32_t>& flags) {
    for (const json& name : FieldOf(file_, field)) {
      const std::string text = name.is_string() ? name.get<std::string>() : name.dump();
      if (const std::optional<uint32_t> flag = FlagNamed(text)) {
        flags.push_back(*flag);
      } else {
        Problem("{}: \"{}\" is no flag of a pinata's body{}", field, text, things::DidYouMean(text, FlagNames()));
      }
    }
  }

  static const std::vector<std::string>& FlagNames() {
    static const std::vector<std::string> names = [] {
      std::vector<std::string> made;
      for (uint32_t flag = 0; flag < entity::kStrategyFlagCount; ++flag) {
        made.emplace_back(pinataactor::BodyFlagName(flag));
      }
      return made;
    }();
    return names;
  }

  static std::optional<uint32_t> FlagNamed(std::string_view name) {
    const int32_t place = name.empty() ? -1 : PlaceOf(name, FlagNames());
    return place >= 0 ? std::optional(static_cast<uint32_t>(place)) : std::nullopt;
  }

  // Who draws it, and how often.
  void ReadChoosing() {
    const std::string name = TextOf(file_, "group");
    const auto group = std::ranges::find(kGroups, name, &GroupName::name);
    if (group != kGroups.end()) {
      program_.group = group->group;
    } else {
      Problem("group \"{}\" is none: Main, Recreation, PointToPoint or Play", name);
    }
    if (const json& allowed = FieldOf(file_, "allowed"); allowed.is_array() && !allowed.empty()) {
      program_.forAnimals = std::ranges::find(allowed, json("animals")) != allowed.end();
      program_.forHelpers = std::ranges::find(allowed, json("helpers")) != allowed.end();
      for (const json& who : allowed) {
        if (who != json("animals") && who != json("helpers")) {
          Problem("allowed {} is nobody: animals or helpers", who.dump());
        }
      }
    }
    ReadWeights();
  }

  void ReadWeights() {
    const json& weights = FieldOf(file_, "weights");
    if (!weights.is_null() && !weights.is_object()) {
      Problem("weights is not an object of species and numbers");
      return;
    }
    for (const auto& [name, value] : weights.items()) {
      const uint16_t weight = static_cast<uint16_t>(Number(weights, name, 0.0, kMostWeight, "weights").value_or(0.0f));
      if (name == kEverySpecies) {
        program_.defaultWeight = weight;
      } else if (const int32_t species = PinataNamed(name); species == tags::kNoTag) {
        Doubtful("weights: there is no species \"{}\"{}", name, things::DidYouMean(name, SpeciesNames()));
      } else if (!IsAllowed(species)) {
        Doubtful("weights: \"{}\" is {}, and those are not in \"allowed\"", name, tags::Info(species).tagClass == kHelperClass ? "a helper" : "an animal");
      } else {
        program_.weights.emplace_back(species, weight);
      }
    }
  }

  static const std::vector<std::string>& SpeciesNames() {
    static const std::vector<std::string> names = [] {
      std::vector<std::string> made;
      for (const int32_t tag : tags::ClassTags(kAnimalClass)) {
        made.push_back(NameOfSpecies(tag));
      }
      return made;
    }();
    return names;
  }

  static std::string NameOfSpecies(int32_t tag) {
    return tags::Info(tag).tagClass == kAnimalClass ? SpeciesRowOf(tag) : support::supportPinataTagName(tag);
  }

  bool IsAllowed(int32_t species) const {
    return tags::Info(species).tagClass == kHelperClass ? program_.forHelpers : program_.forAnimals;
  }

  void ReadVariables() {
    const json& variables = FieldOf(file_, "variables");
    if (!variables.is_null() && !variables.is_object()) {
      Problem("variables is not an object of names and numbers");
      return;
    }
    for (const auto& [name, value] : variables.items()) {
      if (IsRead(name)) {
        Problem("variables: \"{}\" is the name of something a condition reads already", name);
      }
      variables_.push_back(name);
      program_.variables.push_back({.name = name, .value = VariableValue(value, std::format("variables \"{}\"", name))});
    }
  }

  static bool IsRead(std::string_view name) {
    return name == kTargetExists || std::ranges::find(kNumberReads, name, &NumberRead::name) != kNumberReads.end() || FlagNamed(name);
  }

  // A variable holds a number; yes and no are 1 and 0.
  float VariableValue(const json& value, const std::string& where) {
    if (value.is_boolean()) {
      return value.get<bool>() ? 1.0f : 0.0f;
    }
    if (!value.is_number() || std::abs(value.get<double>()) > kMostNumber) {
      Problem("{}: {} is neither a number, true nor false", where, value.dump());
      return 0.0f;
    }
    return value.get<float>();
  }

  uint32_t VariableIn(const json& step, const std::string& where) {
    return static_cast<uint32_t>(std::max(OneOf(step, "variable", variables_, "one of the strategy's variables", where), 0));
  }

  // Conditions.

  Condition ReadCondition(const json& given, const std::string& where, int depth = 0) {
    static constexpr std::array<std::string_view, 1> kAll = {"all"}, kAny = {"any"}, kNot = {"not"}, kChance = {"chance"};
    static constexpr std::array<std::string_view, 4> kRead = {"read", "is", "min", "max"};
    if (!given.is_object() || depth > kDeepestCondition) {
      Problem("{}: {} is no condition: an object with \"read\", \"chance\", \"all\", \"any\" or \"not\"", where, given.dump());
      return {};
    }
    if (given.contains("all")) {
      OnlyFields(given, {kAll}, where);
      return ReadParts(given["all"], ConditionKind::kAll, where, depth);
    }
    if (given.contains("any")) {
      OnlyFields(given, {kAny}, where);
      return ReadParts(given["any"], ConditionKind::kAny, where, depth);
    }
    if (given.contains("not")) {
      OnlyFields(given, {kNot}, where);
      return {.kind = ConditionKind::kNot, .parts = {ReadCondition(given["not"], where, depth + 1)}};
    }
    if (given.contains("chance")) {
      OnlyFields(given, {kChance}, where);
      return {.kind = ConditionKind::kChance, .most = Number(given, "chance", 0.0, 1.0, where).value_or(0.0f)};
    }
    OnlyFields(given, {kRead}, where);
    return ReadRead(given, where);
  }

  Condition ReadParts(const json& parts, ConditionKind kind, const std::string& where, int depth) {
    if (!parts.is_array() || parts.empty()) {
      Problem("{}: \"{}\" is not a list of conditions", where, kind == ConditionKind::kAll ? "all" : "any");
      return {};
    }
    Condition condition{.kind = kind};
    std::ranges::transform(parts, std::back_inserter(condition.parts), [&](const json& part) { return ReadCondition(part, where, depth + 1); });
    return condition;
  }

  Condition ReadRead(const json& given, const std::string& where) {
    const std::string name = TextOf(given, "read");
    if (const auto read = std::ranges::find(kNumberReads, name, &NumberRead::name); read != kNumberReads.end()) {
      return ReadRange(given, {.kind = read->kind}, read->least, read->most, where);
    }
    if (const auto variable = std::ranges::find(variables_, name); variable != variables_.end()) {
      const Condition condition{.kind = ConditionKind::kVariable, .index = static_cast<uint32_t>(variable - variables_.begin())};
      return ReadRange(given, condition, -kMostNumber, kMostNumber, where);
    }
    const std::optional<uint32_t> flag = FlagNamed(name);
    if (!flag && name != kTargetExists) {
      std::vector<std::string> names = FlagNames();
      std::ranges::transform(kNumberReads, std::back_inserter(names), [](const NumberRead& read) { return std::string(read.name); });
      names.emplace_back(kTargetExists);
      names.insert(names.end(), variables_.begin(), variables_.end());
      Problem("{}: \"{}\" is nothing a condition can read{}", where, name, things::DidYouMean(name, names));
      return {};
    }
    const json& wanted = FieldOf(given, "is");
    if (given.contains("min") || given.contains("max") || (!wanted.is_null() && !wanted.is_boolean())) {
      Problem("{}: \"{}\" is true or false, so it is asked with \"is\"", where, name);
    }
    return {.kind = flag ? ConditionKind::kBodyFlag : ConditionKind::kHasTarget, .index = flag.value_or(0), .wanted = !wanted.is_boolean() || wanted.get<bool>()};
  }

  Condition ReadRange(const json& given, Condition condition, double least, double most, const std::string& where) {
    if (const json& is = FieldOf(given, "is"); !is.is_null()) {
      condition.least = condition.most = VariableValue(is, where);
      return condition;
    }
    if (!given.contains("min") && !given.contains("max")) {
      Problem("{}: \"{}\" is a number, so it is asked with \"min\", \"max\" or \"is\"", where, TextOf(given, "read"));
    }
    condition.least = Number(given, "min", least, most, where).value_or(condition.kind == ConditionKind::kHour ? 0.0f : condition.least);
    condition.most = Number(given, "max", least, most, where).value_or(condition.kind == ConditionKind::kHour ? 24.0f : condition.most);
    return condition;
  }

  // Steps. All of them are named before any is read, as one may lead to a later one.
  void ReadSteps() {
    if (const json& when = FieldOf(file_, "when"); !when.is_null()) {
      program_.when = ReadCondition(when, "when");
    }
    std::vector<std::pair<const json*, const StepForm*>> given;
    if (const json& find = FieldOf(file_, "find"); !find.is_null()) {
      given.emplace_back(&find, &kStepForms.front());
      program_.steps.push_back({.name = {}, .label = "find"});
    }
    const json& steps = FieldOf(file_, "steps");
    if (!steps.is_array()) {
      Problem("steps is not a list");
      return;
    }
    for (size_t i = 0; i < steps.size(); ++i) {
      const std::string name = TextOf(steps[i], "name");
      const std::string textPlace = fabric::content::FieldKey(fabric::content::ElementKey("steps", i), "text");
      const std::string what = TextOf(steps[i], "do");
      const std::string label = name.empty() ? std::format("step {} ({})", i + 1, what) : std::format("step {} \"{}\"", i + 1, name);
      if (name == kEnd || name == kNext) {
        Problem("{}: \"end\" and \"next\" are not names for a step", label);
      } else if (!name.empty() && PlaceOf(name, names_) >= 0) {
        Problem("{}: there is a step of that name already", label);
      }
      if (!name.empty()) {
        names_.push_back(name);
      }
      program_.steps.push_back({.name = name, .label = label, .textPlace = textPlace});
      given.emplace_back(&steps[i], FormOf(steps[i], label));
    }
    for (size_t i = 0; i < given.size(); ++i) {
      if (const auto& [step, form] = given[i]; form != nullptr) {
        ReadStep(*step, *form, program_.steps[i]);
      }
    }
  }

  const StepForm* FormOf(const json& step, const std::string& label) {
    const std::string what = TextOf(step, "do");
    const auto form = std::ranges::find(kStepForms, what, &StepForm::name);
    if (form != kStepForms.end()) {
      return &*form;
    }
    std::vector<std::string_view> names;
    std::ranges::transform(kStepForms, std::back_inserter(names), &StepForm::name);
    Problem("{}: \"do\" is \"{}\", which is no step. There are: {}", label, what, Joined(names));
    return nullptr;
  }

  void ReadStep(const json& given, const StepForm& form, Step& step) {
    OnlyFields(given, {kStepFields, form.fields}, step.label);
    step.kind = form.kind;
    step.then = LeadsTo(given, "then", kStepNext, step.label);
    step.fail = LeadsTo(given, "fail", kStepEnd, step.label);
    step.timeLimit = Number(given, "time_limit", 0.1, kMostSeconds, step.label).value_or(0.0f);
    switch (form.kind) {
      case StepKind::kFind:
        ReadFind(given, step);
        break;
      case StepKind::kPlay:
        ReadTimes(given, step);
        if (const int32_t action = OneOf(given, "action", ActionNames(), "an action a pinata can play", step.label); action >= 0) {
          step.action = ActionNames()[action];
        }
        break;
      case StepKind::kWait:
      case StepKind::kFollow:
      case StepKind::kFlyAbout:
        ReadTimes(given, step);
        break;
      case StepKind::kEat:
        ReadFood(given, step);
        break;
      case StepKind::kEffect:
        ReadTimes(given, step);
        ReadEffect(given, step);
        break;
      case StepKind::kSound:
        ReadTimes(given, step);
        ReadSound(given, step);
        break;
      case StepKind::kSay:
        ReadTimes(given, step);
        ReadWords(given, step);
        break;
      case StepKind::kBranch:
        if (form.name == "chance") {
          step.condition = {.kind = ConditionKind::kChance, .most = Number(given, "of", 0.0, 1.0, step.label).value_or(0.0f)};
        } else {
          step.condition = ReadCondition(FieldOf(given, "if"), step.label);
        }
        break;
      case StepKind::kSet:
        step.variable = VariableIn(given, step.label);
        step.amount = VariableValue(FieldOf(given, "to"), step.label);
        break;
      case StepKind::kAdd:
        step.variable = VariableIn(given, step.label);
        step.amount = VariableValue(FieldOf(given, "by"), step.label);
        break;
      case StepKind::kWalk:
      case StepKind::kFace:
      case StepKind::kStand:
      case StepKind::kFly:
      case StepKind::kLand:
        break;
    }
  }

  // The step a field names, `otherwise` when it is left out.
  int32_t LeadsTo(const json& given, std::string_view field, int32_t otherwise, const std::string& where) {
    const json& value = FieldOf(given, field);
    if (value.is_null()) {
      return otherwise;
    }
    if (value == json(kEnd)) {
      return kStepEnd;
    }
    if (value == json(kNext)) {
      return kStepNext;
    }
    return StepIn(given, field, where);
  }

  // The place of the step a field names. The names are fewer than the steps, so the place is looked up in the program.
  int32_t StepIn(const json& given, std::string_view field, const std::string& where) {
    const int32_t name = OneOf(given, field, names_, "the name of a step", where);
    return name < 0 ? kStepEnd : static_cast<int32_t>(std::ranges::find(program_.steps, names_[name], &Step::name) - program_.steps.begin());
  }

  void ReadTimes(const json& given, Step& step) {
    if (const std::optional<float> seconds = Number(given, "seconds", 0.0, kMostSeconds, step.label)) {
      step.timeMin = step.timeMax = *seconds;
      return;
    }
    const std::optional<float> least = Number(given, "min", 0.0, kMostSeconds, step.label);
    const std::optional<float> most = Number(given, "max", 0.0, kMostSeconds, step.label);
    step.timeMin = least.value_or(0.0f);
    step.timeMax = most.value_or(step.timeMin);
  }

  void ReadFood(const json& given, Step& step) {
    const json& food = FieldOf(given, "food");
    step.anyFood = food == json(kAnyFood);
    if (!food.is_null() && !step.anyFood && food != json(kTheTarget)) {
      Problem("{}: \"food\" is {}: target, or any for the closest food it accepts", step.label, food.dump());
    }
  }

  void ReadEffect(const json& given, Step& step) {
    const std::string name = TextOf(given, "effect");
    step.asset = EffectNamed(name);
    if (step.asset.empty()) {
      Problem("{}: \"effect\" \"{}\" is no particle effect of the game{}", step.label, name, things::DidYouMean(things::Lowered(name), EffectNames()));
    } else {
      step.endless = IsEndlessEffect(step.asset);
    }
    step.scale = Number(given, "scale", kLeastScale, kMostScale, step.label).value_or(1.0f);
    const json& joint = FieldOf(given, "joint");
    if (joint.is_null() || joint == json(kFeet)) {
      return;
    }
    if (const assets::authored::JointRole* const role = joint.is_string() ? assets::authored::FindJointRole(joint.get_ref<const std::string&>()) : nullptr) {
      step.joint = role->place;
      return;
    }
    std::vector<std::string_view> names = {kFeet};
    std::ranges::transform(assets::authored::JointRoles(), std::back_inserter(names), &assets::authored::JointRole::name);
    Problem("{}: \"joint\" {} is no place on a pinata. There are: {}", step.label, joint.dump(), Joined(names));
  }

  void ReadSound(const json& given, Step& step) {
    const std::string name = TextOf(given, "sound");
    if (const Cue* const cue = CueNamed(name)) {
      step.asset = cue->name;
      step.endless = cue->endless;
    } else {
      Problem("{}: \"sound\" \"{}\" is no sound of the game{}", step.label, name, things::DidYouMean(name, CueNames()));
    }
    step.scale = Number(given, "volume", kLeastScale, 1.0, step.label).value_or(1.0f);
  }

  // The words of a bubble are html as the game's own speech is, with its icons in square brackets ("[A]").
  void ReadWords(const json& given, Step& step) {
    step.text = TextOf(given, "text");
    if (step.text.size() > kMostText) {
      Problem("{}: its text is longer than {} letters", step.label, kMostText);
    }
    if (!IsPaired(step.text, '<', '>') || !IsPaired(step.text, '[', ']')) {
      Problem("{}: its text opens a < or a [ that it does not close", step.label);
    }
    if (FieldOf(given, "seconds").is_null()) {
      step.timeMin = step.timeMax = kSaySeconds;
    }
    step.endless = step.timeMax <= 0.0f;
  }

  static bool IsPaired(std::string_view text, char open, char close) {
    bool opened = false;
    for (const char letter : text) {
      if (letter == (opened ? open : close)) {
        return false;
      }
      opened = letter == open || (opened && letter != close);
    }
    return !opened;
  }

  void ReadFind(const json& given, Step& step) {
    step.radius = Number(given, "radius", 0.0, kMostRadius, step.label).value_or(0.0f);
    if (given.contains("class")) {
      step.tagClass = OneOf(given, "class", TagClassNames(), "a tag class", step.label);
    }
    const json& names = FieldOf(given, "tags");
    if (names.is_null()) {
      return;
    }
    if (!names.is_array() || names.empty() || names.size() > kMostTags) {
      Problem("{}: \"tags\" is not a list of 1 to {} tags", step.label, kMostTags);
      return;
    }
    for (const json& name : names) {
      const std::string text = name.is_string() ? name.get<std::string>() : name.dump();
      const int32_t tag = things::TagNamed(text);
      if (tag != tags::kNoTag || !known_) {
        step.tags.push_back(tag);
      } else {
        Doubtful("{}: there is no tag \"{}\"{}", step.label, text, things::DidYouMean(WithoutGamePrefix(text), AllTagNames()));
      }
    }
    if (step.tags.empty()) {
      Problem("{}: none of its tags is there{}", step.label, things::DidYouMean(WithoutGamePrefix(names[0].is_string() ? names[0].get<std::string>() : ""), AllTagNames()));
    }
  }

  // Interrupts.

  void ReadInterrupts() {
    static constexpr std::array<std::string_view, 3> kFields = {"method", "next", "to"};
    const json& interrupts = FieldOf(file_, "interrupts");
    if (!interrupts.is_null() && !interrupts.is_object()) {
      Problem("interrupts is not an object of interrupts and rules");
      return;
    }
    for (const auto& [name, rule] : interrupts.items()) {
      const std::string where = std::format("interrupts \"{}\"", name);
      const int32_t interrupt = PlaceOf(name, InterruptNames());
      if (interrupt < 0) {
        Problem("{} is no interrupt{}", where, things::DidYouMean(name, InterruptNames()));
        continue;
      }
      if (!rule.is_object()) {
        Problem("{}: {} is not an object with \"to\", or \"method\" and \"next\"", where, rule.dump());
        continue;
      }
      OnlyFields(rule, {kFields}, where);
      ReadRule(rule, static_cast<uint32_t>(interrupt), where);
    }
  }

  void ReadRule(const json& given, uint32_t interrupt, const std::string& where) {
    InterruptRule rule{.interrupt = interrupt};
    rule.definition = {.defaultNextStrategy = static_cast<uint32_t>(entity::kStrategyIdNone), .handlerMethod = kMethodHandledByCurrent};
    // A step to go on at says the method by itself.
    if (given.contains("method") || !given.contains("to")) {
      if (const int32_t method = OneOf(given, "method", MethodNames(), "something a strategy can do with an interrupt", where); method >= 0) {
        rule.definition.handlerMethod = MethodNamed(MethodNames()[method]);
      }
    }
    if (rule.definition.handlerMethod == kMethodHandledByCurrent) {
      rule.step = StepIn(given, "to", where);
    } else if (given.contains("to")) {
      Problem("{}: \"to\" goes with the method HandledByCurrent, not with {}", where, TextOf(given, "method"));
    }
    if (TextOf(given, "method").starts_with("Default")) {
      if (const int32_t next = OneOf(given, "next", StrategyNames(), "the strategy of the game that comes next", where); next >= 0) {
        rule.definition.defaultNextStrategy = static_cast<uint32_t>(StrategyNamed(StrategyNames()[next]));
      }
    } else if (given.contains("next")) {
      Problem("{}: \"next\" goes with a method that starts with Default: with the others the pinata chooses", where);
    }
    program_.interrupts.push_back(rule);
  }

  // A strategy that flies comes down when the game tells it to, as FlyAround does, whatever strategy it is like. Its own
  // rule for that interrupt stands.
  void LandWhenTold() {
    const int32_t interrupt = PlaceOf("LandNow", InterruptNames());
    const bool flies = std::ranges::any_of(program_.steps, [](const Step& step) { return step.kind == StepKind::kFly || step.kind == StepKind::kFlyAbout; });
    if (flies && interrupt >= 0 && std::ranges::find(program_.interrupts, static_cast<uint32_t>(interrupt), &InterruptRule::interrupt) == program_.interrupts.end()) {
      program_.interrupts.push_back({.interrupt = static_cast<uint32_t>(interrupt), .definition = {.defaultNextStrategy = static_cast<uint32_t>(StrategyNamed("EmergencyLanding")), .handlerMethod = MethodNamed("DefaultImmediate")}});
    }
  }

  // What works but may not be what its author means.

  void Doubt() {
    const bool drawn = program_.defaultWeight > 0 || std::ranges::any_of(program_.weights, [](const auto& each) { return each.second > 0; });
    if (!drawn) {
      Doubtful("no species has a weight for it, so no pinata will ever choose it");
    }
    if (drawn && program_.group == entity::kStrategyTableMain) {
      Doubtful("it joins the group Main{}, where eating, sleeping and a pinata's other needs are drawn: a high weight keeps it from them. Recreation is the group for pastimes", program_.defaultWeight > 0 ? " for every species" : "");
    }
    for (const std::string& interrupt : InterruptsLeftTo(program_.like)) {
      if (std::ranges::find(program_.interrupts, static_cast<uint32_t>(PlaceOf(interrupt, InterruptNames())), &InterruptRule::interrupt) == program_.interrupts.end()) {
        Doubtful("{} deals with the interrupt {} itself, which a strategy like it can't: it is ignored without a rule in \"interrupts\"", TextOf(file_, "like"), interrupt);
      }
    }
    for (const Step& step : program_.steps) {
      if (step.kind == StepKind::kPlay) {
        DoubtAction(step);
      } else if (step.kind == StepKind::kEat) {
        DoubtSpecies(step, CanEat, "never eat");
      } else if (step.kind == StepKind::kFly || step.kind == StepKind::kFlyAbout) {
        DoubtSpecies(step, CanFly, "cannot fly");
      }
    }
  }

  // The species that may draw it: those with a weight of their own, and with one for "*" all the others.
  std::vector<int32_t> Drawing() const {
    std::vector<int32_t> species;
    const auto weighed = [this](int32_t tag) { return std::ranges::find(program_.weights, tag, &std::pair<int32_t, uint16_t>::first); };
    for (const int32_t tagClass : {kAnimalClass, kHelperClass}) {
      for (const int32_t tag : tags::ClassTags(tagClass)) {
        const auto own = weighed(tag);
        const uint16_t weight = own != program_.weights.end() ? own->second : program_.defaultWeight;
        if (weight > 0 && IsAllowed(tag) && !ActionsOf(tag).empty()) {
          species.push_back(tag);
        }
      }
    }
    return species;
  }

  // The species that cannot do the step at all, named when they are few.
  void DoubtSpecies(const Step& step, bool (*can)(int32_t species), std::string_view cannot) {
    const std::vector<int32_t> drawing = Drawing();
    std::vector<std::string> without;
    for (const int32_t tag : drawing) {
      if (!can(tag)) {
        without.push_back(NameOfSpecies(tag));
      }
    }
    if (without.size() > kMostSpeciesNamed) {
      Doubtful("{}: {} of the {} species that may choose it {}, so the step fails for them ({} and more)", step.label, without.size(), drawing.size(), cannot, without.front());
    } else if (!without.empty()) {
      Doubtful("{}: these {}, so the step fails for them: {}", step.label, cannot, Joined(without));
    }
  }

  // A species that cannot play the action, with what it can: its author should not find out in the garden.
  void DoubtAction(const Step& step) {
    const std::vector<int32_t> drawing = Drawing();
    std::vector<int32_t> without;
    std::ranges::copy_if(drawing, std::back_inserter(without), [&step](int32_t tag) { return !std::ranges::binary_search(ActionsOf(tag), step.action); });
    if (without.size() <= kSpeciesNamed) {
      for (const int32_t tag : without) {
        Doubtful("{}: {} has no action \"{}\", so the step fails for it. It has: {}", step.label, NameOfSpecies(tag), step.action, Joined(ActionsOf(tag)));
      }
      return;
    }
    std::vector<std::string> common = ActionsOf(drawing.front());
    for (const int32_t tag : drawing) {
      std::erase_if(common, [tag](const std::string& action) { return !std::ranges::binary_search(ActionsOf(tag), action); });
    }
    Doubtful("{}: {} of the {} species that may choose it have no action \"{}\" ({} and more), so the step fails for them. All of them have: {}", step.label, without.size(), drawing.size(), step.action, NameOfSpecies(without.front()), Joined(common));
  }

  const json file_;
  const bool known_;
  Compiled out_;
  Program& program_ = out_.program;
  std::vector<std::string> variables_;
  std::vector<std::string> names_;  // the steps', in their order
};

}  // namespace

Compiled Compile(std::string_view text, Knowledge knowledge) {
  return Compiler(text, knowledge).Take();
}

}  // namespace detip::native::modding::strategies
