#include "game/modding/things/thing_names.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <numeric>

#include "assets/asset_made.h"
#include "game/modding/things/thing_class.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

namespace {

constexpr std::string_view kGamePrefix = "tip:";
constexpr std::string_view kAnyGroupPrefix = "aid_taggroup_";
constexpr std::string_view kAvatarKind = "avatar_";

// How many letters have to be put in, taken out or changed to make one of the other.
size_t Distance(std::string_view a, std::string_view b) {
  std::vector<size_t> row(b.size() + 1);
  std::iota(row.begin(), row.end(), size_t{0});
  for (size_t i = 0; i < a.size(); ++i) {
    size_t diagonal = row[0];
    row[0] = i + 1;
    for (size_t j = 0; j < b.size(); ++j) {
      const size_t changed = diagonal + (a[i] == b[j] ? 0 : 1);
      diagonal = row[j + 1];
      row[j + 1] = std::min({changed, row[j] + 1, diagonal + 1});
    }
  }
  return row.back();
}

}  // namespace

std::string Lowered(std::string_view text) {
  std::string lowered(text);
  std::ranges::transform(lowered, lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lowered;
}

std::string_view WithoutPrefix(std::string_view text, std::string_view prefix) {
  return text.starts_with(prefix) ? text.substr(prefix.size()) : text;
}

std::string Nearest(std::string_view name, std::span<const std::string> names) {
  const std::string wanted = Lowered(name);
  const size_t most = std::max<size_t>(1, wanted.size() / 3);
  std::string nearest;
  size_t least = most + 1;
  for (const std::string& candidate : names) {
    if (const size_t distance = Distance(wanted, Lowered(candidate)); distance < least) {
      least = distance;
      nearest = candidate;
    }
  }
  return nearest;
}

std::string DidYouMean(std::string_view name, std::span<const std::string> names) {
  const std::string nearest = Nearest(name, names);
  return nearest.empty() ? std::string() : std::format(". Did you mean \"{}\"?", nearest);
}

bool IsModsName(std::string_view name) {
  return name.find(':') != std::string_view::npos && !Lowered(name).starts_with(kGamePrefix);
}

int32_t TagNamed(std::string_view name) {
  if (const int32_t tag = tags::Find(name); tag != tags::kNoTag) {
    return tag;
  }
  const std::string lowered = Lowered(name);
  const std::string_view wanted = WithoutPrefix(lowered, kGamePrefix);
  for (int32_t tag = tags::kNullTag + 1; tag < tags::kBaseEnd; ++tag) {
    if (Lowered(support::supportPinataTagName(tag)) == wanted) {
      return tag;
    }
  }
  return tags::FindModTagByName(name);
}

int32_t GameTagNamed(int32_t tagClass, std::string_view name) {
  const std::string lowered = Lowered(name);
  const std::string prefix = Lowered(ClassOf(tagClass).tagPrefix);
  const std::string_view wanted = WithoutPrefix(WithoutPrefix(lowered, kGamePrefix), prefix);
  int32_t found = tags::kNoTag;
  for (const int32_t tag : GameTagsOf(tagClass)) {
    const std::string whole = Lowered(support::supportPinataTagName(tag));
    if (WithoutPrefix(whole, prefix) == wanted || (found == tags::kNoTag && Lowered(support::supportPinataTagGetShortestName(tag)) == wanted)) {
      found = tag;
    }
  }
  return found;
}

std::vector<std::string> GameNamesOf(int32_t tagClass) {
  std::vector<std::string> names;
  for (const int32_t tag : GameTagsOf(tagClass)) {
    if (HasRecord(tag)) {
      names.push_back(Lowered(support::supportPinataTagGetShortestName(tag)));
    }
  }
  return names;
}

std::string TagGroupNamed(std::string_view name) {
  const std::string lowered = Lowered(name);
  for (const std::string_view prefix : {tags::kGroupPrefix, kAnyGroupPrefix, std::string_view()}) {
    std::string asset = std::string(prefix) + lowered;
    if (assets::HasAsset(asset) && asset.starts_with(kAnyGroupPrefix)) {
      return asset;
    }
  }
  return {};
}

std::string OwnGroupOf(int32_t tag) {
  const ThingClass& thingClass = ClassOf(support::supportPinataTagClassify(tag));
  const std::string_view avatar = thingClass.kind.starts_with(kAvatarKind) ? kAvatarKind : std::string_view();
  const std::string name = tag >= tags::kFirstModTag ? tags::Token(tag) : std::string(WithoutPrefix(Lowered(support::supportPinataTagName(tag)), Lowered(thingClass.tagPrefix)));
  return std::format("basic_{}{}{}", avatar, Lowered(thingClass.tagPrefix), name);
}

}  // namespace detip::native::modding::things
