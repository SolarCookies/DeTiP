#include "game/modding/variants/variant_notes.h"

#include <utility>

#include <nlohmann/json.hpp>

#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

constexpr const char* kId = "id";
constexpr const char* kKey = "key";
constexpr const char* kSession = "session";
constexpr const char* kTag = "tag";
constexpr const char* kSpecies = "species";
constexpr const char* kVariant = "variant";
constexpr const char* kBecoming = "becoming";
constexpr const char* kGone = "gone";

int32_t Number(const nlohmann::json& entry, const char* key, int32_t otherwise) {
  const auto found = entry.find(key);
  return found != entry.end() && found->is_number_integer() ? found->get<int32_t>() : otherwise;
}

nlohmann::json EntryOf(const Wearer& wearer) {
  nlohmann::json entry = {{kTag, wearer.tag}, {kVariant, wearer.variant}};
  if (!wearer.species.empty()) {
    entry[kSpecies] = wearer.species;
  }
  if (wearer.changing) {
    entry[kBecoming] = true;
  }
  return entry;
}

}  // namespace

void WearerNotes::Put(const WearerId& id, Wearer wearer) {
  Wearer& place = wearers[id];
  if (!place.variant.empty() && place.requirement == nullptr) {
    gone.push_back(std::move(place));
  }
  place = std::move(wearer);
}

WearerNotes ReadNotes(std::string_view json) {
  WearerNotes notes;
  const nlohmann::json list = nlohmann::json::parse(json, nullptr, false);
  for (const nlohmann::json& entry : list.is_array() ? list : nlohmann::json::array()) {
    const bool gone = entry.is_object() && FlagField(entry, kGone);
    if (!entry.is_object() || TextField(entry, kVariant).empty() || (!gone && Number(entry, kId, 0) <= 0)) {
      platform::LogWarn("variants: an entry of the save names no pinata or no variant and is dropped");
      continue;
    }
    Wearer wearer{.tag = Number(entry, kTag, tags::kNoTag), .species = TextField(entry, kSpecies), .variant = TextField(entry, kVariant), .changing = FlagField(entry, kBecoming)};
    if (gone) {
      notes.gone.push_back(std::move(wearer));
    } else {
      notes.wearers.try_emplace({.id = Number(entry, kId, 0), .key = Number(entry, kKey, -1), .session = Number(entry, kSession, 0)}, std::move(wearer));
    }
  }
  return notes;
}

std::string WriteNotes(const WearerNotes& notes) {
  if (notes.Empty()) {
    return {};
  }
  nlohmann::json list = nlohmann::json::array();
  for (const auto& [id, wearer] : notes.wearers) {
    nlohmann::json entry = EntryOf(wearer);
    entry[kId] = id.id;
    entry[kKey] = id.key;
    entry[kSession] = id.session;
    list.push_back(std::move(entry));
  }
  for (const Wearer& wearer : notes.gone) {
    nlohmann::json entry = EntryOf(wearer);
    entry[kGone] = true;
    list.push_back(std::move(entry));
  }
  return list.dump();
}

}  // namespace detip::native::modding::variants
