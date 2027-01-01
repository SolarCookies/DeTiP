// table_strategyweights, native: how strongly each pinata is drawn to each strategy, one table per strategy selector,
// from the strategy weights assets.

#include "game/table/table.h"

#include "game/table/table_support.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

// What each tableStrategyWeightsId_e is built from (the guest's table at 0x820D34B4): its strategy count and the
// asset name, for main, recreation, point to point, pest, sub garden and play.
struct StrategyWeightsSource {
  uint32_t numStrategies;
  const char* name;
};
constexpr StrategyWeightsSource kStrategyWeightsSources[] = {
    {189, "tablestrategyweightsmain_multi"},
    {10, "tablestrategyweightsrecreation_multi"},
    {4, "tablestrategyweightspointtopoint_multi"},
    {7, "tablestrategyweightspest_multi"},
    {2, "tablestrategyweightssubgarden_multi"},
    {3, "tablestrategyweightsplay_multi"},
};

// A weight that takes the first row's in a row after the first.
constexpr int32_t kUseFirstRow = -1;

// meAddAssetIntoRuntimeTable(list, aid, numStrategies, id): the rows of one strategy weights asset (a
// tableStrategyWeightsAsset_s) for pinatas in the game (and the default row, tag 1) appended to list, each with its
// first numStrategies weights cut to 16 bits (a weight the row lacks is 0). The retail build ignores id.
void meAddAssetIntoRuntimeTable(ds::dsList2_s* list, const char* aid, uint32_t numStrategies, [[maybe_unused]] int32_t id) {
  const auto* const asset = static_cast<const tableStrategyWeightsAsset_s*>(asset::assetManOpen(aid));
  const std::vector<tableLabelledRow_s>& rows = asset->rows;
  for (const tableLabelledRow_s& row : rows) {
    const int32_t tag = row.tag;
    if (tag != kDefaultTag && TagIsUsable(tag) == 0) {
      continue;
    }
    // dsList2Insert, inlined.
    if (list->top == list->max) {
      ds::meRealloc(list, list->allocSize);
    }
    uint8_t* const block = list->top;
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = block + list->blockSize;
    tableEntry_s* const entry = Entry(block);
    entry->tag = tag;
    entry->data = static_cast<uint8_t*>(gl::glMemAlloc(numStrategies * 2));
    for (uint32_t strategy = 0; strategy < numStrategies; ++strategy) {
      int32_t weight = ValueAt(row.values, strategy);
      if (&row != &rows.front() && weight == kUseFirstRow) {
        weight = ValueAt(rows.front().values, strategy);
      }
      Write<uint16_t>(entry->data + strategy * 2, static_cast<uint16_t>(weight));
    }
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A91F0, meAddAssetIntoRuntimeTable);

}  // namespace

// tableStrategyWeightsInit(table, id): the weight table of selector id built from its assets and sorted by tag.
void tableStrategyWeightsInit(tableStrategyWeights_s* table, int32_t id) {
  char assetTag[kAidTextSize];
  const StrategyWeightsSource& source = kStrategyWeightsSources[id];
  const uint32_t numStrategies = source.numStrategies;
  table->numStrategies = numStrategies;
  ds::dsList2ConstructX(&table->list, sizeof(tableEntry_s), static_cast<int32_t>(numStrategies), 0);
  assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
  game::gameAssetRefGetAidString(source.name, assetTag);
  asset::assetDbGetList(array, assetTag);
  const uint32_t count = array->aidList.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    meAddAssetIntoRuntimeTable(&table->list, AidAt(array, i), numStrategies, id);
  }
  AssetIdArrayFree(array);
  SortByTag(&table->list);
}
DETIP_NATIVE(sub_825A8FA8, tableStrategyWeightsInit);

// tableStrategyWeightsGetWeights(table, tag): the strategy weights of the pinata of tag, or those of the first row,
// the default, when the table has none for it. With no rows at all the original reads guest address 4; here that
// gives null. Native only: a mod's species without a row has that of the species it is modelled on.
const uint16_t* tableStrategyWeightsGetWeights(const tableStrategyWeights_s* table, int32_t tag) {
  const ds::dsList2_s* const list = &table->list;
  uint8_t* const found = tags::FindOwnOrBase(tag, [list](int32_t key) { return FindList2Row(list, &key); });
  if (found != nullptr && Entry(found)->data) {
    return reinterpret_cast<const uint16_t*>(Entry(found)->data.get());
  }
  if (!list->base) {
    return nullptr;
  }
  return reinterpret_cast<const uint16_t*>(Entry(list->base)->data.get());
}
DETIP_NATIVE(sub_825A9158, tableStrategyWeightsGetWeights);

}  // namespace detip::native::table
