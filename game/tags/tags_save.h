#pragma once

// tags_save, native only: pinata tags in saves by key (docs/native_tags.md 3.5). Every serialised tag field goes through
// serialise::RWTag, which writes the tag as a tag node (kNodeTag) holding its id and notes the id in the save's
// dictionary; the save then names each id by its key. A load maps the saved ids through that dictionary to the ids the
// registry gives the same keys now, so nothing stored keeps a number that depends on the set of mods. A key the
// registry lacks (its mod is missing) reads as the null tag in passing, and makes the object it is the identity of
// dormant (tags_dormant.h).
//
// The garden's save writes its dictionary at the root ("tagDictionary"); the profile appends it with the mod stats
// after its own data (AppendProfileSection). A save made before the dictionary loads with every id as it was (the
// base game's ids never moved).

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/serialise/serialise_types.h"

namespace detip::native::tags {

// How a saved tag is used: an object's own tag (it cannot be made without it) or a tag it only refers to.
enum class TagRole : uint8_t { kReference, kIdentity };

// A dictionary entry: an id as the save wrote it and the key it stands for.
struct DictionaryEntry {
  int32_t id = 0;
  std::string key;
};

// The tags a save writes. A registry tag keeps its id; a key the registry lacks (a dormant object's, kept for a
// missing mod) gets a save local id from kFirstLocalId on, which only that save's dictionary names.
class SaveDictionary {
 public:
  static constexpr int32_t kFirstLocalId = 0x7F000000;

  void Note(int32_t id);
  int32_t IdOfKey(const std::string& key);
  std::vector<DictionaryEntry> Entries() const;

 private:
  std::map<int32_t, std::string> keys_;
  std::map<std::string, int32_t, std::less<>> localIds_;
  int32_t nextLocal_ = kFirstLocalId;
};

// What a load maps saved ids through. A legacy load (a save without a dictionary) keeps every id.
class LoadDictionary {
 public:
  LoadDictionary() = default;
  explicit LoadDictionary(const std::vector<DictionaryEntry>& entries);

  bool Legacy() const { return legacy_; }
  // The registry id of a saved value: the value itself when the dictionary does not name it (no tag, or a legacy
  // save); for a key the registry lacks, the null tag with *missing set.
  int32_t Map(int32_t saved, bool* missing) const;
  // The key of a saved value, empty when the dictionary does not name it and it is no registry tag.
  std::string KeyOf(int32_t saved) const;
  // Whether the save names a tag that is not the base game's.
  bool NamesModTags() const;
  // The keys of this load the registry lacks.
  std::vector<std::string> MissingKeys() const;

 private:
  struct Mapped {
    std::string key;
    int32_t id = 0;  // kNoTag for a key the registry lacks
  };
  std::map<int32_t, Mapped> byId_;
  bool legacy_ = true;
};

// The save or load the serialisers write to or read from now: set for the length of a save's or load's stages by
// the code that runs them (the garden's manager, the profile). The innermost scope counts.
class ScopedSave {
 public:
  explicit ScopedSave(SaveDictionary* dictionary);
  ~ScopedSave();
  ScopedSave(const ScopedSave&) = delete;
  ScopedSave& operator=(const ScopedSave&) = delete;

 private:
  SaveDictionary* outer_;
};

class ScopedLoad {
 public:
  explicit ScopedLoad(const LoadDictionary* dictionary);
  ~ScopedLoad();
  ScopedLoad(const ScopedLoad&) = delete;
  ScopedLoad& operator=(const ScopedLoad&) = delete;

 private:
  const LoadDictionary* outer_;
};

SaveDictionary* CurrentSave();
const LoadDictionary* CurrentLoad();

// The garden save's dictionary: written as a structure at the save's root, read from a load's tree before any object
// is (false when the save has none: a legacy save).
void WriteDictionary(serialise::serialiseStream_s* stream, const SaveDictionary& dictionary);
bool ReadDictionary(serialise::serialiseTreeNode_s* root, std::vector<DictionaryEntry>* entries);

// The auto stats of mod tags (docs/native_tags.md 3.5): the base game's stats keep their bit arrays; a mod tag's are
// kept here by its key and the auto stat's base stat. Entries of a key the registry lacks are kept as they are and
// written back, so they are there when the mod returns. pinatascript_player_stat_mods.h keeps one of these beside each
// bit array of a player's stats.
class ModStats {
 public:
  uint32_t Get(std::string_view key, uint32_t stat) const;
  void Set(std::string_view key, uint32_t stat, uint32_t value);
  void Clear() { values_.clear(); }
  size_t Size() const { return values_.size(); }
  bool Empty() const { return values_.empty(); }

  void AppendTo(std::vector<uint8_t>& bytes) const;
  bool ReadFrom(const uint8_t*& at, const uint8_t* end);

 private:
  std::map<std::pair<std::string, uint32_t>, uint32_t, std::less<>> values_;
};

// The mod stats on their way between the profile's section and the local player's stats: a save's profile components
// fill them before AppendProfileSection writes them, a load's take them after ReadProfileSection has read them.
ModStats& ProfileModStats();

// Mod stats saved as an optional structure inside the one being serialised: written only when there are any, so a save
// without mods has the same bytes as before, and empty after reading a save without them or with damaged ones.
void RWModStats(serialise::serialiseStream_s* stream, ModStats* stats);

// What the profile's description (desc_tags.h) and its delivered crates (game_digitalobjects_tags.h) keep of the mod
// tags in their bytes; both empty for a profile no mod's thing is in.
struct ProfileRawTags {
  std::vector<uint8_t> description;
  std::vector<uint8_t> crates;

  bool Empty() const { return description.empty() && crates.empty(); }
};

// The profile's native section, appended after the guest's profile data: the profile's tag dictionary, the mod stats
// and, when there are any, the raw tags, then its size and a mark, so a reader finds it from the end.
// ReadProfileSection gives the dictionary of a profile's bytes (legacy when there is no section), fills the mod stats
// from it and gives the raw tags.
void AppendProfileSection(std::vector<uint8_t>& bytes, const SaveDictionary& dictionary, const ProfileRawTags& raw = {});
LoadDictionary ReadProfileSection(const uint8_t* data, uint32_t size, ProfileRawTags* raw = nullptr);

// For tests (a mod taken away): keys every load from now on treats as missing, comma separated. False when a key is
// refused.
bool ForgetKeys(std::string_view list);
bool IsForgotten(std::string_view key);

}  // namespace detip::native::tags

namespace detip::native::serialise {

// A pinata tag field (docs/native_tags.md 3.5): the id written as a tag node and noted in the save's dictionary; read
// back as the id its key has now. A field holding a value that is no tag (0, -1, the sentinel 2,260, 32000) is saved
// and read as it is. The stream's success is the read's or write's, as RWInt leaves it.
int32_t RWTag(serialiseStream_s* stream, int32_t* tag, const char* name, tags::TagRole role = tags::TagRole::kReference);
int32_t RWTag(serialiseStream_s* stream, uint32_t* tag, const char* name, tags::TagRole role = tags::TagRole::kReference);

// The same, the stream's success left as it was (RWIntLeaveSuccess's callers).
int32_t RWTagLeaveSuccess(serialiseStream_s* stream, int32_t* tag, const char* name, tags::TagRole role = tags::TagRole::kReference);
int32_t RWTagLeaveSuccess(serialiseStream_s* stream, uint32_t* tag, const char* name, tags::TagRole role = tags::TagRole::kReference);

// Bytes a mod's things need in a save, as an optional structure inside the one being serialised: written only when there
// are any, so a save without mods stays as it was; empty after reading a save without them or with damaged ones.
void RWOptionalBytes(serialiseStream_s* stream, std::vector<uint8_t>* bytes, const char* name, uint32_t structureType);

}  // namespace detip::native::serialise
