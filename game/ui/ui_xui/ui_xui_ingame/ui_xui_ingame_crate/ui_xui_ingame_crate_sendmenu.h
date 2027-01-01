#pragma once

// ui_xui_ingame_crate_sendmenu, native: the crate's display box's and send menu's functions, and the gamer tag list's
// class lookup the link places beside them (each marked with its guest symbol where it is defined). The picture in
// picture scene calls XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_types.h"

namespace detip::native::ui {

int32_t CrateDisplayBox__CreateInstance(uiXuiHandle object, void** out);
uint32_t CrateDisplayBox__OnInit(uiCrateDisplayBox_s* self, void* init);
void CrateDisplayBox__OnDestroy(uiCrateDisplayBox_s* self);
uint32_t CrateDisplayBox__SetItemTexture(uiCrateDisplayBox_s* self, const uint8_t* aid);
uint32_t CrateSendMenu__MeCanOpen();
uiXuiBlockList_s* XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList(uiXuiHandle handle);
int32_t CrateSendMenu__CreateInstance(uiXuiHandle object, void** out);
uint32_t CrateSendMenu__OnInit(uiCrateSendMenu_s* self, const uiCrateSendMenuInit_s* init);
void CrateSendMenu__OnDestroy(uiCrateSendMenu_s* self);
void CrateSendMenu__OnTick(uiCrateSendMenu_s* self);
void CrateSendMenu__GameMessageHandler(uiCrateSendMenu_s* self, obj::objMsg_s* msg);
void CrateSendMenu__SetMode(uiCrateSendMenu_s* self, uint32_t mode);

}  // namespace detip::native::ui
