#pragma once

// achievement, native: what the achievement queues call that has no native version yet. Declared only, with the guest
// symbol each stands for; where another pending header already declares one, the declaration here is the same. The
// online service's calls are in game/live/live_online_pending.h.

#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::player {
struct playerInst_s;
}

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (As in cursor_cookiecutter_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game
