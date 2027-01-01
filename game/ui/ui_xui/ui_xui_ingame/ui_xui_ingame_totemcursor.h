#pragma once

// ui_xui_ingame_totemcursor, native: the totem cursor scene and the vision scene (stage 1 ui_xui_ingame_totemcursor.cpp).
// Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_totemcursor_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

// TotemCursor.
int32_t TotemCursor__CreateInstance(uiXuiHandle object, void** out);
uint32_t TotemCursor__OnInit(uiTotemCursor_s* self);
void TotemCursor__OnDestroy(uiTotemCursor_s* self);
void TotemCursor__OnDraw(uiTotemCursor_s* self);
uint32_t TotemCursor__OnPressing(uiTotemCursor_s* self, uiXuiHandle handle, uint32_t key);
void TotemCursor__GameMessageHandler(uiTotemCursor_s* self, obj::objMsg_s* msg);
void TotemCursor__meLockCameraToSelected(uiTotemCursor_s* self);

// Vision: CreateInstance and the message map are defined in ui_xui_ingame_totemcursor.cpp. OnInit (sub_82644B80, not
// decompiled in stage 1: the four elements found, the render target made at the "cam" element's size and the brush
// attached), OnDestroy (sub_82644D88) and OnTick (sub_82644E10) belong with stage 1 ui_xui_ingame.cpp and are declared
// here so the vision table can name them.
int32_t Vision__CreateInstance(uiXuiHandle object, void** out);
int32_t Vision__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t Vision__OnInit(uiVision_s* self);
void Vision__OnDestroy(uiVision_s* self);
void Vision__OnTick(uiVision_s* self);

}  // namespace detip::native::ui
