// game_live search results, native: see the header.

#include "game/game_live/game_live_search_result.h"

#include "game/game_live/game_live_types.h"
#include "game/live/live_types.h"

namespace detip::native::live {

namespace {

// The join kind a null result reads as: closed (the Live unpack's kind for a session that takes no one).
constexpr uint32_t kJoinKindClosed = 3;

const game::gameLiveSessionInfo_s* InfoOf(const liveSearchResult_s* result) {
  return reinterpret_cast<const game::gameLiveSessionInfo_s*>(result);
}

}  // namespace

liveSearchResult_s* liveSearchResultsUnitGetResult(const liveSearchResultsUnit_s* node) {
  return node != nullptr ? reinterpret_cast<liveSearchResult_s*>(node->data.get()) : nullptr;
}

const char16_t* liveSearchResultGetHostName(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->tag : u"";
}

uint64_t liveSearchResultGetXuid(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->xuid : 0u;
}

uint32_t liveSearchResultGetOpenSlots(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->openSlots : 0u;
}

uint32_t liveSearchResultGetJoinKind(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->joinKind : kJoinKindClosed;
}

uint32_t liveSearchResultGetLevel(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->level : 0u;
}

uint32_t liveSearchResultGetValueBand(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->valueBand : 0u;
}

uint32_t liveSearchResultGetGardenValue(const liveSearchResult_s* result) {
  return result != nullptr ? InfoOf(result)->gardenValue : 0u;
}

}  // namespace detip::native::live
