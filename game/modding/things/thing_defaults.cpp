#include "game/modding/things/thing_defaults.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "assets/asset_made.h"
#include "game/asset/asset_pending.h"
#include "game/modding/things/thing_class.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

namespace {

using json = nlohmann::json;
using Values = std::vector<const json*>;

constexpr std::string_view kNotInJournal = "excludeFromJournal";

// The record of every thing of the game of a class that has one. Of a class most of which the journal keeps to itself, only
// the others: of the sweets those are the makers' own tests, which the player never sees.
std::vector<StatsRecord> GameRecords(int32_t tagClass) {
  std::vector<StatsRecord> records;
  for (const int32_t tag : GameTagsOf(tagClass)) {
    std::string why;
    if (StatsRecord record; HasRecord(tag) && record.Read(assets::ReadAsset(StatsAssetOf(tag), &why).Text(), &why)) {
      records.push_back(std::move(record));
    }
  }
  const auto isHidden = [](const StatsRecord& record) { return record.Number(record.Class().Common(kNotInJournal)) != 0.0; };
  const size_t hidden = static_cast<size_t>(std::ranges::count_if(records, isHidden));
  if (hidden * 2 > records.size() && hidden < records.size()) {
    std::erase_if(records, isHidden);
  }
  return records;
}

// The value more than half of them are, null for none.
const json* Shared(const Values& values) {
  std::map<std::string, std::pair<size_t, const json*>> times;
  for (const json* value : values) {
    auto& [number, same] = times[value->dump()];
    same = value;
    if (++number * 2 > values.size()) {
      return same;
    }
  }
  return nullptr;
}

// One value of a record from the same value of every record.
json SharedValue(const std::string& name, const Values& values) {
  const bool holdsTag = HoldsTag(name);
  if (values.front()->is_number() && !holdsTag) {
    Values sorted = values;
    std::ranges::sort(sorted, {}, [](const json* value) { return value->get<double>(); });
    return *sorted[(sorted.size() - 1) / 2];
  }
  if (const json* shared = Shared(values)) {
    return *shared;
  }
  return holdsTag ? json(tags::kNullTag) : json(std::string());
}

// A part of the record from the same part of every record, all of one shape.
json SharedPart(const std::string& name, const Values& parts) {
  json shared = *parts.front();
  if (!shared.is_structured()) {
    return SharedValue(name, parts);
  }
  for (const auto& [key, value] : shared.items()) {
    Values below;
    for (const json* part : parts) {
      below.push_back(part->is_array() ? &(*part)[std::stoul(key)] : &part->at(key));
    }
    value = SharedPart(shared.is_array() ? name : key, below);
  }
  return shared;
}

// How many of some tags a tag group's asset names itself.
size_t NamedBy(const std::string& group, const std::set<int32_t>& tags) {
  std::string why;
  const json file = json::parse(assets::ReadAsset(group, &why).Text(), nullptr, false);
  if (!file.is_object() || !file.contains("items")) {
    return 0;
  }
  std::set<int32_t> named;
  for (const json& item : file["items"]) {
    if (const int32_t tag = item.value("typeId", std::string()) == "TagId" ? item.value("tagDb", tags::kNoTag) : tags::kNoTag; tags.contains(tag)) {
      named.insert(tag);
    }
  }
  return named.size();
}

}  // namespace

const StatsRecord& ClassRecord(int32_t tagClass) {
  static std::map<int32_t, StatsRecord> classes;
  const auto [found, added] = classes.try_emplace(tagClass);
  if (added) {
    const std::vector<StatsRecord> records = GameRecords(tagClass);
    Values parts;
    for (const StatsRecord& each : records) {
      parts.push_back(&each.Json());
    }
    StatsRecord& record = found->second = StatsRecord(ClassOf(tagClass), parts.empty() ? json() : SharedPart({}, parts));
    for (const std::string& effect : parts.empty() ? std::vector<std::string>() : record.Class().effects) {
      record.Put(effect, 0);
    }
  }
  return found->second;
}

const std::vector<std::string>& ClassGroups(int32_t tagClass) {
  static std::map<int32_t, std::vector<std::string>> classes;
  const auto [found, added] = classes.try_emplace(tagClass);
  if (!added) {
    return found->second;
  }
  std::set<int32_t> tags;
  for (const int32_t tag : GameTagsOf(tagClass)) {
    if (HasRecord(tag)) {
      tags.insert(tag);
    }
  }
  for (uint32_t i = 0; i < assets::IndexGetInstalledCount(); ++i) {
    const std::string name = assets::IndexGetName(i);
    if (name.starts_with(tags::kGroupPrefix) && NamedBy(name, tags) * 2 > tags.size()) {
      found->second.push_back(name.substr(tags::kGroupPrefix.size()));
    }
  }
  return found->second;
}

}  // namespace detip::native::modding::things
