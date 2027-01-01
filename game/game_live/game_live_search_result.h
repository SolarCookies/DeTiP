#pragma once

// game_live search results, native: what the front end's search list, the star menu's quick search, the competition
// lobby and the shop's search list read from a live search result. The live module keeps each result's parsed data
// opaque (liveSearchResultsUnit_s::data); it is the game's gameLiveSessionInfo_s, which the game's parse callbacks fill
// (gameLiveSessionPropertiesUnpackForSystemLink and ...ForLive). The guest reads its words inline, at the offsets noted.
// Light on purpose: no game_live or live header, so the ui and support files that clash with those can include it.
//
// A null result reads as a closed session with nothing in it: past the last result the guest reads a null node's data
// through low guest addresses, which natively are a null result.

#include <cstdint>

namespace detip::native::live {

struct liveSearchResultsUnit_s;
struct liveSearchResult_s;  // a result's parsed data: the game's gameLiveSessionInfo_s

// The parsed data of a result node (+8), null for a null node.
liveSearchResult_s* liveSearchResultsUnitGetResult(const liveSearchResultsUnit_s* node);

// The host's gamertag (+0), its XUID (+0x20), the open slots (+0x28), the join kind (+0x34: 0 open to all, which the
// lists show), the host's level (+0x38), its title category (+0x3C) and its garden value (+0x40).
const char16_t* liveSearchResultGetHostName(const liveSearchResult_s* result);
uint64_t liveSearchResultGetXuid(const liveSearchResult_s* result);
uint32_t liveSearchResultGetOpenSlots(const liveSearchResult_s* result);
uint32_t liveSearchResultGetJoinKind(const liveSearchResult_s* result);
uint32_t liveSearchResultGetLevel(const liveSearchResult_s* result);
uint32_t liveSearchResultGetValueBand(const liveSearchResult_s* result);
uint32_t liveSearchResultGetGardenValue(const liveSearchResult_s* result);

}  // namespace detip::native::live
