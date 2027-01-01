// stats_manager, native: the stats assets, loaded on demand by pinata tag and kept with a reference count.

#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/table/table_types.h"
#include "game/tags/tags.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::stats {

namespace {

constexpr const char* kStatsLabel = "statspinata";  // 0x8213CED0
constexpr int32_t kClassResetField = 28;            // the class whose stats have field684 cleared on load
constexpr uint32_t kAidArraySize = 1000;            // what statsManagerInit asks assetIdArrayAllocX for

}  // namespace

// statsManagerGetWorkspace(): the stats manager (the guest's at 83D1B954), made cleared on first use.
statsManager_s* statsManagerGetWorkspace() {
  static statsManager_s* const manager = New<statsManager_s>();
  return manager;
}

// statsManagerInit(): once: room in the container for a unit per stats asset there is, and the empty lookup by tag.
void statsManagerInit() {
  statsManager_s* manager = statsManagerGetWorkspace();
  if (manager->initialised != 0) {
    return;
  }
  char pattern[kAidTextSize];
  game::gameAssetRefGetAidString(kStatsLabel, pattern);
  asset::assetIdArray_s* aids = asset::assetIdArrayAllocX(kAidArraySize, 0);
  asset::assetDbGetList(aids, pattern);
  const uint32_t count = aids->aidList.listSize;
  asset::assetIdArrayFree(aids);
  ds::dsMemoryContainerConstruct(&manager->list, count * static_cast<uint32_t>(sizeof(statsManagerUnit_s)));
  manager->lookup = static_cast<Ptr<statsManagerUnit_s>*>(gl::glMemAllocCleared(statsManagerLookupEntries() * static_cast<uint32_t>(sizeof(Ptr<statsManagerUnit_s>))));
  manager->initialised = 1;
}
DETIP_NATIVE(sub_8254C6C8, statsManagerInit);

uint32_t statsManagerLookupEntries() {
  return static_cast<uint32_t>(tags::End());
}

void statsManagerClearLookup() {
  statsManager_s* manager = statsManagerGetWorkspace();
  gl::glMemClear1(manager->lookup, 0, static_cast<uint32_t>(statsManagerLookupEntries() * sizeof(Ptr<statsManagerUnit_s>)));
}

// meLoadStats(tag): the unit of tag's stats with one more reference, its asset opened on first use; null when the tag
// has no class or no stats asset. The tag indexes the lookup unchecked, as in the original.
statsManagerUnit_s* meLoadStats(int32_t tag) {
  statsManager_s* manager = statsManagerGetWorkspace();
  Ptr<statsManagerUnit_s>& slot = manager->lookup.get()[tag];
  statsManagerUnit_s* unit = slot.get();
  if (unit == nullptr) {
    if (support::supportPinataTagClassify(tag) == kClassNone) {
      return nullptr;
    }
    char aidString[kAidTextSize];
    statsCommonGetStatsAidFromTag(tag, aidString);
    uint8_t aid[kAidSize];
    asset::statsCommonGetStatsAidFromTag(aidString, aid);
    if (asset::assetDbExists(aid) == 0) {
      return nullptr;
    }
    auto* stats = static_cast<statsCommon_s*>(asset::assetManOpen(aidString));
    if (stats == nullptr) {
      return nullptr;
    }
    stats->ownTag = tag;
    const int32_t tagClass = support::supportPinataTagClassify(tag);
    if (tagClass != kClassNone && tagClass == kClassResetField) {
      stats->hasAStarOccupancy = 0;
    }
    // Aligned as the guest's 4 in 32 bit pointer mode.
    unit = static_cast<statsManagerUnit_s*>(ds::dsMemoryContainerAlloc(&manager->list, static_cast<uint32_t>(sizeof(statsManagerUnit_s)), 1, static_cast<int32_t>(alignof(statsManagerUnit_s))));
    unit->tag = tag;
    unit->refCount = 0;
    unit->common = stats;
    // The original prints the stats aid once more here and never reads it.
    char unused[kAidTextSize];
    statsCommonGetStatsAidFromTag(tag, unused);
    slot = unit;
  }
  unit->refCount += 1;
  return unit;
}
DETIP_NATIVE(sub_8254C750, meLoadStats);

}  // namespace detip::native::stats
