// support_pinata_sweetnsourmeter, native: the sweet and sour meter's table: for each animal and character tag, how much
// each event moves the meter. The table is a dsList_s of 8 byte entries {tag, value}, sorted by tag, built from the
// meter asset with a default entry (tag 1) for the tags it does not name. The meter (the guest's block at 0x83D1DD08)
// is a native allocation made on first use (supportPinataSweetNSourMeterGet).
//
// The SweetNSourMeter asset is a supportPinataMeterTable_s the xlsdata loader fills from the installed sheet.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/tags.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr char kMeterAssetName[] = "SweetNSourMeter";  // 0x8213F6CC

constexpr uint32_t kAidTextSize = 128;
constexpr uint16_t kAssetListBlocks = 100;  // the asset's entries' list grows by 100
constexpr uint16_t kTableBlocks = 50;       // the table starts with room for 50 entries and grows by as many

// The entry the tags without one of their own copy, and the tags given entries: the animals, then the characters.
constexpr int32_t kTagDefault = 1;
constexpr int32_t kAnimalTagsFirst = 2;
constexpr int32_t kAnimalTagsEnd = 169;
constexpr int32_t kCharacterTagsFirst = 381;
constexpr int32_t kCharacterTagsEnd = 429;
constexpr int32_t kClassAnimal = 0;  // whose mod species get entries too

using Entry = supportPinataSweetNSourMeterEntry_s;

// An entry for each usable mod species: its own from source, or that of the species it is modelled on, or source's
// default entry, with its tag put in.
void AddModSpecies(const ds::dsList_s* source) {
  supportPinataSweetNSourMeter_s* const meter = supportPinataSweetNSourMeterGet();
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const uint8_t* found = tags::FindOwnOrBase(tag, [source](int32_t key) { return MeterFindRow(source, key); });
    if (found == nullptr) {
      found = MeterFindRow(source, kTagDefault);
    }
    Entry entry{};
    if (found != nullptr) {
      std::memcpy(&entry, found, sizeof(Entry));
    }
    entry.tag = tag;
    std::memcpy(ds::dsListInsert(&meter->table), &entry, sizeof(Entry));
  }
}

}  // namespace

// supportPinataSweetNSourMeterGet() (native only): the sweet and sour meter, made cleared on first use.
supportPinataSweetNSourMeter_s* supportPinataSweetNSourMeterGet() {
  static supportPinataSweetNSourMeter_s* const meter = New<supportPinataSweetNSourMeter_s>();
  return meter;
}

// supportPinataSweetNSourMeterGetEventValue(tag, event): how much the event moves the meter of a tag: the word event + 1
// words into its entry, so events past the first read on into the entries after it, as the original indexes. Retail
// quirk: a tag missing from the table reads the word at (event + 1) * 4; natively that reads 0.
int32_t supportPinataSweetNSourMeterGetEventValue(int32_t tag, uint32_t event) {
  int32_t key = tag;
  const uint8_t* const entry = MeterSearch(supportPinataSweetNSourMeterGet()->table, &key);
  if (entry == nullptr) {
    return 0;
  }
  int32_t value;
  std::memcpy(&value, entry + (event + 1) * 4, sizeof(value));
  return value;
}
DETIP_NATIVE(sub_825A0588, supportPinataSweetNSourMeterGetEventValue);

// supportPinataSweetNSourMeter_meAddTagRange(source, first, end): every usable tag from first to before end added to
// the meter's table, with its entry from source or else source's default entry. Retail quirk: a source without a
// default entry copies the default from address 0; natively the copy is of a cleared entry.
void supportPinataSweetNSourMeter_meAddTagRange(ds::dsList_s* source, int32_t first, int32_t end) {
  Entry fallback{};
  const uint8_t* const defaultEntry = MeterFindRow(source, kTagDefault);
  if (defaultEntry != nullptr) {
    std::memcpy(&fallback, defaultEntry, sizeof(Entry));
  }
  supportPinataSweetNSourMeter_s* const meter = supportPinataSweetNSourMeterGet();
  for (int32_t tag = first; tag < end; ++tag) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const void* entry = MeterFindRow(source, tag);
    void* const block = ds::dsListInsert(&meter->table);
    if (entry == nullptr) {
      entry = &fallback;
      fallback.tag = tag;
    }
    if (block != entry) {
      std::memcpy(block, entry, sizeof(Entry));
    }
  }
}
DETIP_NATIVE(sub_825A0600, supportPinataSweetNSourMeter_meAddTagRange);

// supportPinataSweetNSourMeterInit(): the meter built from its asset ("SweetNSourMeter", a supportPinataMeterTable_s):
// the table's head (its entry and event counts and the event's time) copied into the meter, its entries listed, each
// its tag and its first event's value (the list grown inline as the original does), the asset closed, then the meter's
// table made (room for 50 entries to start) from the animal tags (2 to 168), the character tags (381 to 428) and the
// mods' species, sorted by tag, and the asset's list freed.
void supportPinataSweetNSourMeterInit() {
  supportPinataSweetNSourMeter_s* const meter = supportPinataSweetNSourMeterGet();
  char aid[kAidTextSize];
  game::gameAssetRefGetAidString(kMeterAssetName, aid);
  const auto* const table = static_cast<const supportPinataMeterTable_s*>(asset::assetManOpen(aid));
  Ptr<ds::dsList_s> list = ds::dsListAllocX(static_cast<int32_t>(sizeof(Entry)), kAssetListBlocks);
  meter->header = {};
  meter->header.count = static_cast<int32_t>(table->rows.size());
  meter->header.eventCount = static_cast<int32_t>(table->eventTimes.size());
  for (uint32_t event = 0; event < kSweetNSourMeterEvents && event < table->eventTimes.size(); ++event) {
    meter->header.eventTimes[event] = table->eventTimes[event];
  }
  for (const supportPinataMeterTableRow_s& source : table->rows) {
    // dsListAdd, inlined: the list grown when full, then one block more; the tag and the value copied in.
    Entry* const block = reinterpret_cast<Entry*>(MeterListAdd(&list));
    block->tag = source.tag;
    block->value = source.values.empty() ? 0 : source.values.front();
  }
  asset::assetManCloseData(table);
  meter->table = MeterListMake(static_cast<uint16_t>(sizeof(Entry)), kTableBlocks);
  supportPinataSweetNSourMeter_meAddTagRange(list, kAnimalTagsFirst, kAnimalTagsEnd);
  supportPinataSweetNSourMeter_meAddTagRange(list, kCharacterTagsFirst, kCharacterTagsEnd);
  AddModSpecies(list);
  MeterSortByTag(meter->table);
  gl::glMemFree(list);
}
DETIP_NATIVE(sub_825A0378, supportPinataSweetNSourMeterInit);

}  // namespace detip::native::support
