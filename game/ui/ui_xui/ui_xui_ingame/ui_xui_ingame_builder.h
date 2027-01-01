#pragma once

// ui_xui_ingame_builder, native: the bouncer board's grid cursor (BuilderGridCursor) and list (BouncerBoardList), the
// bouncer board's name tag and the house block counter (stage 1 ui_xui_ingame_builder.cpp), each function marked with
// its guest symbol where it is defined. The board's structs are in ui_xui_ingame_border_types.h, the two small scenes'
// in ui_xui_ingame_builder_types.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// BuilderGridCursor.
void BuilderGridCursor__ShowLabels(uiBouncerBoardList_s* list, uiBouncerBoardListRow_s* row, uint32_t show);
void BuilderGridCursor__Tick(uiBuilderGridCursor_s* self, float step);
void BuilderGridCursor__SetCell(uiBuilderGridCursor_s* self, int32_t x, int32_t y, int32_t floor);
void BuilderGridCursor__Move(uiBuilderGridCursor_s* self, int32_t dx, int32_t dy, int32_t dfloor);
void BuilderGridCursor__CellCentre(uiBuilderGridCursor_s* self, const uiBouncerBoardListRow_s* cell, ml::mlVec* out);
void BuilderGridCursor__ArtLoaded(void* context, const uint8_t* aid, void* data);
int32_t BuilderGridCursor__CompareBlocks(const void* a, const void* b);

// BouncerBoardNameTag and BuilderHouseblockCounter.
int32_t BouncerBoardNameTag__CreateInstance(uiXuiHandle object, void** out);
uint32_t BouncerBoardNameTag__OnInit(uiBouncerBoardNameTag_s* self);
int32_t BuilderHouseblockCounter__CreateInstance(uiXuiHandle object, void** out);
uint32_t BuilderHouseblockCounter__OnInit(uiBuilderHouseblockCounter_s* self);

// BouncerBoardList.
void BouncerBoardList_meReset(uiBouncerBoardList_s* self);
void BouncerBoardList_meIconLoaded(uiBouncerBoardList_s* self, uiBouncerBoardGridEntry_s* entry);
void BouncerBoardList_meSetPage(uiBouncerBoardList_s* self, int32_t page);
void BouncerBoardList_meScrollPage(uiBouncerBoardList_s* self, int32_t rows);
void BouncerBoardList_meShowNextResident(uiBouncerBoardList_s* self, uint32_t force);
uint32_t BouncerBoardButtons_mePress(uiBuilderGridCursor_s* self, uiXuiHandle object);

}  // namespace detip::native::ui
