// table_jointeffects, native: which skeleton joint effects each pinata shows in each of its animations, from the
// joint effects assets.

#include "game/table/table.h"

#include <cstring>

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kJointEffectsName = "tablejointeffects_multi";
constexpr const char* kRest6 = "rest6";
constexpr const char* kStand1 = "stand1";
constexpr const char* kInto = "into";
constexpr const char* kOutOf = "outof";

constexpr int32_t kAnimations = 15;
constexpr uint32_t kRowSize = kAnimations * 4;
constexpr uint32_t kShortNameSize = 32;

// The pinata tags the table has rows for: the animals, then the helpers.
constexpr int32_t kAnimalTagsFirst = 2;
constexpr int32_t kAnimalTagsEnd = 169;
constexpr int32_t kHelperTagsFirst = 381;
constexpr int32_t kHelperTagsEnd = 429;

// An asset value lists its effects as decimal digits, one per effect: 1000 for the 8 bit, 100 for 4, 10 for 2 and
// 1 for 1 (the table at 0x82BA1884).
struct EffectDigit {
  int32_t value;
  uint32_t effect;  // dbSkeletonEffect_e bit
};
constexpr EffectDigit kEffectDigits[] = {{1000, 8}, {100, 4}, {10, 2}, {1, 1}};

// meConvertDbEffectsMask, inlined: the dbSkeletonEffect_e mask of an asset value. Every effect starts enabled and a
// digit below its value turns it off.
uint32_t ConvertDbEffectsMask(int32_t value) {
  uint32_t mask = 15;
  for (const EffectDigit& digit : kEffectDigits) {
    if (value < digit.value) {
      mask &= ~digit.effect;
    } else {
      value -= digit.value;
    }
  }
  return mask;
}

// meAddAssetIntoList(table, rows, aid, dataSize): the rows of one joint effects asset (a tableJointEffectsAsset_s)
// appended to rows, each value turned into its effect mask; the asset's animation labels become the table's. The
// retail build ignores dataSize (always 60). The table takes the first kAnimations labels and values of each row, as the
// original read them.
void meAddAssetIntoList(tableJointEffects_s* table, ds::dsList2_s* rows, const char* aid, [[maybe_unused]] uint32_t dataSize) {
  const auto* const asset = static_cast<const tableJointEffectsAsset_s*>(asset::assetManOpen(aid));
  CopyLabels(table->animLabels, asset->labels, kAnimations);
  for (const tableLabelledRow_s& row : asset->rows) {
    tableEntry_s* const entry = Entry(List2Insert(rows));
    entry->tag = row.tag;
    entry->data = static_cast<uint8_t*>(gl::glMemAlloc(kRowSize));
    for (int32_t anim = 0; anim < kAnimations; ++anim) {
      const uint32_t mask = ConvertDbEffectsMask(ValueAt(row.values, static_cast<uint32_t>(anim)));
      Write<uint32_t>(entry->data + anim * 4, mask);
    }
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A86C8, meAddAssetIntoList);

// A copy of the pinata's row from the sorted rows, or of the default row, added to the table when it is in the game.
void AddEntryForTag(tableJointEffects_s* table, const ds::dsList2_s* rows, int32_t tag) {
  if (TagIsUsable(tag) == 0) {
    return;
  }
  const auto find = [rows](int32_t key) { return SearchEntries(rows->base, rows->blockSize, rows->listSize, key); };
  uint8_t* found = tags::FindOwnOrBase(tag, find);
  if (found == nullptr) {
    found = find(kDefaultTag);
    if (found == nullptr) {
      return;
    }
  }
  const uint32_t size = static_cast<uint32_t>(table->numAnimations) * 4u;
  tableEntry_s* const entry = Entry(List2Insert(&table->list));
  entry->tag = tag;
  uint8_t* const data = static_cast<uint8_t*>(gl::glMemAlloc(size));
  entry->data = data;
  const uint8_t* const source = Entry(found)->data;
  if (size != 0) {
    CopyRow(data, source, size);
  }
}

// meAddEntriesForTagRange(table, rows, firstTag, lastTag): the entry of every pinata from firstTag to before lastTag
// added.
void meAddEntriesForTagRange(tableJointEffects_s* table, const ds::dsList2_s* rows, int32_t firstTag, int32_t lastTag) {
  for (int32_t tag = firstTag; tag < lastTag; ++tag) {
    AddEntryForTag(table, rows, tag);
  }
}
DETIP_NATIVE(sub_825A8890, meAddEntriesForTagRange);

}  // namespace

// tableJointEffectsInit(table): the joint effects table built from every joint effects asset: their rows gathered and
// sorted by tag, then copied for each animal and helper in the game.
void tableJointEffectsInit(tableJointEffects_s* table) {
  ds::dsList2_s rows{};  // a frame local in the original
  char assetTag[kAidTextSize];
  ds::dsList2ConstructX(&table->list, sizeof(tableEntry_s), 50, 0);
  ds::dsList2ConstructX(&rows, sizeof(tableEntry_s), 50, 0);
  table->numAnimations = kAnimations;
  table->animLabels = static_cast<char*>(gl::glMemAlloc(kAnimations * kAnimLabelSize));
  assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
  game::gameAssetRefGetAidString(kJointEffectsName, assetTag);
  asset::assetDbGetList(array, assetTag);
  const uint32_t count = array->aidList.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    meAddAssetIntoList(table, &rows, AidAt(array, i), kRowSize);
  }
  AssetIdArrayFree(array);
  SortByTag(&rows);
  meAddEntriesForTagRange(table, &rows, kAnimalTagsFirst, kAnimalTagsEnd);
  meAddEntriesForTagRange(table, &rows, kHelperTagsFirst, kHelperTagsEnd);
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {
    AddEntryForTag(table, &rows, tag);
  }
  uint8_t* const base = rows.base;
  FreeEntryRows(base, rows.top);
  // dsList2Destruct, inlined, without clearing the local list.
  if (base != nullptr && !IsUnownedBase(rows.base) && ds::meKeepSpareList(&rows) == 0) {
    gl::glMemFree(base);
  }
}
DETIP_NATIVE(sub_825A8298, tableJointEffectsInit);

// tableJointEffectsGetTagIndex(table, tag): the index of the row of the pinata of tag, or -1 when the table has none.
int32_t tableJointEffectsGetTagIndex(const tableJointEffects_s* table, int32_t tag) {
  const uint8_t* const entry = SearchEntries(table->list.base, table->list.blockSize, table->list.listSize, tag);
  if (entry == nullptr) {
    return -1;
  }
  return RowIndex(entry, table->list.base, table->list.blockSize);
}
DETIP_NATIVE(sub_825A84D8, tableJointEffectsGetTagIndex);

// tableJointEffectsGetEnabledEffects(table, tagIndex, animName): the dbSkeletonEffect_e mask of animName in the row
// tagIndex ("rest6" counts as "stand1"), or 0 when the table has no such animation. A name that is none of them is
// looked up again without its "into" or "outof" suffix.
uint32_t tableJointEffectsGetEnabledEffects(const tableJointEffects_s* table, int32_t tagIndex, const char* animName) {
  uint8_t* const entry = table->list.base + static_cast<int32_t>(table->list.blockSize) * tagIndex;
  if (gl::glStringCompareI(animName, kRest6) == 0) {
    animName = kStand1;
  }
  const char* label = table->animLabels;
  for (int32_t i = 0; i < kAnimations; ++i, label += kAnimLabelSize) {
    if (gl::glStringCompareI(animName, label) == 0) {
      return Read<uint32_t>(Entry(entry)->data + i * 4);
    }
  }
  char shortName[kShortNameSize];
  libcmt::strncpy_s(shortName, kShortNameSize, animName, kShortNameSize - 1);
  char* suffix = std::strstr(shortName, kInto);
  if (suffix == nullptr) {
    suffix = std::strstr(shortName, kOutOf);
    if (suffix == nullptr) {
      return 0;
    }
  }
  *suffix = 0;
  return tableJointEffectsGetEnabledEffects(table, tagIndex, shortName);
}
DETIP_NATIVE(sub_825A85C0, tableJointEffectsGetEnabledEffects);

}  // namespace detip::native::table
