// tags_save, native only: pinata tags in saves by key (docs/native_tags.md 3.5). See tags_save.h.

#include "game/tags/tags_save.h"

#include <cstdlib>
#include <cstring>
#include <set>

#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "game/tags/tags_bytes.h"
#include "platform/platform_log.h"

namespace detip::native::tags {

using namespace bytes;

namespace {

// The dictionary's structure at a garden save's root, and the mod stats' beside the bit array they belong to. Both hold
// the bytes of their entries and the entries as one block.
constexpr const char* kDictionaryName = "tagDictionary";
constexpr uint32_t kDictionaryStructure = 6020;
constexpr const char* kModStatsName = "modStats";
constexpr uint32_t kModStatsStructure = 6021;
constexpr const char* kEntriesBytesName = "bytes";
constexpr const char* kEntriesName = "keys";

// The profile's section: its mark at the very end, after the section's size.
constexpr uint32_t kProfileSectionMark = 0x47545444u;  // "DTTG" read as a little endian word
constexpr uint32_t kProfileSectionVersion = 1;
constexpr uint32_t kProfileTrailerBytes = 8;

thread_local SaveDictionary* gCurrentSave = nullptr;
thread_local const LoadDictionary* gCurrentLoad = nullptr;

std::set<std::string, std::less<>>& Forgotten() {
  static std::set<std::string, std::less<>> keys;
  return keys;
}

// An environment variable's value, empty when it is not set.
std::string EnvironmentValue(const char* name) {
#ifdef _WIN32
  char* value = nullptr;
  size_t size = 0;
  if (_dupenv_s(&value, &size, name) != 0 || value == nullptr) {
    return {};
  }
  std::string text(value);
  std::free(value);
  return text;
#else
  const char* value = std::getenv(name);
  return value != nullptr ? std::string(value) : std::string();
#endif
}

// The test variable DETIP_TAGS_FORGET (keys, comma separated), taken once at the first load: a test run without a
// command line option of its own (docs/native_tags.md 9).
void TakeForgetVariable() {
  static const bool taken = [] {
    if (const std::string list = EnvironmentValue("DETIP_TAGS_FORGET"); !list.empty()) {
      ForgetKeys(list);
    }
    return true;
  }();
  static_cast<void>(taken);
}

std::vector<uint8_t> EncodeEntries(const std::vector<DictionaryEntry>& entries) {
  std::vector<uint8_t> bytes;
  Put32(bytes, static_cast<uint32_t>(entries.size()));
  for (const DictionaryEntry& entry : entries) {
    Put32(bytes, static_cast<uint32_t>(entry.id));
    PutKey(bytes, entry.key);
  }
  return bytes;
}

bool DecodeEntries(const uint8_t*& at, const uint8_t* end, std::vector<DictionaryEntry>* entries) {
  uint32_t count = 0;
  if (!Get32(at, end, &count)) {
    return false;
  }
  entries->clear();
  for (uint32_t i = 0; i < count; ++i) {
    DictionaryEntry entry;
    uint32_t id = 0;
    if (!Get32(at, end, &id) || !GetKey(at, end, &entry.key)) {
      return false;
    }
    entry.id = static_cast<int32_t>(id);
    entries->push_back(std::move(entry));
  }
  return true;
}

// Encoded entries, written as a structure's members and read back from its node.
struct EntriesBlock {
  std::vector<uint8_t> bytes;
};

int32_t EntriesBlock_Serialise(serialise::serialiseStream_s* stream, EntriesBlock* block) {
  uint32_t size = static_cast<uint32_t>(block->bytes.size());
  serialise::RWInt(stream, &size, kEntriesBytesName);
  serialise::RWBlock(stream, block->bytes.data(), size, kEntriesName);
  return 1;
}

bool ReadEntries(serialise::serialiseTreeNode_s* node, std::vector<uint8_t>* bytes) {
  uint32_t size = 0;
  if (serialise::serialiseTreeNodeGetInt(node->firstChild, kEntriesBytesName, &size, 0) == nullptr) {
    return false;
  }
  bytes->resize(size);
  return serialise::serialiseTreeNodeGetBlock(node->firstChild, kEntriesName, bytes->data(), size, 0) != nullptr;
}

}  // namespace

void SaveDictionary::Note(int32_t id) {
  if (IsTag(id) && !keys_.contains(id)) {
    keys_.emplace(id, Info(id).key);
  }
}

int32_t SaveDictionary::IdOfKey(const std::string& key) {
  const int32_t id = Find(key);
  if (id != kNoTag && !IsForgotten(key)) {
    Note(id);
    return id;
  }
  const auto found = localIds_.find(key);
  if (found != localIds_.end()) {
    return found->second;
  }
  const int32_t local = nextLocal_++;
  localIds_.emplace(key, local);
  keys_.emplace(local, key);
  return local;
}

std::vector<DictionaryEntry> SaveDictionary::Entries() const {
  std::vector<DictionaryEntry> entries;
  entries.reserve(keys_.size());
  for (const auto& [id, key] : keys_) {
    entries.push_back(DictionaryEntry{id, key});
  }
  return entries;
}

LoadDictionary::LoadDictionary(const std::vector<DictionaryEntry>& entries) : legacy_(false) {
  for (const DictionaryEntry& entry : entries) {
    const int32_t id = IsForgotten(entry.key) ? kNoTag : Find(entry.key);
    byId_[entry.id] = Mapped{entry.key, id};
  }
}

int32_t LoadDictionary::Map(int32_t saved, bool* missing) const {
  *missing = false;
  const auto found = byId_.find(saved);
  if (found == byId_.end()) {
    return saved;
  }
  if (found->second.id == kNoTag) {
    *missing = true;
    return kNullTag;
  }
  return found->second.id;
}

std::string LoadDictionary::KeyOf(int32_t saved) const {
  const auto found = byId_.find(saved);
  if (found != byId_.end()) {
    return found->second.key;
  }
  return legacy_ && IsTag(saved) ? Info(saved).key : std::string();
}

bool LoadDictionary::NamesModTags() const {
  return !byId_.empty() && byId_.rbegin()->first >= kFirstModTag;
}

std::vector<std::string> LoadDictionary::MissingKeys() const {
  std::vector<std::string> keys;
  for (const auto& [id, mapped] : byId_) {
    if (mapped.id == kNoTag) {
      keys.push_back(mapped.key);
    }
  }
  return keys;
}

ScopedSave::ScopedSave(SaveDictionary* dictionary) : outer_(gCurrentSave) {
  gCurrentSave = dictionary;
}

ScopedSave::~ScopedSave() {
  gCurrentSave = outer_;
}

ScopedLoad::ScopedLoad(const LoadDictionary* dictionary) : outer_(gCurrentLoad) {
  gCurrentLoad = dictionary;
}

ScopedLoad::~ScopedLoad() {
  gCurrentLoad = outer_;
}

SaveDictionary* CurrentSave() {
  return gCurrentSave;
}

const LoadDictionary* CurrentLoad() {
  return gCurrentLoad;
}

void WriteDictionary(serialise::serialiseStream_s* stream, const SaveDictionary& dictionary) {
  EntriesBlock block{EncodeEntries(dictionary.Entries())};
  serialise::RWStructure(stream, &block, kDictionaryName, kDictionaryStructure, 0, EntriesBlock_Serialise);
}

bool ReadDictionary(serialise::serialiseTreeNode_s* root, std::vector<DictionaryEntry>* entries) {
  if (root == nullptr) {
    return false;
  }
  serialise::serialiseTreeNode_s* const node = serialise::serialiseTreeNodeGetStructure(root->firstChild, static_cast<uint16_t>(kDictionaryStructure), kDictionaryName);
  std::vector<uint8_t> bytes;
  if (node == nullptr || !ReadEntries(node, &bytes)) {
    return false;
  }
  const uint8_t* at = bytes.data();
  if (!DecodeEntries(at, bytes.data() + bytes.size(), entries)) {
    platform::LogWarn("tags: the save's tag dictionary is damaged; its tags are read as the ids they were saved as");
    return false;
  }
  return true;
}

uint32_t ModStats::Get(std::string_view key, uint32_t stat) const {
  const auto found = values_.find(std::pair<std::string, uint32_t>(std::string(key), stat));
  return found != values_.end() ? found->second : 0u;
}

void ModStats::Set(std::string_view key, uint32_t stat, uint32_t value) {
  values_[std::pair<std::string, uint32_t>(std::string(key), stat)] = value;
}

void ModStats::AppendTo(std::vector<uint8_t>& bytes) const {
  Put32(bytes, static_cast<uint32_t>(values_.size()));
  for (const auto& [entry, value] : values_) {
    PutKey(bytes, entry.first);
    Put32(bytes, entry.second);
    Put32(bytes, value);
  }
}

bool ModStats::ReadFrom(const uint8_t*& at, const uint8_t* end) {
  values_.clear();
  uint32_t count = 0;
  if (!Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    std::string key;
    uint32_t stat = 0;
    uint32_t value = 0;
    if (!GetKey(at, end, &key) || !Get32(at, end, &stat) || !Get32(at, end, &value)) {
      return false;
    }
    values_[std::pair<std::string, uint32_t>(std::move(key), stat)] = value;
  }
  return true;
}

ModStats& ProfileModStats() {
  static ModStats stats;
  return stats;
}

void RWModStats(serialise::serialiseStream_s* stream, ModStats* stats) {
  std::vector<uint8_t> bytes;
  if (!stats->Empty()) {
    stats->AppendTo(bytes);
  }
  serialise::RWOptionalBytes(stream, &bytes, kModStatsName, kModStatsStructure);
  if (stream->streamType != serialise::kStreamRead) {
    return;
  }
  stats->Clear();
  const uint8_t* at = bytes.data();
  if (!bytes.empty() && !stats->ReadFrom(at, bytes.data() + bytes.size())) {
    platform::LogWarn("tags: the save's counts of mod tags are damaged; they start again from none");
    stats->Clear();
  }
}

void AppendProfileSection(std::vector<uint8_t>& bytes, const SaveDictionary& dictionary, const ProfileRawTags& raw) {
  const size_t start = bytes.size();
  Put32(bytes, kProfileSectionVersion);
  const std::vector<uint8_t> entries = EncodeEntries(dictionary.Entries());
  bytes.insert(bytes.end(), entries.begin(), entries.end());
  ProfileModStats().AppendTo(bytes);
  if (!raw.Empty()) {
    bytes::PutBlock(bytes, raw.description);
    bytes::PutBlock(bytes, raw.crates);
  }
  Put32(bytes, static_cast<uint32_t>(bytes.size() - start));
  Put32(bytes, kProfileSectionMark);
}

LoadDictionary ReadProfileSection(const uint8_t* data, uint32_t size, ProfileRawTags* raw) {
  ProfileModStats().Clear();
  if (size < kProfileTrailerBytes) {
    return LoadDictionary();
  }
  const uint8_t* trailer = data + size - kProfileTrailerBytes;
  uint32_t sectionBytes = 0;
  uint32_t mark = 0;
  Get32(trailer, data + size, &sectionBytes);
  Get32(trailer, data + size, &mark);
  if (mark != kProfileSectionMark || sectionBytes > size - kProfileTrailerBytes) {
    return LoadDictionary();
  }
  const uint8_t* at = data + size - kProfileTrailerBytes - sectionBytes;
  const uint8_t* const end = data + size - kProfileTrailerBytes;
  uint32_t version = 0;
  std::vector<DictionaryEntry> entries;
  if (!Get32(at, end, &version) || version != kProfileSectionVersion || !DecodeEntries(at, end, &entries) || !ProfileModStats().ReadFrom(at, end)) {
    platform::LogWarn("tags: the profile's tag section is damaged; its tags are read as the ids they were saved as");
    ProfileModStats().Clear();
    return LoadDictionary();
  }
  if (raw != nullptr && at != end && !(bytes::GetBlock(at, end, &raw->description) && bytes::GetBlock(at, end, &raw->crates))) {
    platform::LogWarn("tags: the profile's record of the mod tags in its bytes is damaged");
    *raw = ProfileRawTags();
  }
  return LoadDictionary(entries);
}

bool ForgetKeys(std::string_view list) {
  while (!list.empty()) {
    const size_t comma = list.find(',');
    const std::string_view key = list.substr(0, comma);
    std::string_view nameSpace;
    std::string_view name;
    std::string error;
    if (!ParseKey(key, &nameSpace, &name, &error)) {
      platform::LogWarn("tags: {}", error);
      return false;
    }
    Forgotten().emplace(key);
    platform::LogInfo("tags: loads treat {} as missing (a mod taken away, for tests)", key);
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  return true;
}

bool IsForgotten(std::string_view key) {
  TakeForgetVariable();
  const std::set<std::string, std::less<>>& keys = Forgotten();
  return !keys.empty() && keys.contains(key);
}

}  // namespace detip::native::tags

namespace detip::native::serialise {

namespace {

uint16_t NodeTypeOf(tags::TagRole role) {
  return role == tags::TagRole::kIdentity ? kNodeTagIdentity : kNodeTag;
}

int32_t ReadWriteTag(serialiseStream_s* stream, uint32_t* tag, const char* name, tags::TagRole role) {
  if (stream->streamType == kStreamWrite) {
    if (tags::SaveDictionary* save = tags::CurrentSave(); save != nullptr) {
      save->Note(static_cast<int32_t>(*tag));
    }
    return serialiseStreamWriteTagX(stream, *tag, name, NodeTypeOf(role));
  }
  if (stream->streamType != kStreamRead) {
    return 0;
  }
  const int32_t found = serialiseStreamReadTagX(stream, tag, name, NodeTypeOf(role));
  if (const tags::LoadDictionary* load = tags::CurrentLoad(); load != nullptr && found != 0) {
    bool missing = false;
    *tag = static_cast<uint32_t>(load->Map(static_cast<int32_t>(*tag), &missing));
  }
  return found;
}

}  // namespace

void RWOptionalBytes(serialiseStream_s* stream, std::vector<uint8_t>* bytes, const char* name, uint32_t structureType) {
  if (stream->streamType == kStreamWrite && !bytes->empty()) {
    tags::EntriesBlock block{*bytes};
    RWStructure(stream, &block, name, structureType, 0, tags::EntriesBlock_Serialise);
  }
  if (stream->streamType != kStreamRead) {
    return;
  }
  bytes->clear();
  serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, structureType, name, 1);
  if (node != nullptr && !tags::ReadEntries(node, bytes)) {
    platform::LogWarn("tags: the save's \"{}\" is damaged and left out", name);
    bytes->clear();
  }
}

int32_t RWTag(serialiseStream_s* stream, int32_t* tag, const char* name, tags::TagRole role) {
  return RWTag(stream, reinterpret_cast<uint32_t*>(tag), name, role);
}

int32_t RWTag(serialiseStream_s* stream, uint32_t* tag, const char* name, tags::TagRole role) {
  const uint32_t type = stream->streamType;
  if (type != kStreamRead && type != kStreamWrite) {
    return 0;
  }
  return RWResult(stream, ReadWriteTag(stream, tag, name, role));
}

int32_t RWTagLeaveSuccess(serialiseStream_s* stream, int32_t* tag, const char* name, tags::TagRole role) {
  return RWTagLeaveSuccess(stream, reinterpret_cast<uint32_t*>(tag), name, role);
}

int32_t RWTagLeaveSuccess(serialiseStream_s* stream, uint32_t* tag, const char* name, tags::TagRole role) {
  return ReadWriteTag(stream, tag, name, role);
}

}  // namespace detip::native::serialise
