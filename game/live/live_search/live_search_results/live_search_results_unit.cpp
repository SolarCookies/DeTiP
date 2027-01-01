// live_search_results_unit, native: one search result (stage 1
// game/live/live_search/live_search_results/live_search_results_unit.cpp): the session's ids and host address, and the
// data the game parsed from it.

#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

// liveSearchResultsUnitInit(unitPtr, dataSize): *unitPtr becomes a new unlinked result with a data buffer of
// dataSize bytes, both from the process heap.
void liveSearchResultsUnitInit(Ptr<liveSearchResultsUnit_s>* unitPtr, uint32_t dataSize) {
  liveSearchResultsUnit_s* unit = static_cast<liveSearchResultsUnit_s*>(liveMemAlloc(sizeof(liveSearchResultsUnit_s)));
  unit->dataSize = dataSize;
  *unitPtr = unit;
  uint8_t* data = static_cast<uint8_t*>(liveMemAlloc(dataSize));
  liveSearchResultsUnit_s* result = *unitPtr;
  result->data = data;
  result->link.prevPtr = nullptr;
  result->link.nextPtr = nullptr;
}
DETIP_NATIVE(sub_82233C48, liveSearchResultsUnitInit);

// liveSearchResultsUnitRelease(unit): the data freed, the unit unlinked and freed.
void liveSearchResultsUnitRelease(liveSearchResultsUnit_s* unit) {
  uint8_t* data = unit->data;
  if (data != nullptr) {
    liveMemFree(data);
    unit->data = nullptr;
  }
  Unlink(&unit->link);
  liveMemFree(unit);
}
DETIP_NATIVE(sub_82233CC8, liveSearchResultsUnitRelease);

// liveSearchResultsUnitSetup(unit, xnaddr, xnkid, xnkey, data, a) (name proposed): the result's parsed data, host
// address, session id and key copied in.
void liveSearchResultsUnitSetup(liveSearchResultsUnit_s* unit, const platform::online::XnAddr_s* xnaddr, const platform::online::XnKid_s* xnkid, const platform::online::XnKey_s* xnkey, const void* data, uint32_t a) {
  const uint32_t size = unit->dataSize;
  uint8_t* buffer = unit->data;
  if (size != 0 && buffer != data) {
    std::memcpy(buffer, data, size);
  }
  unit->info.hostAddress = *xnaddr;
  unit->info.sessionId = *xnkid;
  unit->info.keyExchangeKey = *xnkey;
}
DETIP_NATIVE(sub_82233D48, liveSearchResultsUnitSetup);

}  // namespace detip::native::live
