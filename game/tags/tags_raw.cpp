// tags_raw, native only: the pinata tags inside bytes a save keeps whole (docs/native_tags.md 3.9). See tags_raw.h.

#include "game/tags/tags_raw.h"

#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/tags/tags.h"
#include "game/tags/tags_bytes.h"
#include "game/tags/tags_save.h"
#include "platform/platform_log.h"

namespace detip::native::tags {

namespace {

constexpr const char* kRawTagsName = "rawTags";
constexpr uint32_t kRawTagsStructure = 6022;

// The empty accessory slot (pinataactorAccessory's tag for none).
constexpr int32_t kEmptyAccessory = 1903;

// The mod tags an unpacking has read so far, while PackedTags runs one.
thread_local RawTags* gTrace = nullptr;
thread_local bool gLastTraced = false;

int32_t IdOrNone(const RawTag& tag) {
  const int32_t id = IdNow(tag.key);
  if (id != kNoTag) {
    return id;
  }
  return tag.role == RawRole::kAccessory ? kEmptyAccessory : kNullTag;
}

}  // namespace

int32_t IdNow(std::string_view key) {
  return IsForgotten(key) ? kNoTag : Find(key);
}

KeptTag KeepTag(int32_t tag) {
  return tag >= kFirstModTag && IsTag(tag) ? KeptTag{Info(tag).key, kNoTag} : KeptTag{{}, tag};
}

int32_t TagNow(const KeptTag& kept) {
  if (kept.key.empty()) {
    return kept.id;
  }
  const int32_t id = IdNow(kept.key);
  return id != kNoTag ? id : kNullTag;
}

bool AnyModTags() {
  return End() > kFirstModTag;
}

std::string MissingOwnKey(const RawTags& tags) {
  for (const RawTag& tag : tags) {
    if (tag.role == RawRole::kOwn && IdNow(tag.key) == kNoTag) {
      return tag.key;
    }
  }
  return {};
}

void NoteWord(RawTags* tags, const uint8_t* bytes, uint32_t at, RawRole role) {
  int32_t tag = 0;
  std::memcpy(&tag, bytes + at, sizeof(tag));
  if (tag >= kFirstModTag && IsTag(tag)) {
    tags->push_back(RawTag{at, role, Info(tag).key});
  }
}

void RestoreWords(uint8_t* bytes, size_t size, const RawTags& tags) {
  for (const RawTag& tag : tags) {
    const int32_t id = IdOrNone(tag);
    if (size >= sizeof(id) && tag.at <= size - sizeof(id)) {
      std::memcpy(bytes + tag.at, &id, sizeof(id));
    }
  }
}

RawTags PackedTags(const uint8_t* message, uint32_t startBit) {
  RawTags found;
  if (!AnyModTags() || message == nullptr) {
    return found;
  }
  RawTags* const outer = gTrace;
  gTrace = &found;
  gLastTraced = false;
  uint32_t bit = startBit;
  gl::glMemFree(obj::objNetSyncUnpackDOV2CreateParams(message, &bit, nullptr));
  gTrace = outer;
  return found;
}

void RestorePacked(uint8_t* message, size_t size, const RawTags& tags) {
  for (const RawTag& tag : tags) {
    if (tag.at + net::kTagEntryBits <= size * 8) {
      net::netPackTagTo(message, IdOrNone(tag), tag.at);
    }
  }
}

void TracePackedTag(uint32_t bit, int32_t tag) {
  if (gTrace == nullptr) {
    return;
  }
  gLastTraced = tag >= kFirstModTag && IsTag(tag);
  if (gLastTraced) {
    gTrace->push_back(RawTag{bit, RawRole::kReference, Info(tag).key});
  }
}

void TracePackedOwnTag() {
  if (gTrace != nullptr && gLastTraced) {
    gTrace->back().role = RawRole::kOwn;
  }
}

void AppendKeptTag(std::vector<uint8_t>& bytes, const KeptTag& tag) {
  bytes::PutKey(bytes, tag.key);
  bytes::Put32(bytes, static_cast<uint32_t>(tag.id));
}

bool ReadKeptTag(const uint8_t*& at, const uint8_t* end, KeptTag* tag) {
  uint32_t id = 0;
  const bool read = bytes::GetKey(at, end, &tag->key) && bytes::Get32(at, end, &id);
  tag->id = static_cast<int32_t>(id);
  return read;
}

void AppendRawTags(std::vector<uint8_t>& bytes, const RawTags& tags) {
  bytes::Put32(bytes, static_cast<uint32_t>(tags.size()));
  for (const RawTag& tag : tags) {
    bytes::Put32(bytes, tag.at);
    bytes::Put32(bytes, static_cast<uint32_t>(tag.role));
    bytes::PutKey(bytes, tag.key);
  }
}

bool ReadRawTags(const uint8_t*& at, const uint8_t* end, RawTags* tags) {
  tags->clear();
  uint32_t count = 0;
  if (!bytes::Get32(at, end, &count)) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    RawTag tag;
    uint32_t role = 0;
    if (!bytes::Get32(at, end, &tag.at) || !bytes::Get32(at, end, &role) || !bytes::GetKey(at, end, &tag.key)) {
      return false;
    }
    tag.role = static_cast<RawRole>(role);
    tags->push_back(std::move(tag));
  }
  return true;
}

void RWRawTags(serialise::serialiseStream_s* stream, RawTags* tags) {
  std::vector<uint8_t> bytes;
  if (stream->streamType == serialise::kStreamWrite && !tags->empty()) {
    AppendRawTags(bytes, *tags);
  }
  serialise::RWOptionalBytes(stream, &bytes, kRawTagsName, kRawTagsStructure);
  if (stream->streamType != serialise::kStreamRead) {
    return;
  }
  tags->clear();
  const uint8_t* at = bytes.data();
  if (!bytes.empty() && !ReadRawTags(at, bytes.data() + bytes.size(), tags)) {
    platform::LogWarn("tags: the save's record of a block's mod tags is damaged; the block keeps the ids it was saved with");
    tags->clear();
  }
}

}  // namespace detip::native::tags
