#pragma once

// ui_xui_ingame_buttonmenu, native: what ButtonMenu and its proxy call that has no native version yet, or whose native
// version sits in a header that can not be included beside these (each copied word for word, as noted). Declared only,
// with the guest symbol each stands for.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorMain_s;
struct cursorMarker_s;

// cursorMarkerGetPickedUp(marker) (sub_822DF9D0): what the marker carries. (As in cursor_pending.h.)
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors. (As in cursor_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// A marker's fields read inline (the marker, stage 1 cursor_marker.cpp, has no native layout yet): its kind (+0; 4
// carries both colour arrays lit) and its two wedge avatars (+36, +40).
inline constexpr int32_t kCursorMarkerKindFull = 4;
int32_t cursorMarkerGetKind(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t index);

}  // namespace detip::native::cursor

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8). (As in ui_xui_pinata_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// pinatajuiceGetPickedUp(juice) (sub_82519E50): native in entity_strategy_pinata_animal_controller.cpp. (As in
// entity_avatar_pinata_cursor_pending.h.)
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;

// The players' box keys (the nine bytes at 0x83DC1F70). Read inline. (As in cursor_pending.h.)
const int8_t* playerMainGetKeys();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in support_pinata_shop_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::entity {

// XuiControlSetEnable (sub_82368730): native in entity_avatar_pinata_slotmachine_display.cpp. (As in
// entity_avatar_pinata_slotmachine.h.)
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// XuiClass_Scene_Pinata__GetObjectFromHandle(handle) (sub_823D0940): native in entity_scenecontrol_pinata_frontend.cpp.
// (As in entity_scenecontrol_pinata_frontend.h, which can not be included beside the support headers.)
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::ui {

// The copies of XuiElementIsShown (sub_825E8740) and XuiControlIsEnabled (sub_8262EAD0) the game links: native in
// ui_xui_ingame_competition_options.cpp. (As in ui_xui_ingame_competition.h, which can not be included beside the UI
// classes' headers.)
uint32_t XuiElementIsShown_825E8740(uiXuiHandle element);
uint32_t XuiControlIsEnabled_8262EAD0(uiXuiHandle control);

// ButtonMenu::_MeGetButtonText(menu) (sub_825E85A8, the table's +0x8C): native in
// ui_xui_ingame_competition_options.cpp. (As in ui_xui_ingame_competition.h.)
const char16_t* ButtonMenu__MeGetButtonText(uiButtonMenu_s* self);

// XuiElementSetOpacity(element, opacity) (sub_82290758): the game's copy of CXuiElement::SetOpacity, given the element's
// handle field.
void XuiElementSetOpacity(const uiXuiHandle* element, float opacity);

// The ui game's say on the button menu (stage 1 game/ui/ui_game.cpp): uiGameCanShowButtonMenu() (sub_825AFC68),
// uiGameShouldShowButtonMenu() (sub_825AFD70), uiGameCanDoButtonMenuAction(player) (sub_825AF558) and
// uiGameCanDoButtonMenuPress() (sub_825AF630).
int32_t uiGameCanShowButtonMenu();
int32_t uiGameShouldShowButtonMenu();
int32_t uiGameCanDoButtonMenuAction(uint32_t player);
int32_t uiGameCanDoButtonMenuPress();

// uiGameCanDoCursorAction(a) (sub_825AF3F0). (As in ui_xui_pinata_pending.h.)
uint32_t uiGameCanDoCursorAction(uint32_t a);

// The constant name tables the button menu builds its texts' names from: an action id's tag name (0x82BDAAA8, a
// pointer per action id) and an action group's (juice mode's) name (0x82BDAE18, a pointer per mode). Read inline.
const char* uiActionGetTagName(uint32_t action);
const char* uiActionGetModeName(uint32_t mode);

// A button's action (XuiClass_Button_c +592, unknown_250 in ui_xui_class_controls_types.h): the action record the button
// menu has the button show, null for none. Read and written inline; it belongs in uiXuiButton_s as a Ptr.
uiButtonMenuAction_s* uiXuiButtonGetAction(const uiXuiButton_s* button);
void uiXuiButtonSetAction(uiXuiButton_s* button, uiButtonMenuAction_s* action);

}  // namespace detip::native::ui
