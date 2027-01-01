// live_search_results, native: the list of search results, and the property lookup in an online search result
// (stage 1 game/live/live_search/live_search_results.cpp).

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 8204A4A0

}  // namespace

// liveSearchResultsRelease(): every result released and the list emptied.
void liveSearchResultsRelease() {
  liveSearchResults_s* results = liveSearchGetResults();
  ds::dsLinkedListNode_s* node = results->sentinel.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    liveSearchResultsUnitRelease(OwnerOf<liveSearchResultsUnit_s>(node));
    node = next;
  }
  ds::dsLinkedListNode_s* first = results->sentinel.nextPtr;
  ds::dsLinkedListNode_s* prev = results->sentinel.prevPtr;
  if (prev != nullptr) {
    prev->nextPtr = first;
  }
  if (results->sentinel.nextPtr) {
    results->sentinel.nextPtr->prevPtr = results->sentinel.prevPtr;
  }
  results->sentinel.prevPtr = nullptr;
  results->sentinel.nextPtr = nullptr;
  results->count = 0;
}
DETIP_NATIVE(sub_82233E40, liveSearchResultsRelease);

// liveSearchResultsAddResult(result, data, dataSize): a new result with the online search result's session info (60
// bytes) and the parsed data, put first in the list.
void liveSearchResultsAddResult(const platform::online::SessionSearchResult_s* result, const void* data, uint32_t dataSize) {
  Ptr<liveSearchResultsUnit_s> unitPtr;
  liveSearchResultsUnitInit(&unitPtr, dataSize);
  liveSearchResultsUnit_s* unit = unitPtr;
  std::memcpy(&unit->info, &result->info, sizeof(unit->info));
  const uint32_t size = unit->dataSize;
  uint8_t* buffer = unit->data;
  if (size != 0 && buffer != data) {
    std::memcpy(buffer, data, size);
  }
  liveSearchResults_s* results = liveSearchGetResults();
  LinkAfterFirst(&results->sentinel, &unit->link);
  ++results->count;
}
DETIP_NATIVE(sub_82233ED8, liveSearchResultsAddResult);

// liveSearchResultGetProperty(result, id) (name proposed): the value of the online search result's property of that
// id, or null.
platform::online::UserData_s* liveSearchResultGetProperty(const platform::online::SessionSearchResult_s* result, uint32_t id) {
  const uint32_t count = result->propertyCount;
  platform::online::UserProperty_s* properties = result->properties;
  for (uint32_t i = 0; i < count; ++i) {
    if (properties[i].propertyId == id) {
      return &properties[i].value;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82233FB8, liveSearchResultGetProperty);

// liveSearchResultsTickUnits() (name proposed): the 16 byte units in front of the session workspace count their timer
// down by the frame time; one whose timer ran out is removed.
void liveSearchResultsTickUnits() {
  ds::dsList2_s* list = liveSessionGetTimedUnits();
  uint8_t* top = list->top;
  uint8_t* end = top;
  for (uint8_t* unit = list->base; unit < end; unit += sizeof(liveSessionTimedUnit_s)) {
    float& timer = reinterpret_cast<liveSessionTimedUnit_s*>(unit)->timer;
    const float before = timer;
    if (before > 0.0f) {
      const float left = before - app::appGetDeltaTick();
      timer = left;
      if (!(left > 0.0f)) {
        timer = 0.0f;
      }
      top = list->top;
    }
    if (!(timer < kExpired)) {
      continue;
    }
    const uint16_t blockSize = list->blockSize;
    uint8_t* last = top - blockSize;
    if (unit < last) {
      std::memmove(unit, unit + blockSize, static_cast<size_t>(last - unit));
      top = list->top;
    }
    unit -= sizeof(liveSessionTimedUnit_s);
    const uint16_t size = list->blockSize;
    end -= sizeof(liveSessionTimedUnit_s);
    list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFF);
    top -= size;
    list->top = top;
  }
}
DETIP_NATIVE(sub_82234010, liveSearchResultsTickUnits);

liveSearchResultsUnit_s* liveSearchResultsGetFirst() {
  ds::dsLinkedListNode_s* const first = liveSearchGetResults()->sentinel.nextPtr;
  return first != nullptr ? OwnerOf<liveSearchResultsUnit_s>(first) : nullptr;
}

int32_t* liveSearchResultsGetCount() {
  return &liveSearchGetResults()->count;
}

liveSearchResultsUnit_s* liveSearchResultsUnitGetNext(const liveSearchResultsUnit_s* node) {
  ds::dsLinkedListNode_s* const next = node->link.nextPtr;
  return next != nullptr ? OwnerOf<liveSearchResultsUnit_s>(next) : nullptr;
}

}  // namespace detip::native::live
