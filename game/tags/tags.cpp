// tags, native only: the pinata tag registry (docs/native_tags.md 3.1 and 3.2). The base game's table is built from the
// tag names and class markers the converted code already has (support_pinata_tag_names.cpp); mod tags, when stage 4's
// loader hands them in, are sorted by key and numbered after the sentinel.

#include "game/tags/tags.h"

#include <algorithm>
#include <atomic>
#include <format>

#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::tags {

namespace {

constexpr int32_t kClassAnimal = 0;
constexpr uint32_t kClassSlots = static_cast<uint32_t>(support::kTagClassNone) + 1;

constexpr uint32_t kFnvOffset = 2166136261u;
constexpr uint32_t kFnvPrime = 16777619u;

bool IsLower(char c) {
  return c >= 'a' && c <= 'z';
}

bool IsDigit(char c) {
  return c >= '0' && c <= '9';
}

bool IsLetter(char c) {
  return IsLower(c) || (c >= 'A' && c <= 'Z');
}

// The class supportPinataTagClassify gives a base tag: the class with the smallest last marker at or after the tag,
// none for the null tag and for a last marker itself (the binary search's exact match).
int32_t BaseClassOf(int32_t tag) {
  if (tag == kNullTag) {
    return support::kTagClassNone;
  }
  int32_t found = support::kTagClassNone;
  int32_t foundLast = 0;
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    const int32_t last = support::supportPinataTagClassLastTag(tagClass);
    if (last == tag) {
      return support::kTagClassNone;
    }
    if (last > tag && (found == support::kTagClassNone || last < foundLast)) {
      found = tagClass;
      foundLast = last;
    }
  }
  return found;
}

uint32_t HashText(uint32_t hash, std::string_view text) {
  for (const char c : text) {
    hash = (hash ^ static_cast<uint8_t>(c)) * kFnvPrime;
  }
  return hash;
}

uint32_t HashWord(uint32_t hash, uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) {
    hash = (hash ^ ((value >> shift) & 0xFFu)) * kFnvPrime;
  }
  return hash;
}

// The base game's keys, then each mod tag's with its class, base, sour flag, region and groups: two mods with the same key and
// another base do not play alike.
uint32_t HashInfos(const std::vector<TagInfo>& infos) {
  uint32_t hash = kFnvOffset;
  for (const TagInfo& info : infos) {
    hash = HashText(hash, info.key);
    hash = (hash ^ 0u) * kFnvPrime;  // each key ends with a zero, so "a" "bc" and "ab" "c" differ
  }
  for (size_t tag = kFirstModTag; tag < infos.size(); ++tag) {
    const TagInfo& info = infos[tag];
    hash = HashWord(hash, static_cast<uint32_t>(info.tagClass));
    hash = HashWord(hash, static_cast<uint32_t>(info.base));
    hash = HashWord(hash, (info.sour ? 1u : 0u) | static_cast<uint32_t>(info.region) << 8);
    hash = HashWord(hash, info.groups.likeBase ? 1u : 0u);
    for (const std::vector<std::string>* groups : {&info.groups.add, &info.groups.remove}) {
      hash = HashWord(hash, static_cast<uint32_t>(groups->size()));
      for (const std::string& group : *groups) {
        hash = HashWord(HashText(hash, group), 0u);
      }
    }
  }
  return hash;
}

// The part of a name the original reads as the short name: past its last underscore, without its first character when
// it has none (supportPinataTagGetShortestName).
std::string_view BaseShortName(std::string_view name) {
  const size_t underscore = name.rfind('_');
  return name.substr(underscore == std::string_view::npos ? 1 : underscore + 1);
}

Region BaseRegion(std::string_view shortName) {
  if (shortName.find("zz1") != std::string_view::npos) {
    return Region::kPinarctic;
  }
  return shortName.find("zz2") != std::string_view::npos ? Region::kDessertDesert : Region::kMain;
}

char Lower(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool SameName(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](char x, char y) { return Lower(x) == Lower(y); });
}

std::string MakeToken(std::string_view key) {
  std::string token;
  for (const char c : key.substr(key.find_last_of(":_") + 1)) {
    token += Lower(c);
  }
  return std::format("{}x{:08x}", token, HashText(kFnvOffset, key));
}

const TagInfo& EmptyInfo() {
  static const TagInfo empty{};
  return empty;
}

}  // namespace

bool GroupChoice::Joins(std::string_view group, bool hasBase) const {
  return !Leaves(group) && ((likeBase && hasBase) || std::ranges::find(add, group) != add.end());
}

bool GroupChoice::Leaves(std::string_view group) const {
  return std::ranges::find(remove, group) != remove.end();
}

bool ParseKey(std::string_view key, std::string_view* nameSpace, std::string_view* name, std::string* error) {
  const size_t colon = key.find(':');
  if (colon == std::string_view::npos || key.find(':', colon + 1) != std::string_view::npos) {
    *error = std::format("\"{}\" is not namespace:name with one colon", key);
    return false;
  }
  const std::string_view space = key.substr(0, colon);
  const std::string_view rest = key.substr(colon + 1);
  if (space.empty() || space.size() > kMaxNamespaceChars || !IsLower(space.front())) {
    *error = std::format("\"{}\": the namespace must be 1 to {} characters starting with a lower case letter", key, kMaxNamespaceChars);
    return false;
  }
  for (const char c : space) {
    if (!IsLower(c) && !IsDigit(c) && c != '_') {
      *error = std::format("\"{}\": the namespace may hold only a to z, 0 to 9 and _", key);
      return false;
    }
  }
  if (rest.empty() || rest.size() > kMaxNameChars) {
    *error = std::format("\"{}\": the name must be 1 to {} characters", key, kMaxNameChars);
    return false;
  }
  for (const char c : rest) {
    if (!IsLetter(c) && !IsDigit(c) && c != '_') {
      *error = std::format("\"{}\": the name may hold only letters, digits and _", key);
      return false;
    }
  }
  *nameSpace = space;
  *name = rest;
  return true;
}

Table::Table() {
  BuildBase();
  Index();
}

void Table::BuildBase() {
  infos_.assign(static_cast<size_t>(kBaseEnd), TagInfo{});
  const char* const* names = support::supportPinataTagNames();
  for (int32_t tag = kNullTag; tag < kBaseEnd; ++tag) {
    TagInfo& info = infos_[static_cast<size_t>(tag)];
    info.key = std::format("{}:{}", kBaseNamespace, names[tag - 1]);
    info.tagClass = BaseClassOf(tag);
    if (tag != kNullTag) {
      const std::string_view shortName = BaseShortName(names[tag - 1]);
      info.sour = shortName.find("pest") != std::string_view::npos;
      info.region = BaseRegion(shortName);
    }
  }
}

bool Table::Build(std::span<const ModTag> modTags, std::string* error) {
  std::vector<const ModTag*> sorted;
  sorted.reserve(modTags.size());
  for (const ModTag& tag : modTags) {
    std::string_view space;
    std::string_view name;
    if (!ParseKey(tag.key, &space, &name, error)) {
      return false;
    }
    if (space == kBaseNamespace) {
      *error = std::format("\"{}\": the namespace {} is the base game's", tag.key, kBaseNamespace);
      return false;
    }
    if (tag.tagClass < 0 || tag.tagClass >= support::kTagClassCount) {
      *error = std::format("\"{}\": class {} is no tag class", tag.key, tag.tagClass);
      return false;
    }
    if (tag.base != kNoTag && (tag.base <= support::supportPinataTagClassFirstTag(tag.tagClass) || tag.base >= support::supportPinataTagClassLastTag(tag.tagClass))) {
      *error = std::format("\"{}\": its base {} is no tag of the game in class {}", tag.key, tag.base, tag.tagClass);
      return false;
    }
    sorted.push_back(&tag);
  }
  if (sorted.size() > static_cast<size_t>(kMaxEnd - kFirstModTag)) {
    *error = std::format("{} mod tags are more than the {} there are ids for", sorted.size(), kMaxEnd - kFirstModTag);
    return false;
  }
  std::sort(sorted.begin(), sorted.end(), [](const ModTag* a, const ModTag* b) { return a->key < b->key; });
  for (size_t i = 1; i < sorted.size(); ++i) {
    if (sorted[i]->key == sorted[i - 1]->key) {
      *error = std::format("\"{}\" is given twice", sorted[i]->key);
      return false;
    }
  }

  BuildBase();
  if (!sorted.empty()) {
    infos_.emplace_back();  // the sentinel's slot
    for (const ModTag* tag : sorted) {
      infos_.push_back({.key = tag->key, .tagClass = tag->tagClass, .mod = tag->mod, .base = tag->base, .sour = tag->sour, .region = tag->region, .token = MakeToken(tag->key), .groups = tag->groups});
    }
  }
  Index();
  return true;
}

void Table::Index() {
  classTags_.assign(kClassSlots, {});
  for (int32_t tagClass = 0; tagClass < support::kTagClassCount; ++tagClass) {
    const int32_t first = support::supportPinataTagClassFirstTag(tagClass);
    const int32_t last = support::supportPinataTagClassLastTag(tagClass);
    for (int32_t tag = first + 1; tag < last; ++tag) {
      classTags_[static_cast<size_t>(tagClass)].push_back(tag);
    }
  }
  for (int32_t tag = kFirstModTag; tag < End(); ++tag) {
    classTags_[static_cast<size_t>(infos_[static_cast<size_t>(tag)].tagClass)].push_back(tag);
  }

  speciesTags_ = classTags_[kClassAnimal];
  for (TagInfo& info : infos_) {
    info.species = -1;
    info.place = -1;
  }
  for (const std::vector<int32_t>& classTags : classTags_) {
    for (size_t place = 0; place < classTags.size(); ++place) {
      infos_[static_cast<size_t>(classTags[place])].place = static_cast<int32_t>(place);
    }
  }
  for (size_t species = 0; species < speciesTags_.size(); ++species) {
    infos_[static_cast<size_t>(speciesTags_[species])].species = static_cast<int32_t>(species);
  }

  byKey_.clear();
  byKey_.reserve(infos_.size());
  for (int32_t tag = kNullTag; tag < End(); ++tag) {
    if (tag != kSentinel) {
      byKey_.push_back(tag);
    }
  }
  std::sort(byKey_.begin(), byKey_.end(), [this](int32_t a, int32_t b) { return infos_[static_cast<size_t>(a)].key < infos_[static_cast<size_t>(b)].key; });
  count_ = static_cast<uint32_t>(byKey_.size());
  hash_ = HashInfos(infos_);
}

int32_t Table::Find(std::string_view key) const {
  const auto at = std::lower_bound(byKey_.begin(), byKey_.end(), key, [this](int32_t tag, std::string_view wanted) { return std::string_view(infos_[static_cast<size_t>(tag)].key) < wanted; });
  return at != byKey_.end() && infos_[static_cast<size_t>(*at)].key == key ? *at : kNoTag;
}

const TagInfo& Table::Info(int32_t tag) const {
  return IsTag(tag) ? infos_[static_cast<size_t>(tag)] : EmptyInfo();
}

std::span<const int32_t> Table::ClassTags(int32_t tagClass) const {
  if (tagClass < 0 || static_cast<uint32_t>(tagClass) >= kClassSlots) {
    return {};
  }
  return classTags_[static_cast<size_t>(tagClass)];
}

namespace {

struct Registry {
  Table table;
  bool modsTaken = false;
};

Registry& State() {
  static Registry registry;
  return registry;
}

// The registry's table, reached through a pointer once made: the game asks it in its tick loops, where a function
// local static's guard would be paid on every call.
std::atomic<const Table*> gFrozen{nullptr};

const Table& Frozen() {
  const Table* table = gFrozen.load(std::memory_order_acquire);
  if (table == nullptr) [[unlikely]] {
    table = &State().table;
    gFrozen.store(table, std::memory_order_release);
  }
  return *table;
}

}  // namespace

bool Freeze(std::span<const ModTag> modTags, std::string* error) {
  Registry& registry = State();
  if (registry.modsTaken) {
    *error = "the tag registry is frozen already";
    return false;
  }
  registry.modsTaken = true;
  return registry.table.Build(modTags, error);
}

int32_t End() {
  return Frozen().End();
}

uint32_t Count() {
  return Frozen().Count();
}

bool IsTag(int32_t tag) {
  return Frozen().IsTag(tag);
}

int32_t Find(std::string_view key) {
  return Frozen().Find(key);
}

const TagInfo& Info(int32_t tag) {
  return Frozen().Info(tag);
}

uint32_t SpeciesCount() {
  return Frozen().SpeciesCount();
}

int32_t SpeciesTag(uint32_t species) {
  return Frozen().SpeciesTag(species);
}

int32_t SpeciesOf(int32_t tag) {
  return Frozen().Info(tag).species;
}

std::span<const int32_t> ClassTags(int32_t tagClass) {
  return Frozen().ClassTags(tagClass);
}

std::span<const int32_t> ClassModTags(int32_t tagClass) {
  const std::span<const int32_t> all = ClassTags(tagClass);
  if (End() == kBaseEnd) {
    return {};
  }
  return all.subspan(static_cast<size_t>(std::lower_bound(all.begin(), all.end(), kFirstModTag) - all.begin()));
}

const char* Name(int32_t tag) {
  const std::string& key = Info(tag).key;
  return key.c_str() + key.find(':') + 1;  // no colon in an empty key: npos + 1 is its start
}

const std::string& Token(int32_t tag) {
  return Info(tag).token;
}

int32_t FindModTagByName(std::string_view name) {
  int32_t byNameAlone = kNoTag;
  uint32_t withName = 0;
  for (int32_t tag = kFirstModTag; tag < End(); ++tag) {
    const std::string_view own = Name(tag);
    if (SameName(name, Info(tag).key) || SameName(name, std::string(own.substr(0, own.rfind('_') + 1)) + Token(tag))) {
      return tag;
    }
    if (SameName(name, own)) {
      byNameAlone = tag;
      ++withName;
    }
  }
  return withName == 1 ? byNameAlone : kNoTag;
}

int32_t ModBaseOf(int32_t tag) {
  const int32_t base = Info(tag).base;
  return base != kNoTag ? base : tag;
}

bool IsSour(int32_t tag) {
  return Info(tag).sour;
}

Region RegionOf(int32_t tag) {
  return Info(tag).region;
}

uint32_t Hash() {
  return Frozen().Hash();
}

}  // namespace detip::native::tags
