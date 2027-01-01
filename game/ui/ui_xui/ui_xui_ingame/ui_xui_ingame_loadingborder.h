#pragma once

// ui_xui_ingame_loadingborder, native: the loading border's functions (stage 1 ui_xui_ingame_loadingborder.cpp), each
// marked with its guest symbol where it is defined, and the accessors of its statics (native only). Other modules call
// the random tip and background (the competition border, the data transfer screen).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder_types.h"

namespace detip::native::ui {

// The loading border's statics: the border showing (0x83E9A1C4), the seconds a tip shows (the params at 0x83E9A1C8,
// their +0), the tips list (0x83E9A1D0, which uiXuiIngameUnRegisterClasses destroys) and the count of loading screens
// (0x83E9A1D4). Native only.
uiLoadingBorder_s*& LoadingBorderActive();
ds::dsList2_s*& LoadingBorderTips();
float LoadingBorderGetTipSeconds();
uint32_t* LoadingBorderGetScreenCount();

int32_t LoadingBorder__CreateInstance(uiXuiHandle object, void** out);
int32_t LoadingBorder__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uint32_t LoadingBorder__OnInit(uiLoadingBorder_s* self);
void LoadingBorder__OnDestroy(uiLoadingBorder_s* self);
void LoadingBorder_MeGetRandomTipText(char16_t* text, uint32_t size);
void LoadingBorder_MeGetRandomBackground(char* aid);
void LoadingBorder__OnDraw(uiLoadingBorder_s* self);
void LoadingBorder__OnTick(uiLoadingBorder_s* self);
uint32_t LoadingBorder___MeCanEnterGarden(uiLoadingBorder_s* self);
void LoadingBorder__GameMessageHandler(uiLoadingBorder_s* self, obj::objMsg_s* msg);
void LoadingBorder___MeSetLoadingBorderMode(uiLoadingBorder_s* self, uint32_t mode);
void LoadingBorder___MePlayLeavesSfx(uiLoadingBorder_s* self);
void LoadingBorder___MeAppearSweptIn(uiLoadingBorder_s* self);
void LoadingBorder___MeAppearSweptOut(uiLoadingBorder_s* self);
void LoadingBorder___MeDisappearSweptIn(uiLoadingBorder_s* self);
void LoadingBorder___MeFinished(uiLoadingBorder_s* self);
void LoadingBorder__InitStaticData();
void LoadingBorder__PanicButton(uiLoadingBorder_s* self, uint32_t reason, uint32_t quiet);
void LoadingBorder__CancelSave();

}  // namespace detip::native::ui
