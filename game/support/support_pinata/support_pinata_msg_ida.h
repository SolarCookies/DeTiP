#pragma once

// support pinata msg (from the IDB), native (stage 2): supportPinataMsg_Send_QueryPlayerStatForPlayer (retail
// 0x8258ABE8, never decompiled in stage 1 game/support/support_pinata/support_pinata_msg.cpp, converted straight from
// the IDB).

#include <cstdint>

namespace detip::native::player {

struct playerInst_s;  // a player (game/player)

}  // namespace detip::native::player

namespace detip::native::support {

uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support
