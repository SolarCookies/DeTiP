// support_pinata_animtable_classinstance, native: a tag's anim table instance: its table built from the anim table
// asset's entries (the label, the two anim aids, four floats and four bytes of each entry the tag's stats have an anim
// for), and a slot of the class group's list set.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr int32_t kTagDinosaur = 29;

// The aid an entry without a second anim gets (0x8210A230, eight zero bytes).
constexpr uint8_t kNoAid[kAidBytes] = {};

// The bytes of a label in the built table.
constexpr uint32_t kLabelSize = 64;

}  // namespace

// meSetInstanceSlot(list, index, src) (name proposed): the slot `index` of a class group's list set: a copy of src's
// bytes (nothing for a zero stride or a copy onto itself), or cleared without src.
void meSetInstanceSlot(ds::dsList_s* list, uint32_t index, const Ptr<supportPinataAnimTableClassInstance_s>* src) {
  const uint32_t stride = list->blockSize;
  uint8_t* slot = list->base.get() + stride * index;
  if (src != nullptr) {
    if (stride == 0 || slot == reinterpret_cast<const uint8_t*>(src)) {
      return;
    }
    std::memcpy(slot, src, stride);
    return;
  }
  std::memset(slot, 0, stride);
}
DETIP_NATIVE(sub_8255DF20, meSetInstanceSlot);

// meBuildTable(tag, asset): the table of the anim table asset's entries (anim::animTableAsset_s) the tag's stats have an
// anim for: per entry its label, the stats' aid for the anim and the event table (eight zero bytes without one), the
// entry's four floats and four bytes. A dinosaur's names take the player pinata's variant. Null when the tag has no
// stats or no entry applies. Retail quirk: a stats unit without data is left open.
anim::animTable_s* meBuildTable(int32_t tag, const anim::animTableAsset_s* asset) {
  stats::statsManagerUnit_s* unit = StatsOpen(tag);
  if (unit == nullptr) {
    return nullptr;
  }
  const stats::statsCommon_s* stats = unit->common;
  if (stats == nullptr) {
    return nullptr;
  }
  auto* table = static_cast<anim::animTable_s*>(gl::glMemAlloc(sizeof(anim::animTable_s)));
  gl::glMemClear1(table, 0, sizeof(anim::animTable_s));
  const bool dinosaur = tag == kTagDinosaur;
  for (const anim::animTableAssetEntry_s& assetEntry : asset->entries) {
    const anim::animTableAssetEntry_s* entry = &assetEntry;
    char anim[entity::kAidTextSize];
    const int32_t have = stats::statsCommonGetAid(stats, anim, entry->animName);
    if (dinosaur) {
      if (have == 0) {
        continue;
      }
      supportPinataAnimalDinosaurSetBodyTextureName(*player::playerGetPlayerPinataVariant(), anim);
    }
    if (have == 0) {
      continue;
    }
    const int32_t count = table->numEntries;
    anim::animTableEntry_s* records = nullptr;
    if (count > 0) {
      records = static_cast<anim::animTableEntry_s*>(gl::glMemRealloc(table->entries, static_cast<uint32_t>(count + 1) * sizeof(anim::animTableEntry_s)));
    } else {
      records = static_cast<anim::animTableEntry_s*>(gl::glMemAlloc(sizeof(anim::animTableEntry_s)));
    }
    table->entries = records;
    table->numEntries = count + 1;
    anim::animTableEntry_s* record = &records[count];
    libcmt::strncpy_s(record->label, kLabelSize, entry->label, kLabelSize - 1);
    asset::statsCommonGetStatsAidFromTag(entry->animName, record->animName);
    asset::statsCommonGetStatsAidFromTag(entry->eventTableName, record->eventTableName);
    record->animDuration = entry->animDuration;
    record->cycleStart = entry->cycleStart;
    record->tweenTime = entry->tweenTime;
    record->fadeTime = entry->fadeTime;
    record->playMode = entry->playMode;
    record->terminateMode = entry->terminateMode;
    record->blendMode = entry->blendMode;
    record->stream = entry->stream;
    uint8_t aid[kAidBytes];
    asset::statsCommonGetStatsAidFromTag(anim, aid);
    std::memcpy(record->animName, aid, kAidBytes);
    bool second = false;
    if (actor::IsAid(entry->eventTableName)) {
      char events[entity::kAidTextSize];
      int32_t found = stats::statsCommonGetAid(stats, events, entry->eventTableName);
      bool check = true;
      if (dinosaur) {
        if (found == 0) {
          check = false;
        } else {
          supportPinataAnimalDinosaurSetBodyTextureName(*player::playerGetPlayerPinataVariant(), events);
          uint8_t eventsAid[kAidBytes];
          asset::statsCommonGetStatsAidFromTag(events, eventsAid);
          found = asset::assetDbExists(eventsAid);
        }
      }
      if (check && found != 0) {
        uint8_t eventsAid[kAidBytes];
        asset::statsCommonGetStatsAidFromTag(events, eventsAid);
        std::memcpy(record->eventTableName, eventsAid, kAidBytes);
        second = true;
      }
    }
    if (!second) {
      std::memcpy(record->eventTableName, kNoAid, kAidBytes);
    }
  }
  StatsClose(unit);
  if (table->numEntries == 0) {
    gl::glMemFree(table);
    table = nullptr;
  }
  *player::playerGetPlayerPinataVariant() = 0;
  return table;
}
DETIP_NATIVE(sub_8255DFB0, meBuildTable);

}  // namespace detip::native::support
