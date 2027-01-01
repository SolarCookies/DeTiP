#pragma once

// ui_xui_ingame_startmenu, native: StartMenu's functions and the XDK check box helpers the link places beside them (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_startmenu_types.h"

namespace detip::native::ui {

int32_t StartMenu__CreateInstance(uiXuiHandle object, void** out);
uint32_t StartMenu__OnInit(uiStartMenu_s* self, void* init);
void StartMenu___MeUpdateTime(uiStartMenu_s* self);
void StartMenu__OnDestroy(uiStartMenu_s* self);
void StartMenu__OnTick(uiStartMenu_s* self, float seconds);
uint32_t StartMenu__OnPress(uiStartMenu_s* self, uiXuiHandle source);
void StartMenu__GameMessageHandler(uiStartMenu_s* self, obj::objMsg_s* msg);
void StartMenu___MeSetMode(uiStartMenu_s* self, uint32_t mode);
void StartMenu__SaveSettings(uiStartMenu_s* self);
uint32_t XuiCheckboxIsChecked(uiXuiHandle handle);
void XuiMessageGetCheckstate(uiXuiMessage_s* msg, uint32_t* data);
int32_t XuiCheckboxSetCheck(uiXuiHandle handle, uint32_t check);
void XuiMessageSetCheckstate(uiXuiMessage_s* msg, uint32_t* data, uint32_t check);

}  // namespace detip::native::ui
