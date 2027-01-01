#include "game/modding/things/thing_record.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "assets/asset_made.h"
#include "game/modding/things/thing_names.h"
#include "game/stats/stats_members.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

namespace {

using stats::StatsMember;
using stats::StatsScalar_e;

using Members = std::map<std::string, const StatsMember*, std::less<>>;

// The values that say which thing a record is and where its assets are, and those a field of the asset is for.
struct Reserved {
  std::string_view path;   // from the common part
  std::string_view field;  // the asset's field to use, empty for the game's own
};
constexpr std::array kReserved = {
    Reserved{kOwnTag, ""},
    Reserved{kName, ""},
    Reserved{kAssetModel, ""},
    Reserved{"useOwnModel", ""},
    Reserved{"assetFilters.animFilter", ""},
    Reserved{"assetFilters.animEventsFilter", ""},
    Reserved{kRequirementsFilter, ""},
    Reserved{kDefaultModel, ""},
    Reserved{kIcon, "icon"},
};
constexpr std::string_view kSecondOwnTag = "tagName";  // an animal's record has its tag twice

void Collect(const stats::StatsPart& part, const std::string& where, Members& members) {
  for (const stats::StatsBase& base : part.bases) {
    Collect(*base.part, where + std::string(base.member) + ".", members);
  }
  for (const StatsMember& member : part.members) {
    members.emplace(where + std::string(member.path), &member);
  }
}

// Every value of a class's records by its path.
const Members& MembersOf(const ThingClass& thingClass) {
  static const auto classes = [] {
    std::vector<Members> all(kClassCount);
    for (int32_t tagClass = 0; tagClass < kClassCount; ++tagClass) {
      if (const stats::StatsPart* const part = ClassOf(tagClass).part) {
        Collect(*part, {}, all[static_cast<size_t>(tagClass)]);
      }
    }
    return all;
  }();
  return classes[static_cast<size_t>(thingClass.tagClass)];
}

std::string UnknownPath(const ThingClass& thingClass, std::string_view path) {
  std::vector<std::string> paths;
  for (const auto& [name, member] : MembersOf(thingClass)) {
    paths.push_back(name);
  }
  return std::format("is no value of a {}{}", thingClass.word, DidYouMean(path, paths));
}

std::pair<int64_t, int64_t> RangeOf(StatsScalar_e scalar) {
  switch (scalar) {
    case StatsScalar_e::kU32: return {0, UINT32_MAX};
    case StatsScalar_e::kI16: return {INT16_MIN, INT16_MAX};
    case StatsScalar_e::kU16: return {0, UINT16_MAX};
    case StatsScalar_e::kI8: return {INT8_MIN, INT8_MAX};
    case StatsScalar_e::kU8: return {0, UINT8_MAX};
    default: return {INT32_MIN, INT32_MAX};
  }
}

// What is wrong with one value of a member, empty for nothing.
std::string ValueProblem(const StatsMember& member, const nlohmann::json& value) {
  if (member.scalar == StatsScalar_e::kF32) {
    return value.is_number() && std::isfinite(value.get<float>()) ? std::string() : std::format("{} is not a number", value.dump());
  }
  if (member.scalar == StatsScalar_e::kChar) {
    return value.is_string() && value.get_ref<const std::string&>().size() < member.count ? std::string() : std::format("{} is not a text of at most {} letters", value.dump(), member.count - 1);
  }
  if (member.scalar == StatsScalar_e::kAid) {
    const bool there = value.is_string() && (value.get_ref<const std::string&>().empty() || assets::HasAsset(value.get_ref<const std::string&>()));
    return there ? std::string() : std::format("{} is no asset of the game", value.dump());
  }
  const auto [low, high] = RangeOf(member.scalar);
  if (value.is_boolean()) {
    return {};
  }
  if (!value.is_number_integer()) {
    return std::format("{} is not a whole number", value.dump());
  }
  const bool tooLarge = value.is_number_unsigned() && value.get<uint64_t>() > static_cast<uint64_t>(high);
  return tooLarge || value.get<int64_t>() < low || value.get<int64_t>() > high ? std::format("{} is not from {} to {}", value.dump(), low, high) : std::string();
}

// One step of a path: a member of an object, and with an index an element of its list.
struct Step {
  std::string name;
  size_t index = std::string::npos;
};

std::vector<Step> StepsOf(std::string_view path) {
  std::vector<Step> steps;
  while (!path.empty()) {
    const size_t dot = path.find('.');
    std::string_view name = path.substr(0, dot);
    path = dot == std::string_view::npos ? std::string_view() : path.substr(dot + 1);
    Step step;
    if (const size_t open = name.find('['); open != std::string_view::npos) {
      std::from_chars(name.data() + open + 1, name.data() + name.size(), step.index);
      name = name.substr(0, open);
    }
    step.name = std::string(name);
    steps.push_back(std::move(step));
  }
  return steps;
}

}  // namespace

bool HoldsTag(std::string_view path) {
  return path.ends_with("Tag") || path == "eat.treatToadstoolAsPoisonous" || path == "tinkeredInTo" || path == "acidBreathInTo";
}

std::string StatProblem(const ThingClass& thingClass, std::string_view path, const nlohmann::json& value) {
  const auto reserved = std::ranges::find_if(kReserved, [&](const Reserved& each) { return thingClass.Common(each.path) == path; });
  if (reserved != kReserved.end() && !reserved->field.empty()) {
    return std::format("is set by the field \"{}\"", reserved->field);
  }
  if (reserved != kReserved.end() || path == kSecondOwnTag) {
    return "is set by the game";
  }
  const Members& members = MembersOf(thingClass);
  const auto found = members.find(path);
  if (found == members.end()) {
    return UnknownPath(thingClass, path);
  }
  const StatsMember& member = *found->second;
  if (HoldsTag(path)) {
    return value.is_string() ? std::string() : std::format(": {} is not a tag's name, such as \"Animal_worm\"", value.dump());
  }
  std::string problem;
  if (member.count == 1 || member.scalar == StatsScalar_e::kChar) {
    problem = ValueProblem(member, value);
  } else if (!value.is_array() || value.size() != member.count) {
    problem = std::format("{} is not a list of {}", value.dump(), member.count);
  } else {
    for (size_t i = 0; i < value.size() && problem.empty(); ++i) {
      problem = ValueProblem(member, value[i]);
    }
  }
  return problem.empty() ? problem : ": " + problem;
}

bool StatsRecord::Read(std::string_view text, std::string* why) {
  file_ = nlohmann::json::parse(text, nullptr, false);
  class_ = file_.is_object() ? ClassOfKind(file_.value("kind", std::string())) : nullptr;
  if (class_ == nullptr || !file_.contains("record") || !file_["record"].is_object()) {
    *why = "it is no stats record of the game's";
    return false;
  }
  return true;
}

nlohmann::json StatsRecord::Get(std::string_view path) const {
  const nlohmann::json* at = &file_["record"];
  for (const Step& step : StepsOf(path)) {
    const auto found = at->is_object() ? at->find(step.name) : at->end();
    if (!at->is_object() || found == at->end()) {
      return nullptr;
    }
    at = &*found;
    if (step.index != std::string::npos) {
      if (!at->is_array() || step.index >= at->size()) {
        return nullptr;
      }
      at = &(*at)[step.index];
    }
  }
  return *at;
}

std::string StatsRecord::Text(std::string_view path) const {
  const nlohmann::json value = Get(path);
  return value.is_string() ? value.get<std::string>() : std::string();
}

double StatsRecord::Number(std::string_view path) const {
  const nlohmann::json value = Get(path);
  return value.is_number() ? value.get<double>() : 0.0;
}

bool StatsRecord::Set(std::string_view path, nlohmann::json value, std::string* why) {
  if (const std::string problem = StatProblem(*class_, path, value); !problem.empty()) {
    *why = problem;
    return false;
  }
  if (HoldsTag(path)) {
    const std::string name = value.get<std::string>();
    const int32_t tag = name.empty() ? tags::kNullTag : TagNamed(name);
    if (tag == tags::kNoTag) {
      *why = std::format(": there is no tag \"{}\"", name);
      return false;
    }
    value = tag;
  } else if (value.is_boolean()) {
    value = value.get<bool>() ? 1 : 0;
  }
  Put(path, std::move(value));
  return true;
}

void StatsRecord::Put(std::string_view path, nlohmann::json value) {
  nlohmann::json* at = &file_["record"];
  for (const Step& step : StepsOf(path)) {
    at = &(*at)[step.name];
    if (step.index != std::string::npos) {
      at = &(*at)[step.index];
    }
  }
  *at = std::move(value);
}

void StatsRecord::TakeBody(const StatsRecord& other) {
  for (const std::string& path : class_->body) {
    Put(path, other.Get(path));
  }
}

std::string StatsRecord::File(std::string_view name) const {
  nlohmann::json file = file_;
  file["asset"] = name;
  file.erase("aid");
  return file.dump();
}

}  // namespace detip::native::modding::things
