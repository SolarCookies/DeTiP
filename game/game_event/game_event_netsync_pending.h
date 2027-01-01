#pragma once

// game_event net sync, native: what the game event messages call that has no native version yet. Declared only, with
// the guest symbol each stands for.

#include <cstdint>

#include "game/game/game.h"                   // game::gameIdFindOwner
#include "game/game_event/game_event_send.h"  // game::gameEventSend*

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag): the localised name of a tag. (As in cursor_marker_shop_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::platform::online {

struct liveSessionInst_s;

// liveSessionGroupSendMessage(session, a, b, c, msgId, channel, d, data, bits, e) (sub_82234160). (As in
// cursor_netsync_pending.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t a, uint32_t b, uint32_t c, uint32_t msgId, uint32_t channel, uint32_t d, const void* data, uint32_t bits, uint32_t e);

}  // namespace detip::native::platform::online
