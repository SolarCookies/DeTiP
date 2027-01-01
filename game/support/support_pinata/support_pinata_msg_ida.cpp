// support_pinata_msg_ida, native: a player's stat asked for. Retail 0x8258ABE8, never decompiled in stage 1
// game/support/support_pinata/support_pinata_msg.cpp, so converted straight from the IDB.

#include "game/support/support_pinata/support_pinata_msg_ida.h"

#include "core/native.h"
#include "game/cheats/cheats_garden.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/player/player.h"

namespace detip::native::support {

namespace {

// Message 646: a player stat asked for (+4 the stat, +8 the answer, 0 until the player fills it).
constexpr uint32_t kMsgQueryPlayerStat = 646;

struct supportPinataMsgQueryPlayerStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  uint32_t value;
};

}  // namespace

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player): the player's value of the stat, 0 without a player.
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player) {
  if (uint32_t answer = 0; cheats::cheatsPlayerStatAnswer(stat, &answer)) {  // native only: the cheat All Totems (game/cheats)
    return answer;
  }
  if (player == nullptr) {
    return 0;
  }
  supportPinataMsgQueryPlayerStat_s msg;
  obj::objMsgInit(&msg.header, kMsgQueryPlayerStat);
  msg.stat = stat;
  msg.value = 0;
  player::playerInstSendMessage(player, &msg);
  return msg.value;
}
DETIP_NATIVE(sub_8258ABE8, supportPinataMsg_Send_QueryPlayerStatForPlayer);

}  // namespace detip::native::support
