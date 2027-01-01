// db_callout_asset, native: callout assets, a block of records whose Null record, the last, links to another asset.

#include "game/db/db.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"

namespace detip::native::db {

namespace {

// The block's Null record, its last: the records follow each other in the block until one of type Null.
dbCallout_s* LastRecord(dbCallout_CommonAndSize_s* asset) {
  dbCallout_s* record = dbCalloutRecord(asset);
  while (record->common.calloutDb != kCalloutNull) {
    ++record;
  }
  return record;
}

}  // namespace

// dbCalloutAsset_meInitAsset(asset): the callout asset the Null record names (aidCalloutLink) opened, its first record
// kept as the record's calloutLink (null without an aid). Returns 1.
int32_t dbCalloutAsset_meInitAsset(dbCallout_CommonAndSize_s* asset) {
  dbCallout_s* record = LastRecord(asset);
  const uint8_t* const aid = record->extra.null.aidCalloutLink;
  uint64_t value;
  std::memcpy(&value, aid, sizeof(value));
  void* data = nullptr;
  if (value != 0) {
    data = asset::assetManOpen_821D1CD0(aid);
  }
  record->calloutLink = static_cast<const dbCallout_s*>(data);
  return 1;
}
DETIP_NATIVE(sub_821FA5B0, dbCalloutAsset_meInitAsset);

// dbCalloutAsset_meReleaseAsset(asset): the asset opened by meInitAsset closed and forgotten.
void dbCalloutAsset_meReleaseAsset(dbCallout_CommonAndSize_s* asset) {
  dbCallout_s* record = LastRecord(asset);
  const dbCallout_s* data = record->calloutLink;
  if (data == nullptr) {
    return;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  record->calloutLink = nullptr;
}
DETIP_NATIVE(sub_821FA638, dbCalloutAsset_meReleaseAsset);

}  // namespace detip::native::db
