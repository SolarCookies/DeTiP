// asset_list, native: the lists of assets (aidlist assets), read from their native record (assetList_s,
// asset_list_types.h) as the original read its run of aids ending in a zero aid.

#include "core/native.h"
#include "game/asset/asset_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::asset {

namespace {

// The zero aid that ended a list on the console. An empty list was that aid alone, so its first entry is this.
constexpr uint8_t kEndAid[kAidSize] = {};

}  // namespace

// assetListGetNextAid(list, aid): the item after aid in the list (the first item for a null aid), or null at the end,
// when aid is not in the list, or with no list. Items are found by value, the first equal one, so a list naming an aid
// twice gives the item after its first place each time (a walk through it never ends, as on the console). An empty
// list's first entry is the zero aid that ended it.
const uint8_t* assetListGetNextAid(const assetList_s* list, const uint8_t* aid) {
  if (list == nullptr) {
    return nullptr;
  }
  const std::vector<assetListItem_s>& items = list->items;
  if (aid == nullptr) {
    return items.empty() ? kEndAid : items.front().aid;
  }
  const uint64_t key = LoadAid(aid);
  for (size_t i = 0; i < items.size(); ++i) {
    if (LoadAid(items[i].aid) == key) {
      return i + 1 < items.size() ? items[i + 1].aid : nullptr;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821D1B50, assetListGetNextAid);

// assetList_Serialise(stream, list): the list's pointer. Returns 1.
int32_t assetList_Serialise(serialise::serialiseStream_s* stream, Ptr<const assetList_s>* list) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(Ptr<const assetList_s>)));
  serialise::RWPointer(stream, list, "listBase");
  return 1;
}
DETIP_NATIVE(sub_821D1BB8, assetList_Serialise);

}  // namespace detip::native::asset
