// support_pinata_happymeter, native: the happy meter's table: the value each event gives each pinata, built from the
// happyMeter database at start up, and the speeds the meter moves at. The meter (the guest's block at 0x83D1BE60) is a
// native allocation made on first use (supportPinataHappyMeterGetWorkspace).
//
// The happyMeter asset is a supportPinataMeterTable_s the xlsdata loader fills from the installed sheet; the
// happyMeterSpeed asset is a raw record (supportPinataHappyMeterSpeedEntry_s) the misc loader fills.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr char kHappyMeterName[] = "happyMeter";            // 0x8213B0B4
constexpr char kHappyMeterSpeedName[] = "happyMeterSpeed";  // 0x8213DE54
constexpr char kNameTag[] = "tag";                          // 0x8210CDDC
constexpr char kNameValue[] = "value";                      // 0x8210E790

constexpr float kSpeedScale = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01: the speeds are in hundredths

constexpr uint32_t kAidTextSize = 128;
constexpr uint16_t kDbListBlocks = 100;      // the database rows' list grows by 100
constexpr uint16_t kRuntimeRowsBlocks = 50;  // the runtime rows start with room for 50 and grow by as many

// The row the tags without one of their own copy, and the tags given runtime rows: the animals, then the helpers.
constexpr int32_t kTagDefault = 1;
constexpr int32_t kAnimalTagsFirst = 2;
constexpr int32_t kAnimalTagsEnd = 169;
constexpr int32_t kHelperTagsFirst = 381;
constexpr int32_t kHelperTagsEnd = 429;
constexpr int32_t kClassAnimal = 0;  // whose mod species get runtime rows too

using Row = supportPinataHappyMeter_RuntimeRow_s;

// The inlined memcpy of a row, skipped when it would copy onto itself.
void CopyRowUnlessSame(void* dst, const void* src) {
  if (dst != src) {
    std::memcpy(dst, src, sizeof(Row));
  }
}

// A runtime row for each usable mod species: its own database row, or a copy of the row of the species it is modelled
// on, or of the default row, with its tag put in.
void AddModSpecies(const ds::dsList_s* rows) {
  supportPinataHappyMeterWorkspace_s* const meter = supportPinataHappyMeterGetWorkspace();
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const uint8_t* source = tags::FindOwnOrBase(tag, [rows](int32_t key) { return MeterFindRow(rows, key); });
    if (source == nullptr) {
      source = MeterFindRow(rows, kTagDefault);
    }
    Row row{};
    if (source != nullptr) {
      std::memcpy(&row, source, sizeof(Row));
    }
    row.tag = tag;
    std::memcpy(ds::dsListInsert(&meter->rows), &row, sizeof(Row));
  }
}

}  // namespace

// supportPinataHappyMeterGetWorkspace() (native only): the happy meter, made cleared on first use.
supportPinataHappyMeterWorkspace_s* supportPinataHappyMeterGetWorkspace() {
  static supportPinataHappyMeterWorkspace_s* const workspace = New<supportPinataHappyMeterWorkspace_s>();
  return workspace;
}

// supportPinataHappyMeterInit(): the happy meter table built: the database's head (its row and event counts and the
// events' times) copied into the meter and its rows to a list, the runtime rows filled for the animals (tags 2 to 168)
// and helpers (381 to 428), each its own row or a copy of the default row, and for the mods' species (theirs or their
// base's), and sorted by tag; then the speeds of
// happyMeterSpeed summed up (each value / 100). A row holds the first kHappyMeterEvents events' values (0 for one the
// table lacks), as the original copied them.
void supportPinataHappyMeterInit() {
  supportPinataHappyMeterWorkspace_s* const meter = supportPinataHappyMeterGetWorkspace();
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid(kHappyMeterName, aid);
  const auto* const db = static_cast<const supportPinataMeterTable_s*>(asset::assetManOpen_821D1CD0(aid));
  Ptr<ds::dsList_s> rows = ds::dsListAllocX(static_cast<int32_t>(sizeof(Row)), kDbListBlocks);
  meter->db = {};
  meter->db.count = static_cast<int32_t>(db->rows.size());
  meter->db.eventCount = static_cast<int32_t>(db->eventTimes.size());
  for (uint32_t event = 0; event < kHappyMeterEvents && event < db->eventTimes.size(); ++event) {
    meter->db.eventTimes[event] = db->eventTimes[event];
  }
  for (const supportPinataMeterTableRow_s& source : db->rows) {
    Row row = {};
    row.tag = source.tag;
    for (uint32_t event = 0; event < kHappyMeterEvents && event < source.values.size(); ++event) {
      row.values[event] = source.values[event];
    }
    // dsListAdd, inlined: the list grown when full, then one block more; the row copied in.
    std::memcpy(MeterListAdd(&rows), &row, sizeof(Row));
  }
  asset::assetManCloseData(db);
  meter->rows = MeterListMake(static_cast<uint16_t>(sizeof(Row)), kRuntimeRowsBlocks);
  meAddTagRange(rows, kAnimalTagsFirst, kAnimalTagsEnd);
  meAddTagRange(rows, kHelperTagsFirst, kHelperTagsEnd);
  AddModSpecies(rows);
  MeterSortByTag(meter->rows);
  gl::glMemFree(rows);

  char name[kAidTextSize];
  if (game::gameAssetRefGetAidString(kHappyMeterSpeedName, name) != 0) {
    asset::statsCommonGetStatsAidFromTag(name, aid);
  } else {
    std::memset(aid, 0, sizeof(aid));
  }
  const auto* const speeds = static_cast<const supportPinataHappyMeterSpeedTable_s*>(asset::assetManOpen_821D1CD0(aid));
  for (float& speed : meter->speeds) {
    speed = 0.0f;
  }
  for (const supportPinataHappyMeterSpeedEntry_s& entry : speeds->entries) {
    if (entry.valid != 1) {
      break;
    }
    float& speed = meter->speeds[entry.speed + kHappyMeterSpeedBias];
    speed += static_cast<float>(entry.value) * kSpeedScale;
  }
  asset::assetManCloseData(speeds);
}
DETIP_NATIVE(sub_82579728, supportPinataHappyMeterInit);

// supportPinataHappyMeterGetEventValue(tag, event): the value an event gives the tag's species, from its runtime row.
// Retail quirk: a species without a row reads the word at address (event + 1) * 4; natively that reads 0.
int32_t supportPinataHappyMeterGetEventValue(int32_t tag, uint32_t event) {
  int32_t key = supportPinataAnimalGetBaseTag(tag);
  const Row* const row = reinterpret_cast<const Row*>(MeterSearch(supportPinataHappyMeterGetWorkspace()->rows, &key));
  if (row == nullptr) {
    return 0;
  }
  return row->values[event];
}
DETIP_NATIVE(sub_825799D0, supportPinataHappyMeterGetEventValue);

// meAddTagRange(rows, first, end): a runtime row for every usable tag from first to before end: the tag's own database
// row, or a copy of the default row (tag 1) with the tag put in. Retail quirk: without a default row the copy is made
// from address 0; natively the copy is of a cleared row.
void meAddTagRange(ds::dsList_s* rows, int32_t first, int32_t end) {
  Row fallback{};
  const uint8_t* const defaultRow = MeterFindRow(rows, kTagDefault);
  if (defaultRow != nullptr) {
    CopyRowUnlessSame(&fallback, defaultRow);
  }
  supportPinataHappyMeterWorkspace_s* const meter = supportPinataHappyMeterGetWorkspace();
  for (int32_t tag = first; tag < end; ++tag) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    const void* source = MeterFindRow(rows, tag);
    void* const row = ds::dsListInsert(&meter->rows);
    if (source == nullptr) {
      source = &fallback;
      fallback.tag = tag;
    }
    CopyRowUnlessSame(row, source);
  }
}
DETIP_NATIVE(sub_82579A48, meAddTagRange);

// supportPinataHappyMeter_RuntimeRow_Serialise(stream, row): the tag (its result not kept as the stream's success) and
// the 68 event values as a loop. Always 1.
int32_t supportPinataHappyMeter_RuntimeRow_Serialise(serialise::serialiseStream_s* stream, supportPinataHappyMeter_RuntimeRow_s* row) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*row)));
  serialise::RWTagLeaveSuccess(stream, &row->tag, kNameTag);
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1u);
  for (int32_t& value : row->values) {
    serialise::RWInt(stream, &value, kNameValue);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0u);
  return 1;
}
DETIP_NATIVE(sub_82579B78, supportPinataHappyMeter_RuntimeRow_Serialise);

}  // namespace detip::native::support
