#pragma once

// ui_xui_ingame_mateminigame, native: the mini game hud's and the results' functions (stage 1
// ui_xui_ingame_mateminigame.cpp), each marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_mateminigame_types.h"

namespace detip::native::ui {

// MateMiniGame.
int32_t MateMiniGame__CreateInstance(uiXuiHandle object, void** out);
uint32_t MateMiniGame__OnInit(uiMateMiniGame_s* self, const uiMateMiniGameInit_s* init);
void MateMiniGame__Reset(uiMateMiniGame_s* self, float seconds);
void MateMiniGame__OnDestroy(uiMateMiniGame_s* self);
void MateMiniGame__OnTick(uiMateMiniGame_s* self, float seconds);
void MateMiniGame__SetClockEnabled(uiMateMiniGame_s* self, uint32_t on);
void MateMiniGame__SetTimerValue(uiMateMiniGame_s* self, float seconds);
void MateMiniGame__DecrementLife(uiMateMiniGame_s* self);
void MateMiniGame__MeShowAll(uiMateMiniGame_s* self);
void MateMiniGame__SetMoneyValue(uiMateMiniGameResults_s* self, float value);

// MateMiniGameResults (its CreateInstance, OnInit and OnDestroy in ui_xui_ingame_mateminigameborder.h).
void MateMiniGameResults__OnOpenShow(uiMateMiniGameResults_s* self);
void MateMiniGameResults__OnClosing(uiMateMiniGameResults_s* self);
void MateMiniGameResults___MePlaySwipeSfx(uiMateMiniGameResults_s* self);
void MateMiniGameResults__SetTotalTime(uiMateMiniGameResults_s* self, float seconds);
void MateMiniGameResults__SetFinishTime(uiMateMiniGameResults_s* self, float seconds);
void MateMiniGameResults__SetHeartsRemaining(uiMateMiniGameResults_s* self, uint32_t count);
void MateMiniGameResults__SetCoinBonus(uiMateMiniGameResults_s* self, uint32_t count);
void MateMiniGameResults__GameMessageHandler(uiMateMiniGameResults_s* self, obj::objMsg_s* msg);

}  // namespace detip::native::ui
