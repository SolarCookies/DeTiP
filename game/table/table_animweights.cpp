// table_animweights, native: how likely each pinata is to play each of its idle animations, and how often they loop,
// from the anim weights assets.

#include "game/table/table.h"

#include <cstring>

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kAnimWeightsName = "tableanimweights_multi";
constexpr const char* kInto = "into";
constexpr const char* kOutOf = "outof";

constexpr int32_t kAnimations = 10;
constexpr uint32_t kRowSize = kAnimations * kAnimWeightSize;
constexpr uint32_t kShortNameSize = 32;

// The pinata tags the table has rows for: the animals, then the helpers.
constexpr int32_t kAnimalTagsFirst = 2;
constexpr int32_t kAnimalTagsEnd = 169;
constexpr int32_t kHelperTagsFirst = 381;
constexpr int32_t kHelperTagsEnd = 429;

// meAddAssetIntoList(table, rowsPtr, aid): the rows of one anim weights asset (a tableAnimWeightsAsset_s) appended to
// *rowsPtr, each with a copy of its weights; the asset's animation labels become the table's. The table takes the
// first kAnimations labels and weights of each row, as the original read them.
void meAddAssetIntoList(tableAnimWeights_s* table, Ptr<ds::dsList_s>* rowsPtr, const char* aid) {
  const auto* const asset = static_cast<const tableAnimWeightsAsset_s*>(asset::assetManOpen(aid));
  CopyLabels(table->animLabels, asset->labels, kAnimations);
  for (const tableAnimWeightsRow_s& row : asset->rows) {
    tableEntry_s* const entry = Entry(ListInsert(rowsPtr));
    entry->tag = row.tag;
    uint8_t* const data = static_cast<uint8_t*>(gl::glMemAlloc(kRowSize));
    entry->data = data;
    for (uint32_t anim = 0; anim < static_cast<uint32_t>(kAnimations); ++anim) {
      const tableAnimWeight_s weight = anim < row.weights.size() ? row.weights[anim] : tableAnimWeight_s{};
      std::memcpy(data + anim * kAnimWeightSize, &weight, kAnimWeightSize);
    }
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A7B08, meAddAssetIntoList);

// A copy of the pinata's row from the sorted rows, or of the default row, added to the table when it is in the game.
// Without a default row the original copies from what guest address 4 holds; here the new row is left as allocated.
void AddEntryForTag(tableAnimWeights_s* table, const ds::dsList_s* rows, int32_t tag) {
  if (TagIsUsable(tag) == 0) {
    return;
  }
  const uint32_t size = static_cast<uint32_t>(table->numAnimations) * kAnimWeightSize;
  tableEntry_s* const entry = Entry(ds::dsListInsert(&table->list));
  entry->tag = tag;
  entry->data = static_cast<uint8_t*>(gl::glMemAlloc(size));
  uint8_t* found = tags::FindOwnOrBase(tag, [rows](int32_t key) { return FindListRow(rows, &key); });
  if (found == nullptr) {
    int32_t defaultTag = kDefaultTag;
    found = FindListRow(rows, &defaultTag);
  }
  if (found != nullptr && size != 0) {
    CopyRow(entry->data, Entry(found)->data, size);
  }
}

// meAddEntriesForTagRange(table, rows, firstTag, lastTag): the entry of every pinata from firstTag to before lastTag
// added.
void meAddEntriesForTagRange(tableAnimWeights_s* table, const ds::dsList_s* rows, int32_t firstTag, int32_t lastTag) {
  for (int32_t tag = firstTag; tag < lastTag; ++tag) {
    AddEntryForTag(table, rows, tag);
  }
}
DETIP_NATIVE(sub_825A7C58, meAddEntriesForTagRange);

}  // namespace

// tableAnimWeightsInit(table): the weight table built from every anim weights asset: their rows gathered and sorted by
// tag, then copied for each animal and helper in the game.
void tableAnimWeightsInit(tableAnimWeights_s* table) {
  char assetTag[kAidTextSize];
  table->list = ds::dsListAllocX(sizeof(tableEntry_s), 50);
  Ptr<ds::dsList_s> rows = ds::dsListAllocX(sizeof(tableEntry_s), 200);  // a frame local in the original
  table->numAnimations = kAnimations;
  table->animLabels = static_cast<char*>(gl::glMemAlloc(kAnimations * kAnimLabelSize));
  assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
  game::gameAssetRefGetAidString(kAnimWeightsName, assetTag);
  asset::assetDbGetList(array, assetTag);
  const uint32_t count = array->aidList.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    meAddAssetIntoList(table, &rows, AidAt(array, i));
  }
  ds::dsList_s* const sorted = rows;  // the list may have moved as it grew
  AssetIdArrayFree(array);
  SortByTag(sorted);
  meAddEntriesForTagRange(table, sorted, kAnimalTagsFirst, kAnimalTagsEnd);
  meAddEntriesForTagRange(table, sorted, kHelperTagsFirst, kHelperTagsEnd);
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {
    AddEntryForTag(table, sorted, tag);
  }
  FreeEntryRows(sorted->base, sorted->top);
  gl::glMemFree(sorted);
}
DETIP_NATIVE(sub_825A76F0, tableAnimWeightsInit);

// tableAnimWeightsGetTagIndex(table, tag): the index of the row of the pinata of tag, or -1 when the table has none.
int32_t tableAnimWeightsGetTagIndex(const tableAnimWeights_s* table, int32_t tag) {
  int32_t key = tag;
  const ds::dsList_s* const list = table->list;
  const uint8_t* const found = FindListRow(list, &key);
  if (found == nullptr) {
    return -1;
  }
  return RowIndex(found, list->base, list->blockSize);
}
DETIP_NATIVE(sub_825A7908, tableAnimWeightsGetTagIndex);

// tableAnimWeightsGetAnimIndex(table, tagIndex, animName): the index of the table's animation animName, or -1. A name
// that is none of them is looked up again without its "into" or "outof" suffix (from its first "into", else "outof").
int32_t tableAnimWeightsGetAnimIndex(const tableAnimWeights_s* table, int32_t tagIndex, const char* animName) {
  const char* label = table->animLabels;
  for (int32_t i = 0; i < kAnimations; ++i, label += kAnimLabelSize) {
    if (gl::glStringCompareI(animName, label) == 0) {
      return i;
    }
  }
  char shortName[kShortNameSize];
  libcmt::strncpy_s(shortName, kShortNameSize, animName, kShortNameSize - 1);
  char* suffix = std::strstr(shortName, kInto);
  if (suffix == nullptr) {
    suffix = std::strstr(shortName, kOutOf);
    if (suffix == nullptr) {
      return -1;
    }
  }
  *suffix = 0;
  return tableAnimWeightsGetAnimIndex(table, tagIndex, shortName);
}
DETIP_NATIVE(sub_825A79A8, tableAnimWeightsGetAnimIndex);

// tableAnimWeightsGetLoopMinMax(table, tagIndex, animName, loopMin, loopMax): the loop counts of animName for the row
// tagIndex. Returns 1, or 0 with both cleared when the table has no such animation; loopMax may be null.
int32_t tableAnimWeightsGetLoopMinMax(const tableAnimWeights_s* table, int32_t tagIndex, const char* animName, uint32_t* loopMin, uint32_t* loopMax) {
  const ds::dsList_s* const list = table->list;
  uint8_t* const entry = list->base + static_cast<int32_t>(list->blockSize) * tagIndex;
  const int32_t anim = tableAnimWeightsGetAnimIndex(table, tagIndex, animName);
  if (anim == -1) {
    *loopMin = 0;
    if (loopMax != nullptr) {
      *loopMax = 0;
    }
    return 0;
  }
  const uint8_t* const weight = Entry(entry)->data + static_cast<uint32_t>(anim) * kAnimWeightSize;
  if (loopMax != nullptr) {
    *loopMax = Read<uint32_t>(weight + 12);
  }
  *loopMin = Read<uint32_t>(weight);
  return 1;
}
DETIP_NATIVE(sub_825A7A78, tableAnimWeightsGetLoopMinMax);

}  // namespace detip::native::table
