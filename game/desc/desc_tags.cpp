// desc_tags, native only: the mod tags in the profile's description. See desc_tags.h.

#include "game/desc/desc_tags.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>

#include "game/desc/desc.h"
#include "game/player/player_types.h"
#include "game/tags/tags.h"
#include "game/tags/tags_bytes.h"
#include "game/tags/tags_raw.h"
#include "game/ui/ui_game.h"
#include "platform/platform_log.h"

namespace detip::native::desc {

namespace {

using tags::RawRole;
using tags::RawTag;
using tags::RawTags;
using Component = std::vector<uint8_t>;
using GlobalId = std::array<uint8_t, sizeof(player::playerMVPEntry_s::globalId)>;

// The components that hold tags, by type: a history event (player_history.cpp: its id, count and tag), the alerts
// (player_alerts.cpp: a component type for each kind) and the most valuable pinatas (player_mvp.cpp).
constexpr uint32_t kTypeHistoryEvent = 6;
constexpr uint32_t kTypeFightAlert = 14;
constexpr uint32_t kTypeFirstSightingAlert = 15;
constexpr uint32_t kTypeMostValuable = 18;
constexpr uint32_t kHistoryEventTag = kDescData + 8;

// A component waiting for a missing mod, with the keys of its tags.
struct Waiting {
  Component component;
  RawTags tags;
};

std::vector<Waiting>& WaitingComponents() {
  static std::vector<Waiting> waiting;
  return waiting;
}

// The keys of the most valuable pinatas whose mods are missing.
std::map<GlobalId, std::string>& MissingMostValuable() {
  static std::map<GlobalId, std::string> keys;
  return keys;
}

const descHeader_s& Header(const uint8_t* component) {
  return *reinterpret_cast<const descHeader_s*>(component);
}

GlobalId IdOfMostValuable(const uint8_t* component, uint32_t tagAt) {
  GlobalId id;
  std::memcpy(id.data(), component + tagAt - offsetof(player::playerMVPEntry_s, tag) + offsetof(player::playerMVPEntry_s, globalId), id.size());
  return id;
}

// Where a component's tags are: visit(offset, role).
template <typename Visit>
void ForEachTag(const uint8_t* component, const Visit& visit) {
  switch (Header(component).type) {
    case kTypeHistoryEvent:
      visit(kHistoryEventTag, RawRole::kOwn);
      return;
    case kTypeFightAlert:
    case kTypeFirstSightingAlert:
      ui::uiGameAlertSavedVisitTags(component, kDescData, [&visit](uint32_t at) { visit(at, RawRole::kOwn); });
      return;
    case kTypeMostValuable:
      for (uint32_t list = 0; list < player::kLeaderboards; ++list) {
        const size_t entries = kDescData + list * sizeof(player::playerMVPSavedList_s) + offsetof(player::playerMVPSavedList_s, entries);
        for (uint32_t i = 0; i < player::kMVPListLength; ++i) {
          visit(static_cast<uint32_t>(entries + i * sizeof(player::playerMVPEntry_s) + offsetof(player::playerMVPEntry_s, tag)), RawRole::kReference);
        }
      }
      return;
    default:
      return;
  }
}

int32_t TagAt(const uint8_t* component, uint32_t at) {
  int32_t tag = 0;
  std::memcpy(&tag, component + at, sizeof(tag));
  return tag;
}

RawTags TagsOf(const uint8_t* component) {
  RawTags found;
  const std::map<GlobalId, std::string>& missing = MissingMostValuable();
  ForEachTag(component, [&](uint32_t at, RawRole role) {
    tags::NoteWord(&found, component, at, role);
    if (role == RawRole::kReference && !missing.empty() && TagAt(component, at) == tags::kNullTag) {
      if (const auto entry = missing.find(IdOfMostValuable(component, at)); entry != missing.end()) {
        found.push_back(RawTag{at, role, entry->second});
      }
    }
  });
  return found;
}

// A mod's id nothing names a key for: a profile saved before the keys were, read with other mods. False when the
// component cannot do without it; a most valuable pinata's becomes the null tag.
bool DropUnnamedTags(uint8_t* component) {
  bool usable = true;
  ForEachTag(component, [&](uint32_t at, RawRole role) {
    const int32_t tag = TagAt(component, at);
    if (tag < tags::kFirstModTag || tags::IsTag(tag)) {
      return;
    }
    usable = usable && role != RawRole::kOwn;
    std::memcpy(component + at, &tags::kNullTag, sizeof(tags::kNullTag));
  });
  return usable;
}

// What a profile kept: the tags of its components by their index, and its waiting components.
struct Kept {
  std::map<uint32_t, RawTags> tagsOf;
  std::vector<Waiting> waiting;
};

bool ReadKept(const std::vector<uint8_t>& saved, Kept* kept) {
  if (saved.empty()) {
    return true;
  }
  const uint8_t* at = saved.data();
  const uint8_t* const end = at + saved.size();
  uint32_t count = 0;
  if (!tags::bytes::Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t index = 0;
    if (!tags::bytes::Get32(at, end, &index) || !tags::ReadRawTags(at, end, &kept->tagsOf[index])) {
      return false;
    }
  }
  if (!tags::bytes::Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    Waiting waiting;
    if (!tags::bytes::GetBlock(at, end, &waiting.component) || !tags::ReadRawTags(at, end, &waiting.tags)) {
      return false;
    }
    if (waiting.component.size() < kDescData || Header(waiting.component.data()).size != waiting.component.size()) {
      return false;
    }
    kept->waiting.push_back(std::move(waiting));
  }
  return true;
}

// A component whose mod is back goes before the first of its type: it is older than any made without the mod.
void PutBack(std::vector<Component>* components, Component component) {
  const uint32_t type = Header(component.data()).type;
  const auto place = std::find_if(components->begin(), components->end(), [type](const Component& other) { return Header(other.data()).type == type; });
  components->insert(place, std::move(component));
}

}  // namespace

std::vector<uint8_t> descTagsSave(const uint8_t* list) {
  std::vector<uint8_t> named;
  uint32_t count = 0;
  uint32_t index = 0;
  const bool anyTags = tags::AnyModTags() || !MissingMostValuable().empty();
  for (const uint8_t* component = anyTags ? list : nullptr; component != nullptr && Header(component).type != 0; component += Header(component).size, ++index) {
    const RawTags found = TagsOf(component);
    if (!found.empty()) {
      ++count;
      tags::bytes::Put32(named, index);
      tags::AppendRawTags(named, found);
    }
  }
  const std::vector<Waiting>& waiting = WaitingComponents();
  if (count == 0 && waiting.empty()) {
    return {};
  }
  std::vector<uint8_t> bytes;
  tags::bytes::Put32(bytes, count);
  bytes.insert(bytes.end(), named.begin(), named.end());
  tags::bytes::Put32(bytes, static_cast<uint32_t>(waiting.size()));
  for (const Waiting& one : waiting) {
    tags::bytes::PutBlock(bytes, one.component);
    tags::AppendRawTags(bytes, one.tags);
  }
  return bytes;
}

std::vector<uint8_t> descTagsLoad(const uint8_t* list, const std::vector<uint8_t>& saved) {
  descTagsClear();
  Kept kept;
  if (!ReadKept(saved, &kept)) {
    platform::LogWarn("desc: the profile's record of its mod tags is damaged; its mods' history and alerts are left out");
    kept = Kept();
  }
  std::vector<Component> components;
  uint32_t index = 0;
  const uint8_t* at = list;
  for (; Header(at).type != 0; at += Header(at).size, ++index) {
    Component component(at, at + Header(at).size);
    if (const auto found = kept.tagsOf.find(index); found != kept.tagsOf.end()) {
      const std::string missing = tags::MissingOwnKey(found->second);
      if (!missing.empty()) {
        platform::LogInfo("desc: a part of the profile waits: {} is missing", missing);
        WaitingComponents().push_back(Waiting{std::move(component), std::move(found->second)});
        continue;
      }
      for (const RawTag& tag : found->second) {
        if (tag.role == RawRole::kReference && tags::IdNow(tag.key) == tags::kNoTag) {
          MissingMostValuable()[IdOfMostValuable(component.data(), tag.at)] = tag.key;
        }
      }
      tags::RestoreWords(component.data(), component.size(), found->second);
    }
    if (DropUnnamedTags(component.data())) {
      components.push_back(std::move(component));
    }
  }
  // The last first, so those of a type come back in the order they were saved in.
  for (auto waiting = kept.waiting.rbegin(); waiting != kept.waiting.rend(); ++waiting) {
    if (tags::MissingOwnKey(waiting->tags).empty()) {
      tags::RestoreWords(waiting->component.data(), waiting->component.size(), waiting->tags);
      PutBack(&components, std::move(waiting->component));
    }
  }
  std::vector<Waiting>& still = WaitingComponents();
  const auto older = std::remove_if(kept.waiting.begin(), kept.waiting.end(), [](const Waiting& waiting) { return waiting.component.empty(); });
  still.insert(still.begin(), std::make_move_iterator(kept.waiting.begin()), std::make_move_iterator(older));
  if (!still.empty()) {
    platform::LogInfo("desc: {} parts of the profile wait for their mods", still.size());
  }

  std::vector<uint8_t> whole;
  for (const Component& component : components) {
    whole.insert(whole.end(), component.begin(), component.end());
  }
  whole.insert(whole.end(), at, at + kDescData);  // the end component
  return whole;
}

void descTagsClear() {
  WaitingComponents().clear();
  MissingMostValuable().clear();
}

}  // namespace detip::native::desc
