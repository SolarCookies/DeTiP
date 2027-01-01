#pragma once

// entity_scenecontrol_pinata_store_waiting, native only: the store's items of mods that are missing (docs/native_tags.md
// 3.7). A load that meets an item whose own tag names a key the registry lacks sets it aside here with its keys: it
// takes no place in the store, every save writes it back, and the first load with the mod puts it into its slot again.
// An item whose slot is full by then waits on.

#include <cstdint>
#include <string>
#include <vector>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/serialise/serialise_types.h"
#include "game/tags/tags_raw.h"

namespace detip::native::entity::scenecontrol {

struct StoreWaitingItem {
  int32_t slotClass = 0;
  std::string missing;          // the key it waits for: its own tag's, or for an egg the species it hatches
  tags::KeptTag tag;            // its own
  tags::KeptTag tagBefore;      // what it was before a transmute
  uint32_t specialFlags = 0;
  int32_t saleValue = 0;
  std::vector<uint8_t> data;    // its packed create message
  tags::RawTags tags;           // the mod tags in it
};

class StoreWaiting {
 public:
  void Clear() { items_.clear(); }
  size_t Size() const { return items_.size(); }

  // An item just read set aside, its class unknown until the slot that holds it stamps it; the item is left free.
  void SetAside(entitySceneControlPinataStoreItem_s* item, std::string missing, const tags::RawTags& tags);
  // The slot's class given to the items set aside since the last call. How many there were.
  uint32_t StampClass(int32_t slotClass);

  // The items waiting, written into the store's structure when there are any, and read back.
  void Serialise(serialise::serialiseStream_s* stream);

  // The items of the class whose mod is back, taken out: at most `room` of them.
  std::vector<StoreWaitingItem> TakeReturned(int32_t slotClass, uint32_t room);

 private:
  std::vector<StoreWaitingItem> items_;
  size_t stamped_ = 0;
};

// The garden's store's.
StoreWaiting& GardenStoreWaiting();

// A waiting item put into a free one of the store, its tags the ids their keys have now.
void StorePutBack(entitySceneControlPinataStoreItem_s* item, const StoreWaitingItem& waiting);

}  // namespace detip::native::entity::scenecontrol
