#pragma once

// ui_xui_ingame_mateminigameborder, native: the mini game border's functions and the results scene's making (stage 1
// ui_xui_ingame_mateminigameborder.cpp), each marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigameborder_types.h"

namespace detip::native::ui {

// MateMiniGameBorder.
int32_t MateMiniGameBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t MateMiniGameBorder__OnInit(uiMateMiniGameBorder_s* self, void* initData);
void MateMiniGameBorder__OnDestroy(uiMateMiniGameBorder_s* self);
void MateMiniGameBorder__GameMessageHandler(uiMateMiniGameBorder_s* self, obj::objMsg_s* msg);
void MateMiniGameBorder___MeAppearSweptIn(uiMateMiniGameBorder_s* self);
void MateMiniGameBorder___MeFinished(uiMateMiniGameBorder_s* self);

// MateMiniGameResults.
int32_t MateMiniGameResults__CreateInstance(uiXuiHandle object, void** out);
uint32_t MateMiniGameResults__OnInit(uiMateMiniGameResults_s* self, const uiMateMiniGameResultsInit_s* init);
void MateMiniGameResults__OnDestroy(uiMateMiniGameResults_s* self);

}  // namespace detip::native::ui
