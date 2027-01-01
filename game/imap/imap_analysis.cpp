// imap_analysis, native: searches of an influence map's cells by their influence value.
//
// The original passes these searches' arguments in whatever registers and stack slots its callers had them in; the
// registers they never read are left out here, and the stack arguments (the scene, the list, the cell out) are plain
// parameters.

#include <cmath>
#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::imap {

namespace {

namespace fpu = ml::fpu;

// The range a threshold search leaves open on the side it does not bound.
constexpr float kRangeLow = -1.0f;  // 0x820F5ABC
constexpr float kRangeHigh = 1.0f;  // 0x8215C734

// imapAnalysisFindAboutThreshold's flags: 0x1 at or above the threshold, else 0x2 at or below it; 0x8, 0x10 and 0x20
// pass on as the search's flags.
constexpr uint32_t kFlagAbove = 0x1;
constexpr uint32_t kFlagBelow = 0x2;
constexpr uint32_t kPassedOnFlags[] = {0x8, 0x10, 0x20};

// The search flags of imapAnalysisFindWithinRangeInclusive: 0x8 keeps only cells with an unoccupied A* spot, 0x10 and
// 0x20 sort the cells found by their value, ascending or descending.
constexpr uint32_t kFlagUnoccupied = 0x8;
constexpr uint32_t kFlagSortAscending = 0x10;
constexpr uint32_t kFlagSortDescending = 0x20;

constexpr float kNearestTarget = -1.0f;  // 0x820F5ABC: the value the nearest search closes on
constexpr float kNearestNoneYet = 2.0f;  // 0x820E6F80: the best value before any cell is found

// supportPinataIMapCellGetUnoccupiedAStarWp's region mode for the nearest search.
constexpr uint32_t kNearestRegionMode = 3;

// The value of the map's first influence in the cell at coord into value; false (value 0) when the cell has no storage
// for it.
bool FirstInfluenceValue(const imapData_s* data, const imapCoord_s& coord, float& value) {
  const uint8_t* const storage = ValueStorage(data, 0, data->depth * coord.z + coord.x);
  if (storage == nullptr) {
    value = 0.0f;
    return false;
  }
  const imapInfluenceCommon_s* influence = InfluenceAt(data->cellFormat, 0);
  value = StorageOf(influence).get(storage, influence);
  return true;
}

// Sorts the cells found by their value with compare, the map named in the comparers' context.
void SortCells(const imapInst_s* map, ds::dsList2_s* list, crt::CompareFunc compare) {
  imapCoordListCallbackContext_s* const context = imapCoordListGetCallbackContext();
  context->map = map;
  context->influenceIndex = 0;
  if (list->top > list->base) {
    crt::qsort(list->base, list->listSize, list->blockSize, compare);
  }
}

}  // namespace

// imapAnalysisFindNearestList(map, from, to, scene, list): the cells between from and to (inclusive) whose first
// influence is nearest -1, among values not below -1 (a cell without storage counts as 0), and that have an unoccupied
// A* spot. list (a new dsList2_s of imapCoord_s) keeps the cells of the best value found so far and is emptied whenever
// a closer one turns up. 1 when any was found, else 0 with list destroyed.
uint32_t imapAnalysisFindNearestList(const imapInst_s* map, const imapCoord_s* from, const imapCoord_s* to, app::appScene_s* scene, ds::dsList2_s* list) {
  const imapData_s* data = map->data;
  imapCoord_s coord;
  mlVec spot;
  uint32_t found = 0;
  ds::dsList2ConstructX(list, sizeof(imapCoord_s), 0, 0);
  float best = kNearestNoneYet;
  for (coord.x = from->x; !(coord.x > to->x); coord.x = coord.x + 1) {
    for (coord.z = from->z; !(coord.z > to->z); coord.z = coord.z + 1) {
      float value;
      if (FirstInfluenceValue(data, coord, value) && value < kNearestTarget) {
        continue;
      }
      // The nearer to -1 of the value and the best so far; a NaN value is never nearer.
      const float nearer = std::fabs(kNearestTarget - value) > std::fabs(kNearestTarget - best) ? best : value;
      if (!(value == nearer)) {
        continue;
      }
      if (support::supportPinataIMapCellGetUnoccupiedAStarWp(map, &coord, &spot, kNearestRegionMode, 0.0f, 0, scene) == 0) {
        continue;
      }
      if (!(best == value)) {
        list->listSize = 0;
        list->top = list->base;
        best = value;
      }
      ds::dsList2InsertAndSetBlock(list, &coord);
      found = 1;
    }
  }
  if (found == 0) {
    ds::dsList2Destruct(list);
  }
  return found;
}
DETIP_NATIVE(sub_824F0DA0, imapAnalysisFindNearestList);

// imapAnalysisFindWithinRangeInclusive(map, flags, regionMode, low, high, scene, list): every cell of the map whose
// first influence lies in [low, high) or equals high (a cell without storage counts as 0), with flag 0x8 only those
// with an unoccupied A* spot in regionMode, into list (a new dsList2_s of imapCoord_s), sorted by value with flag 0x10
// (ascending) or 0x20 (descending). 1 when any was found, else 0 with list destroyed.
uint32_t imapAnalysisFindWithinRangeInclusive(const imapInst_s* map, uint32_t flags, uint32_t regionMode, float low, float high, app::appScene_s* scene, ds::dsList2_s* list) {
  const imapData_s* data = map->data;
  imapCoord_s coord;
  mlVec spot;
  uint32_t found = 0;
  // Retail quirk: a map with no columns or rows wraps the last index to 0xFFFFFFFF.
  const uint32_t lastX = data->width - 1;
  const uint32_t lastZ = data->depth - 1;
  ds::dsList2ConstructX(list, sizeof(imapCoord_s), 0, 0);
  coord.x = 0;
  do {
    coord.z = 0;
    do {
      float value;
      FirstInfluenceValue(data, coord, value);
      const bool inRange = value == high || (!(value < low) && value < high);
      if (inRange && ((flags & kFlagUnoccupied) == 0 || support::supportPinataIMapCellGetUnoccupiedAStarWp(map, &coord, &spot, regionMode, 0.0f, 0, scene) != 0)) {
        ds::dsList2InsertAndSetBlock(list, &coord);
        found = 1;
      }
      ++coord.z;
    } while (!(coord.z > lastZ));
    ++coord.x;
  } while (!(coord.x > lastX));
  if (found == 0) {
    ds::dsList2Destruct(list);
  } else if ((flags & kFlagSortAscending) != 0) {
    SortCells(map, list, meCompareCellsAscending);
  } else if ((flags & kFlagSortDescending) != 0) {
    SortCells(map, list, meCompareCellsDescending);
  }
  return found;
}
DETIP_NATIVE(sub_824F1090, imapAnalysisFindWithinRangeInclusive);

// imapAnalysisFindAboutThreshold(map, flags, regionMode, scene, threshold, list): the cells whose value is at or above
// the threshold (flag 0x1) or at or below it (flag 0x2), through imapAnalysisFindWithinRangeInclusive with the other
// side left at -1 or 1 and the flags 0x8, 0x10 and 0x20 passed on. Its result.
uint32_t imapAnalysisFindAboutThreshold(const imapInst_s* map, uint32_t flags, uint32_t regionMode, app::appScene_s* scene, float threshold, ds::dsList2_s* list) {
  float low = kRangeLow;
  float high = kRangeHigh;
  if ((flags & kFlagAbove) != 0) {
    low = threshold;
  } else if ((flags & kFlagBelow) != 0) {
    high = threshold;
  }
  uint32_t passedOn = 0;
  for (const uint32_t flag : kPassedOnFlags) {
    passedOn |= flags & flag;
  }
  return imapAnalysisFindWithinRangeInclusive(map, passedOn, regionMode, low, high, scene, list);
}
DETIP_NATIVE(sub_824F12C0, imapAnalysisFindAboutThreshold);

// imapAnalysisFindNearestRandom(map, from, to, scene, out): one of the cells imapAnalysisFindNearestList finds, picked
// with the calling thread's random number generator, into out (cleared first). The search's result.
uint32_t imapAnalysisFindNearestRandom(const imapInst_s* map, const imapCoord_s* from, const imapCoord_s* to, app::appScene_s* scene, imapCoord_s* out) {
  ds::dsList2_s list;
  out->x = 0;
  out->z = 0;
  const uint32_t found = imapAnalysisFindNearestList(map, from, to, scene, &list);
  if (found == 0) {
    return found;
  }
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const uint32_t itemSize = list.blockSize;
  const float count = static_cast<float>(list.listSize);
  const float random = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
  const int32_t index = fpu::ConvertToInt32TowardZero(random * count);
  *out = *reinterpret_cast<const imapCoord_s*>(list.base.get() + static_cast<int32_t>(static_cast<uint32_t>(index) * itemSize));
  ds::dsList2Destruct(&list);
  return found;
}
DETIP_NATIVE(sub_824F0F80, imapAnalysisFindNearestRandom);

}  // namespace detip::native::imap
