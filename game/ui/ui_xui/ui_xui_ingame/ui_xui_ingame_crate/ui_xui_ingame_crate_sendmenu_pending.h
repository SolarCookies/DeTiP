#pragma once

// ui_xui_ingame_crate_sendmenu, native: what the crate's send menu calls that has no native version yet, copied word for
// word from the pending headers that declare it (as noted), or declared here from the guest function.

#include <cstdint>

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760). (As in
// entity_scenecontrol_pinata_helperchars_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// lstrlenW(text) (sub_82B0A598). (As in cursor_tool_bag_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveFriendsListInst_s;
using liveFriendsList_s = liveFriendsListInst_s;  // as game/live/live_types.h names it

// liveFriendsListInit(out, user, properties) (sub_8222CE90): a friends list made for the user (the properties say which
// friends: 61 the accepted ones and the user, 64 the user alone) and its enumeration started; the list put in *out.
// liveFriendsListTick(list) (sub_8222D148), liveFriendsListRelease(list) (sub_8222CEE8) and its count (+4, native
// liveFriendsListGetCount). (As in game/live/live.h.)
void liveFriendsListInit(liveFriendsList_s** out, uint32_t user, uint32_t properties);
int32_t liveFriendsListTick(liveFriendsList_s* list);
void liveFriendsListRelease(liveFriendsList_s* list);
uint32_t liveFriendsListGetCount(const liveFriendsList_s* list);

// liveSessionInstIsClient(session) (sub_821C21A8). (As in ui_xui_pinata_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::platform::online {

// XShowGamerCardUI(user, xuid) (sub_82AFD150). (As in ui_xui_ingame_competition_pending.h.)
uint32_t ShowGamerCardUI(uint32_t user, uint64_t xuid);

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in support_pinata_shop_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0). (As in entity_scenecontrol_pinata_garden_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

}  // namespace detip::native::ui
