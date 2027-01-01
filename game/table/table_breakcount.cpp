// table_breakcount, native: how many hits of each impact type break each pinata, from the break value assets.

#include "game/table/table.h"

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kBreakValueName = "tableanimalbreakvalue_multi";

constexpr uint32_t kImpactTypes = kBreakImpactTypes;
constexpr uint32_t kRowSize = 4 + kImpactTypes * 4;  // the tag, then the attempts of each impact type

// meAddAssetInToTable(table, aid): the rows of one break value asset (a tableBreakValuesAsset_s) appended to the
// table: the tag, then the hits of each impact type.
void meAddAssetInToTable(tableBreakCount_s* table, const char* aid) {
  const auto* const asset = static_cast<const tableBreakValuesAsset_s*>(asset::assetManOpen(aid));
  for (const tableBreakValuesRow_s& row : asset->rows) {
    uint8_t* const block = ListInsert(&table->list);
    Write<int32_t>(block, row.tag);
    for (uint32_t impact = 0; impact < kImpactTypes; ++impact) {
      Write<int32_t>(block + 4 + impact * 4, row.hits[impact]);
    }
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A7FF8, meAddAssetInToTable);

}  // namespace

// meBinarySearchList(block, key): the search function the tables find a tag with: 0 when block has the tag, 1 to look
// lower, 2 to look higher (proposed name, after the beta's identical meBinarySearchList; the retail build keeps this
// copy among the table code).
int32_t meBinarySearchList(void* block, void* key) {
  const int32_t tag = Read<int32_t>(static_cast<const uint8_t*>(block));
  const int32_t wanted = Read<int32_t>(static_cast<const uint8_t*>(key));
  if (tag > wanted) {
    return 1;
  }
  if (tag < wanted) {
    return 2;
  }
  return 0;
}
DETIP_NATIVE(sub_825A7D80, meBinarySearchList);

// tableBreakCountInit(table): the break count table built from every break value asset and sorted by tag.
void tableBreakCountInit(tableBreakCount_s* table) {
  char assetTag[kAidTextSize];
  game::gameAssetRefGetAidString(kBreakValueName, assetTag);
  assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(array, assetTag);
  const uint32_t count = array->aidList.listSize;
  table->numEntries = 0;
  table->list = ds::dsListAllocX(kRowSize, 600);
  for (uint32_t i = 0; i < count; ++i) {
    meAddAssetInToTable(table, AidAt(array, i));
  }
  SortByTag(table->list.get());
  AssetIdArrayFree(array);
}
DETIP_NATIVE(sub_825A7DA8, tableBreakCountInit);

// tableBreakCountGetBreakAttempts(table, tag, impactType): the hits of impactType (1 based) that break the pinata of
// tag, from its row (a mod tag without one: the row of the tag it is modelled on) or the default row; 0 for a table
// without a list. Without either row the original reads guest address impactType * 4; here that gives 0.
uint32_t tableBreakCountGetBreakAttempts(const tableBreakCount_s* table, int32_t tag, int32_t impactType) {
  if (!table->list) {
    return 0;
  }
  const uint8_t* found = tags::FindOwnOrBase(tag, [table](int32_t key) { return FindListRow(table->list, &key); });
  if (found == nullptr) {
    int32_t defaultKey = kDefaultTag;
    found = FindListRow(table->list, &defaultKey);
  }
  if (found == nullptr) {
    return 0;
  }
  return Read<uint32_t>(found + impactType * 4);
}
DETIP_NATIVE(sub_825A7F38, tableBreakCountGetBreakAttempts);

}  // namespace detip::native::table
