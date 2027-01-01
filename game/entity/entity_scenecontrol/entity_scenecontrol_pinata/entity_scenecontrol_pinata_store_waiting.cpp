// entity_scenecontrol_pinata_store_waiting, native only: the store's items of mods that are missing. See the header.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_waiting.h"

#include <cstring>
#include <utility>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/tags/tags.h"
#include "game/tags/tags_bytes.h"
#include "game/tags/tags_save.h"
#include "platform/platform_log.h"

namespace detip::native::entity::scenecontrol {

using namespace tags::bytes;

namespace {

constexpr const char* kWaitingName = "waitingItems";
constexpr uint32_t kWaitingStructure = 6023;

void PutItem(std::vector<uint8_t>& bytes, const StoreWaitingItem& item) {
  Put32(bytes, static_cast<uint32_t>(item.slotClass));
  PutKey(bytes, item.missing);
  tags::AppendKeptTag(bytes, item.tag);
  tags::AppendKeptTag(bytes, item.tagBefore);
  Put32(bytes, item.specialFlags);
  Put32(bytes, static_cast<uint32_t>(item.saleValue));
  PutBlock(bytes, item.data);
  tags::AppendRawTags(bytes, item.tags);
}

bool GetSigned(const uint8_t*& at, const uint8_t* end, int32_t* value) {
  uint32_t word = 0;
  const bool read = Get32(at, end, &word);
  *value = static_cast<int32_t>(word);
  return read;
}

bool GetItem(const uint8_t*& at, const uint8_t* end, StoreWaitingItem* item) {
  return GetSigned(at, end, &item->slotClass) && GetKey(at, end, &item->missing) && tags::ReadKeptTag(at, end, &item->tag) && tags::ReadKeptTag(at, end, &item->tagBefore) && Get32(at, end, &item->specialFlags) && GetSigned(at, end, &item->saleValue) && GetBlock(at, end, &item->data) && tags::ReadRawTags(at, end, &item->tags);
}

}  // namespace

void StoreWaiting::SetAside(entitySceneControlPinataStoreItem_s* item, std::string missing, const tags::RawTags& tags) {
  StoreWaitingItem waiting;
  waiting.missing = std::move(missing);
  // A missing own tag was read as the free item's.
  waiting.tag = item->tag == kStoreItemFree ? tags::KeptTag{waiting.missing, tags::kNoTag} : tags::KeepTag(item->tag);
  waiting.tagBefore = tags::KeepTag(item->tagBeforeTransmute);
  waiting.specialFlags = item->specialFlags;
  waiting.saleValue = item->saleValue;
  if (item->data != nullptr) {
    waiting.data.assign(item->data.get(), item->data.get() + item->sizeInBytes);
    gl::glMemFree(item->data.get());
  }
  waiting.tags = tags;
  platform::LogInfo("tags: a packed {} in the store waits: its mod is missing", waiting.missing);
  items_.push_back(std::move(waiting));
  *item = {};
  item->tag = kStoreItemFree;
}

uint32_t StoreWaiting::StampClass(int32_t slotClass) {
  const uint32_t added = static_cast<uint32_t>(items_.size() - stamped_);
  for (; stamped_ < items_.size(); ++stamped_) {
    items_[stamped_].slotClass = slotClass;
  }
  return added;
}

void StoreWaiting::Serialise(serialise::serialiseStream_s* stream) {
  std::vector<uint8_t> bytes;
  if (!items_.empty()) {
    Put32(bytes, static_cast<uint32_t>(items_.size()));
    for (const StoreWaitingItem& item : items_) {
      PutItem(bytes, item);
    }
  }
  serialise::RWOptionalBytes(stream, &bytes, kWaitingName, kWaitingStructure);
  if (stream->streamType != serialise::kStreamRead || bytes.empty()) {
    return;
  }
  const uint8_t* at = bytes.data();
  const uint8_t* const end = at + bytes.size();
  uint32_t count = 0;
  bool read = Get32(at, end, &count);
  for (uint32_t i = 0; read && i < count; ++i) {
    StoreWaitingItem item;
    read = GetItem(at, end, &item);
    if (read) {
      items_.push_back(std::move(item));
    }
  }
  stamped_ = items_.size();
  if (!read) {
    platform::LogWarn("tags: the save's list of store items waiting for their mods is damaged; {} of them were read", items_.size());
  }
}

std::vector<StoreWaitingItem> StoreWaiting::TakeReturned(int32_t slotClass, uint32_t room) {
  std::vector<StoreWaitingItem> returned;
  std::vector<StoreWaitingItem> waiting;
  for (StoreWaitingItem& item : items_) {
    const bool back = item.slotClass == slotClass && tags::MissingOwnKey(item.tags).empty();
    if (back && returned.size() < room) {
      returned.push_back(std::move(item));
      continue;
    }
    if (back) {
      platform::LogInfo("tags: a packed {} waits on: the store's shelf for it is full", item.missing);
    }
    waiting.push_back(std::move(item));
  }
  items_ = std::move(waiting);
  stamped_ = items_.size();
  return returned;
}

StoreWaiting& GardenStoreWaiting() {
  static StoreWaiting waiting;
  return waiting;
}

void StorePutBack(entitySceneControlPinataStoreItem_s* item, const StoreWaitingItem& waiting) {
  item->tag = tags::TagNow(waiting.tag);
  item->specialFlags = waiting.specialFlags;
  item->saleValue = waiting.saleValue;
  item->tagBeforeTransmute = tags::TagNow(waiting.tagBefore);
  item->sizeInBytes = static_cast<uint32_t>(waiting.data.size());
  item->data = nullptr;
  if (!waiting.data.empty()) {
    auto* const data = static_cast<uint8_t*>(gl::glMemAlloc(item->sizeInBytes));
    std::memcpy(data, waiting.data.data(), waiting.data.size());
    tags::RestorePacked(data, item->sizeInBytes, waiting.tags);
    item->data = data;
  }
  platform::LogInfo("tags: a packed {} is back in the store", waiting.missing);
}

}  // namespace detip::native::entity::scenecontrol
