#include "game/modding/strategies/strategy_actions.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <map>
#include <string_view>

#include <nlohmann/json.hpp>

#include "assets/asset_made.h"
#include "game/tags/tags.h"

namespace detip::native::modding::strategies {

namespace {

using json = nlohmann::json;

constexpr const char* kStates = "aid_statetable_pinata_actor_animal";  // the helpers' too
constexpr const char* kAnimalAnimations = "aid_animtable_pinata_actor_animal";
constexpr const char* kHelperAnimations = "aid_animtable_pinata_actor_helper";
constexpr std::string_view kModel = "assetModel";
constexpr std::string_view kTransitionPrefix = "supportPinataActorStateTransition_";
constexpr std::string_view kModelPlace = "%s";
constexpr std::string_view kEatLabel = "eat";
constexpr std::string_view kFlyLabel = "fly";
constexpr int32_t kHelperClass = 2;

// The kinds of state that play an animation and nothing else. The others need something the strategy they belong to sets
// up: food to eat, a home, a target.
constexpr std::array<std::string_view, 6> kPlainStates = {"entityStatePinataAnim2Stand", "entityStatePinataConcentrate", "entityStatePinataDizzy", "entityStatePinataGroom", "entityStatePinataRest", "entityStatePinataSick"};

json ReadJson(const std::string& asset) {
  std::string why;
  return json::parse(assets::ReadAsset(asset, &why).Text(), nullptr, false);
}

std::string TextOf(const json& object, const char* name) {
  const auto found = object.is_object() ? object.find(name) : object.end();
  return object.is_object() && found != object.end() && found->is_string() ? found->get<std::string>() : std::string();
}

// A field of a record, which is nested by the classes it is made of. Null without one.
const json* FindField(const json& object, std::string_view name) {
  if (!object.is_object()) {
    return nullptr;
  }
  if (const auto found = object.find(name); found != object.end()) {
    return &*found;
  }
  for (const json& part : object) {
    if (const json* const found = FindField(part, name)) {
      return found;
    }
  }
  return nullptr;
}

// The actions and the label of the animation each one's state plays.
std::map<std::string, std::string> ReadActions() {
  std::map<std::string, std::string> labels;
  const json states = ReadJson(kStates);
  if (!states.is_object() || !states.contains("entries")) {
    return labels;
  }
  for (const json& entry : states["entries"]) {
    const json state = ReadJson(TextOf(entry, "stateParamsName"));
    if (std::ranges::find(kPlainStates, TextOf(state, "kind")) == kPlainStates.end()) {
      continue;
    }
    const json* const label = FindField(state["record"], "animLabel");
    const json* const transition = FindField(state["record"], "transitionDb");
    const std::string action = transition != nullptr ? TextOf(*transition, "data") : std::string();
    if (label != nullptr && label->is_string() && action.starts_with(kTransitionPrefix)) {
      labels.emplace(action.substr(kTransitionPrefix.size()), label->get<std::string>());
    }
  }
  return labels;
}

const std::map<std::string, std::string>& Actions() {
  static const std::map<std::string, std::string> actions = ReadActions();
  return actions;
}

// The animation assets of a class's table by label, their names with a place for the model's. A label with a number after
// it is one of several the game draws from.
std::multimap<std::string, std::string> ReadAnimations(const char* asset) {
  std::multimap<std::string, std::string> names;
  const json table = ReadJson(asset);
  if (table.is_object() && table.contains("entries")) {
    for (const json& entry : table["entries"]) {
      std::string label = TextOf(entry, "label");
      while (!label.empty() && label.back() >= '0' && label.back() <= '9') {
        label.pop_back();
      }
      names.emplace(std::move(label), TextOf(entry, "animName"));
    }
  }
  return names;
}

const std::multimap<std::string, std::string>& AnimationsOf(int32_t tagClass) {
  static const std::multimap<std::string, std::string> animals = ReadAnimations(kAnimalAnimations);
  static const std::multimap<std::string, std::string> helpers = ReadAnimations(kHelperAnimations);
  return tagClass == kHelperClass ? helpers : animals;
}

// The model a species of the game has in its stats, empty for one without stats. They are named by the species' place in
// its class, as statsCommonGetStatsAidFromTag names them, which cannot be asked before the game itself has started.
std::string ModelOf(int32_t species) {
  const int32_t tagClass = tags::Info(species).tagClass;
  const int32_t place = species - tags::ClassTags(tagClass).front() + 1;
  const json record = ReadJson(std::format("aid_statspinata_pinata_actor_{}_{}", tagClass == kHelperClass ? "helper" : "animal", place));
  const json* const model = FindField(record, kModel);
  return model != nullptr && model->is_string() ? model->get<std::string>() : std::string();
}

// Whether a class's table has an animation of the label that the model has.
bool HasAnimation(const std::multimap<std::string, std::string>& animations, const std::string& model, const std::string& label) {
  const auto [first, last] = animations.equal_range(label);
  return std::any_of(first, last, [&model](const auto& animation) {
    std::string name = animation.second;
    if (const size_t place = name.find(kModelPlace); place != std::string::npos) {
      name.replace(place, kModelPlace.size(), model);
    }
    return assets::HasAsset(name);
  });
}

bool HasAnimationOf(int32_t species, std::string_view label) {
  const int32_t base = tags::BehaviourTag(species);
  const std::string model = ModelOf(base);
  return !model.empty() && HasAnimation(AnimationsOf(tags::Info(base).tagClass), model, std::string(label));
}

std::vector<std::string> ReadActionsOf(int32_t species) {
  const std::string model = ModelOf(species);
  std::vector<std::string> actions;
  if (model.empty()) {
    return actions;
  }
  const auto& animations = AnimationsOf(tags::Info(species).tagClass);
  for (const auto& [action, label] : Actions()) {
    if (HasAnimation(animations, model, label)) {
      actions.push_back(action);
    }
  }
  return actions;
}

}  // namespace

std::span<const std::string> ActionNames() {
  static const std::vector<std::string> names = [] {
    std::vector<std::string> made;
    std::ranges::transform(Actions(), std::back_inserter(made), [](const auto& action) { return action.first; });
    return made;
  }();
  return names;
}

const std::vector<std::string>& ActionsOf(int32_t species) {
  static std::map<int32_t, std::vector<std::string>> known;
  const int32_t base = tags::BehaviourTag(species);
  const auto found = known.find(base);
  return found != known.end() ? found->second : known.emplace(base, ReadActionsOf(base)).first->second;
}

bool CanEat(int32_t species) {
  return HasAnimationOf(species, kEatLabel);
}

bool CanFly(int32_t species) {
  return HasAnimationOf(species, kFlyLabel);
}

}  // namespace detip::native::modding::strategies
