#pragma once

// ui_xui_ingame_time, native: the garden clock scene (Time, scene 136) and the tag editor's list helpers the link placed
// before it (stage 1 ui_xui_ingame_time.cpp). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time_types.h"

namespace detip::native::ui {

// TagEditorList: random picks of a bar's list (Ptr<uiTagEditorItem_s> blocks), the asynchronous open's callback of a
// texture list, and the tag colours' draw (their table's slot 0).
uiTagEditorItem_s* TagEditorList__PickRandomUsable(const ds::dsList2_s* list);
void TagEditorList__OnAssetLoaded(void* self, const uint8_t* aid, void* data);
void TagEditorList__DrawLabel(uiTagEditorItem_s* self, const support::supportPinataLabelRect_s* rect, support::supportPinataLabel_s* label, support::supportPinataLabelWorkspace_s* workspace, float alpha);
uiTagEditorItem_s* TagEditorList__PickRandom(const ds::dsList2_s* list);

// Time.
int32_t Time__CreateInstance(uiXuiHandle object, void** out);
uint32_t Time__OnInit(uiTime_s* self);
void Time__OnTick(uiTime_s* self, float seconds);
void Time__MeUpdatePosition(uiTime_s* self, float seconds);

}  // namespace detip::native::ui
