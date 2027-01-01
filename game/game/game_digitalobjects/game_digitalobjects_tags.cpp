// game_digitalobjects_tags, native only: the mod tags in the delivered crates' data. See game_digitalobjects_tags.h.

#include "game/game/game_digitalobjects/game_digitalobjects_tags.h"

#include <cstring>
#include <map>
#include <string>

#include "game/tags/tags_bytes.h"
#include "game/tags/tags_raw.h"
#include "platform/platform_log.h"

namespace detip::native::game {

namespace {

struct Waiting {
  DeliveredCrate crate;
  tags::RawTags tags;
};

std::vector<Waiting>& WaitingCrates() {
  static std::vector<Waiting> waiting;
  return waiting;
}

void AppendWaiting(std::vector<uint8_t>& bytes, const Waiting& waiting) {
  std::vector<uint8_t> record(sizeof(waiting.crate.record));
  std::memcpy(record.data(), &waiting.crate.record, record.size());
  tags::bytes::PutBlock(bytes, record);
  tags::bytes::PutBlock(bytes, waiting.crate.data);
  tags::AppendRawTags(bytes, waiting.tags);
}

bool ReadWaiting(const uint8_t*& at, const uint8_t* end, Waiting* waiting) {
  std::vector<uint8_t> record;
  if (!tags::bytes::GetBlock(at, end, &record) || record.size() != sizeof(waiting->crate.record)) {
    return false;
  }
  std::memcpy(&waiting->crate.record, record.data(), record.size());
  return tags::bytes::GetBlock(at, end, &waiting->crate.data) && tags::ReadRawTags(at, end, &waiting->tags);
}

// What a profile kept: the tags of its crates by their index, and its waiting crates.
struct Kept {
  std::map<uint32_t, tags::RawTags> tagsOf;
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
    if (!ReadWaiting(at, end, &kept->waiting.emplace_back())) {
      return false;
    }
  }
  return true;
}

}  // namespace

std::vector<uint8_t> gameDigitalObjectsTagsSave() {
  std::vector<uint8_t> named;
  uint32_t count = 0;
  const ds::dsList2_s& crates = gameDigitalObjectsGetWorkspace()->crates;
  const auto* const first = reinterpret_cast<const support::supportPinataCrate_s*>(crates.base.get());
  const auto* const end = reinterpret_cast<const support::supportPinataCrate_s*>(crates.top.get());
  for (const support::supportPinataCrate_s* crate = first; crate < end; ++crate) {
    const tags::RawTags found = tags::PackedTags(crate->data, kDigitalObjectParamsBit);
    if (!found.empty()) {
      ++count;
      tags::bytes::Put32(named, static_cast<uint32_t>(crate - first));
      tags::AppendRawTags(named, found);
    }
  }
  const std::vector<Waiting>& waiting = WaitingCrates();
  if (count == 0 && waiting.empty()) {
    return {};
  }
  std::vector<uint8_t> bytes;
  tags::bytes::Put32(bytes, count);
  bytes.insert(bytes.end(), named.begin(), named.end());
  tags::bytes::Put32(bytes, static_cast<uint32_t>(waiting.size()));
  for (const Waiting& one : waiting) {
    AppendWaiting(bytes, one);
  }
  return bytes;
}

std::vector<DeliveredCrate> gameDigitalObjectsTagsLoad(std::vector<DeliveredCrate> crates, const std::vector<uint8_t>& saved) {
  gameDigitalObjectsTagsClear();
  Kept kept;
  if (!ReadKept(saved, &kept)) {
    platform::LogWarn("game: the profile's record of the mod tags in its delivered crates is damaged; the crates are read as they are");
    kept = Kept();
  }
  std::vector<Waiting> all;
  for (size_t i = 0; i < crates.size(); ++i) {
    const auto found = kept.tagsOf.find(static_cast<uint32_t>(i));
    all.push_back(Waiting{std::move(crates[i]), found != kept.tagsOf.end() ? std::move(found->second) : tags::RawTags()});
  }
  std::move(kept.waiting.begin(), kept.waiting.end(), std::back_inserter(all));

  std::vector<DeliveredCrate> deliver;
  for (Waiting& one : all) {
    const std::string missing = tags::MissingOwnKey(one.tags);
    if (!missing.empty()) {
      platform::LogInfo("game: a delivered crate waits: {} is missing", missing);
      WaitingCrates().push_back(std::move(one));
      continue;
    }
    tags::RestorePacked(one.crate.data.data(), one.crate.data.size(), one.tags);
    deliver.push_back(std::move(one.crate));
  }
  return deliver;
}

void gameDigitalObjectsTagsClear() {
  WaitingCrates().clear();
}

}  // namespace detip::native::game
