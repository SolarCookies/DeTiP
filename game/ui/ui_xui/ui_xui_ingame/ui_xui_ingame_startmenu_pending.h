#pragma once

// ui_xui_ingame_startmenu, native: what StartMenu calls that has no native version yet, copied word for word from the
// pending headers that declare it (as noted).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in
// support_pinata_msg_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// wcsncat_s(dst, size, src, count) (sub_82AE05D8). (As in ui_xui_ingame_history_pending.h.)
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// A user of the live user group (0x82C4AC70, 72 bytes a user): its gamertag (+28). (As in cursor_cookiecutter_pending.h.)
const char16_t* liveUserGroupGetName(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in support_pinata_shop_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0). (As in entity_scenecontrol_pinata_garden_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiGameGotoFrontendEx(a) (sub_825B3CA0). (As in support_pinata_garden_pending.h.)
void uiGameGotoFrontendEx(uint32_t a);

// uiGameShowCredits(a) (sub_825B43D8) and uiGameCloseCredits() (sub_825B44D0). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
void uiGameShowCredits(uint32_t a);
void uiGameCloseCredits();

}  // namespace detip::native::ui
