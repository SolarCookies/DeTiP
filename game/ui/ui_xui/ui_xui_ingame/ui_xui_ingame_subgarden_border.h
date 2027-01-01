#pragma once

// ui_xui_ingame_subgarden_border, native: the sub garden borders' functions (stage 1 ui_xui_ingame_subgarden_border.cpp,
// _arctic.cpp, _desert.cpp and _main.cpp), each marked with its guest symbol where it is defined, and their three
// tables (native only).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border_types.h"

namespace detip::native::ui {

// The open sub garden border (the word at 0x83E9A1FC), null when none is. Native only.
uiSubGardenBorder_s*& SubGardenBorderOpen();

// The tables: vtbl_SubGardenBorder (0x82159E70), vtbl_SubGardenBorderArctic (0x82159C88, the desert's too) and
// vtbl_SubGardenBorderMain (0x82159D98). Native only.
const uiBorderVtable_s* SubGardenBorder_GetVtable();
const uiBorderVtable_s* SubGardenBorderArctic_GetVtable();
const uiBorderVtable_s* SubGardenBorderMain_GetVtable();

// ui_xui_ingame_subgarden_border.cpp
int32_t SubGardenBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t SubGardenBorder__OnInit(uiSubGardenBorder_s* self, const uiSubGardenBorderInit_s* init);
void SubGardenBorder__OnDestroy(uiSubGardenBorder_s* self);
void SubGardenBorder___MeAppearSweptIn(uiSubGardenBorder_s* self);
uint32_t SubGardenBorder___MeCanFinish(uiSubGardenBorder_s* self);

// ui_xui_ingame_subgarden_border_arctic.cpp and _desert.cpp
int32_t SubGardenBorderArctic__CreateInstance(uiXuiHandle object, void** out);
int32_t SubGardenBorderDesert__CreateInstance(uiXuiHandle object, void** out);

// ui_xui_ingame_subgarden_border_main.cpp
uint32_t SubGardenBorderMain__OnInit(uiSubGardenBorder_s* self, const uiSubGardenBorderInit_s* init);
int32_t SubGardenBorderMain__CreateInstance(uiXuiHandle object, void** out);
void SubGardenBorderMain__OnDestroy(uiSubGardenBorder_s* self);

}  // namespace detip::native::ui
