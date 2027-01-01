#pragma once

// game_digitalobjects, native: what the digital objects call that has no native version yet. Declared only, with the
// guest symbol or address each stands for; declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "game/support/support_core_types.h"
#include "platform/platform_win32.h"

namespace detip::native::net {
struct netPackInst_s;
}  // namespace detip::native::net

namespace detip::native::platform::online {

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// action_netsync_pending.h.)
net::netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen (the tutorial holds
// the offers back meanwhile). Read inline. (As in cursor_cookiecutter_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

}  // namespace detip::native::support

namespace detip::native::player {

// The players' box keys (the nine bytes at 0x83DC1F70). Read inline. (As in cursor_pending.h.)
const int8_t* playerMainGetKeys();

}  // namespace detip::native::player
