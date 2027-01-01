// imap_coord_list, native: lists of cell coordinates, sorted by the influence values of their cells. imapCoord_Serialise
// (imap_coord.cpp) waits for a native serialise module.

#include <cstdint>

#include "game/imap/imap.h"
#include "game/imap/imap_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

// The influence values of the cells of a and b, for the sort's map and influence.
void CellValues(const void* a, const void* b, float& valueA, float& valueB) {
  const imapCoordListCallbackContext_s* context = imapCoordListGetCallbackContext();
  const imapData_s* map = context->map->data;
  const uint32_t cellA = CellIndex(map, *static_cast<const imapCoord_s*>(a));
  const uint32_t cellB = CellIndex(map, *static_cast<const imapCoord_s*>(b));
  valueA = imapDataCellGetInfluenceValue(map, context->influenceIndex, cellA);
  valueB = imapDataCellGetInfluenceValue(map, context->influenceIndex, cellB);
}

}  // namespace

// The comparers' context (the guest's MeCallbackContext at 0x83A61698), made cleared on first use.
imapCoordListCallbackContext_s* imapCoordListGetCallbackContext() {
  static imapCoordListCallbackContext_s* const context = New<imapCoordListCallbackContext_s>();
  return context;
}

// meCompareCellsAscending(a, b): -1 when the cell of a has the lower value, 1 when the higher, else 0 (also for a
// NaN).
int32_t meCompareCellsAscending(const void* a, const void* b) {
  float valueA;
  float valueB;
  CellValues(a, b, valueA, valueB);
  if (valueA < valueB) {
    return -1;
  }
  return valueA > valueB ? 1 : 0;
}
DETIP_NATIVE(sub_824F24B0, meCompareCellsAscending);

// meCompareCellsDescending(a, b): 1 when the cell of a has the lower value, -1 when the higher, else 0 (also for a
// NaN).
int32_t meCompareCellsDescending(const void* a, const void* b) {
  float valueA;
  float valueB;
  CellValues(a, b, valueA, valueB);
  if (valueA < valueB) {
    return 1;
  }
  return valueA > valueB ? -1 : 0;
}
DETIP_NATIVE(sub_824F2548, meCompareCellsDescending);

}  // namespace detip::native::imap
