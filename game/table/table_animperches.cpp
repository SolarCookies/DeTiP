// table_animperches, native: which of the perch animations each pinata can use, from the anim perches assets.

#include "game/table/table.h"

#include <cstring>

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kAnimPerchesName = "tableanimperches";

constexpr int32_t kAnimations = 10;
constexpr uint32_t kRowSize = kAnimations * 4;

// The pinata tags the table has rows for: the animals.
constexpr int32_t kAnimalTagsFirst = 2;
constexpr int32_t kAnimalTagsEnd = 169;

// meAddAssetIntoList(table, rows, aid): the rows of one anim perches asset (a tableAnimPerchesAsset_s) appended to rows,
// each with a copy of its values; the asset's animation labels become the table's. The table takes the first
// kAnimations labels and values of each row, as the original read them.
void meAddAssetIntoList(tableAnimPerches_s* table, ds::dsList2_s* rows, const char* aid) {
  const auto* const asset = static_cast<const tableAnimPerchesAsset_s*>(asset::assetManOpen(aid));
  CopyLabels(table->animLabels, asset->labels, kAnimations);
  for (const tableLabelledRow_s& row : asset->rows) {
    tableEntry_s* const entry = Entry(List2Insert(rows));
    entry->tag = row.tag;
    uint8_t* const data = static_cast<uint8_t*>(gl::glMemAlloc(kRowSize));
    entry->data = data;
    for (uint32_t anim = 0; anim < static_cast<uint32_t>(kAnimations); ++anim) {
      Write<int32_t>(data + anim * 4, ValueAt(row.values, anim));
    }
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A74B8, meAddAssetIntoList);

// A copy of the animal's row from the sorted rows added to the table, when it is in the game and has one.
void AddEntryForTag(tableAnimPerches_s* table, const ds::dsList2_s* rows, int32_t tag) {
  if (TagIsUsable(tag) == 0) {
    return;
  }
  uint8_t* const found = tags::FindOwnOrBase(tag, [rows](int32_t key) { return FindList2Row(rows, &key); });
  if (found == nullptr) {
    return;
  }
  const uint32_t size = static_cast<uint32_t>(table->numAnimations) * 4u;
  tableEntry_s* const entry = Entry(ds::dsList2Insert(table->list));
  entry->tag = tag;
  uint8_t* const data = static_cast<uint8_t*>(gl::glMemAlloc(size));
  entry->data = data;
  const uint8_t* const source = Entry(found)->data;
  if (size != 0) {
    CopyRow(data, source, size);
  }
}

// meAddEntriesForTagRange(table, rows, firstTag, lastTag): a copy of the row of every animal in the game, from the
// sorted rows, added to the table. The retail build always does the animals (tags 2 to 168): it ignores the range.
void meAddEntriesForTagRange(tableAnimPerches_s* table, const ds::dsList2_s* rows, [[maybe_unused]] int32_t firstTag, [[maybe_unused]] int32_t lastTag) {
  for (int32_t tag = kAnimalTagsFirst; tag < kAnimalTagsEnd; ++tag) {
    AddEntryForTag(table, rows, tag);
  }
}
DETIP_NATIVE(sub_825A7610, meAddEntriesForTagRange);

}  // namespace

// tableAnimPerchesInit(table): the perch table built from every anim perches asset: their rows gathered and sorted by
// tag, then copied for each animal in the game.
void tableAnimPerchesInit(tableAnimPerches_s* table) {
  char assetTag[kAidTextSize];
  ds::dsList2_s* const list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, sizeof(tableEntry_s), 20, 0);
  table->list = list;
  ds::dsList2_s* const rows = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(rows, sizeof(tableEntry_s), 20, 0);
  table->numAnimations = kAnimations;
  table->animLabels = static_cast<char*>(gl::glMemAlloc(kAnimations * kAnimLabelSize));
  assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
  game::gameAssetRefGetAidString(kAnimPerchesName, assetTag);
  asset::assetDbGetList(array, assetTag);
  const uint32_t count = array->aidList.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    meAddAssetIntoList(table, rows, AidAt(array, i));
  }
  AssetIdArrayFree(array);
  SortByTag(rows);
  meAddEntriesForTagRange(table, rows, kAnimalTagsFirst, kAnimalTagsEnd);
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {
    AddEntryForTag(table, rows, tag);
  }
  FreeEntryRows(rows->base, rows->top);
  List2Destruct(rows);
  gl::glMemFree(rows);
}
DETIP_NATIVE(sub_825A7158, tableAnimPerchesInit);

// tableAnimPerchesGetCanUsePerch(table, tag, animName, canUse): the perch value of animName for the pinata of tag.
// *canUse says whether the table has the pinata; 0 when it has not or animName is none of the table's animations.
uint32_t tableAnimPerchesGetCanUsePerch(const tableAnimPerches_s* table, int32_t tag, const char* animName, uint32_t* canUse) {
  int32_t key = tag;
  uint8_t* entry = nullptr;
  if (table->numAnimations != 0) {
    entry = FindList2Row(table->list, &key);
  }
  if (entry == nullptr) {
    *canUse = 0;
    return 0;
  }
  *canUse = 1;
  const char* label = table->animLabels;
  for (int32_t i = 0; i < kAnimations; ++i, label += kAnimLabelSize) {
    if (gl::glStringCompareIMaxLen(animName, label, static_cast<uint32_t>(std::strlen(label))) == 0) {
      return Read<uint32_t>(Entry(entry)->data + i * 4);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825A73C0, tableAnimPerchesGetCanUsePerch);

}  // namespace detip::native::table
