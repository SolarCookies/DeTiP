#pragma once

// ui_xui_ingame_bag_display, native: the bag display's functions (stage 1 ui_xui_ingame_bag_display.cpp), each marked
// with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

void BagDisplay__SetButtonsEnabled(uiXuiScrollyList_s* list, uint32_t enable);
int32_t BagDisplay__CreateInstance(uiXuiHandle object, void** out);
uint32_t BagDisplay__OnInit(uiBagDisplay_s* self, const uiBagDisplayInit_s* init);
void BagDisplay__OnDestroy(uiBagDisplay_s* self);
void BagDisplay__OnTick(uiBagDisplay_s* self, float step);
void BagDisplay__ShowErrorText(uiBagDisplay_s* self, const char* key, uint32_t hold);
void BagDisplay__RefreshItem(uiBagDisplay_s* self, uint32_t index);
void BagDisplay___MeSetButtonPosition(uiBagDisplay_s* self, const ml::mlVec* position);
void BagDisplay__SelectEntry(uiXuiScrollyList_s* list, uint32_t index, uint32_t frames, uint32_t repeat, void* bag);
uint32_t BagDisplay__CloseThunk(uiXuiScene_s* scene);

}  // namespace detip::native::ui
