#pragma once

// ui_xui_ingame_history, native: what the animal history scene and the harvest menu's parts (stage 1
// ui_xui_ingame_history/ui_xui_ingame_history_animal.cpp) call that has no native version yet, beyond what
// ui_xui_ingame_journal_alerts_pending.h and ui_xui_ingame_experiencebar_pending.h already declare. Declared only, with
// the guest symbol each stands for.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// XuiClassPinataHyperList_c::DispatchMessageMap(list, msg) (sub_825B6F28): the hyper list's message map, which the
// event list uses as its own. (As in ui_xui_ingame_avatar_xui_pending.h.)
int32_t XuiClassPinataHyperList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// The DestroyInstance the link shares between classes: JournalVillageGossipList::DestroyInstance(instance)
// (sub_82612C08, stage 1 ui_xui_frontend_searchlist.cpp; the lists') and XuiClassPinataGamerTag::DestroyInstance(instance)
// (sub_82603B38, the UI classes group's; the details text's). Each deletes the instance through its deleting
// destructor. (The first as in ui_xui_ingame_avatar_xui_pending.h.)
int32_t JournalVillageGossipList__DestroyInstance(void* instance);
int32_t XuiClassPinataGamerTag__DestroyInstance(void* instance);

// uiSetText(handle, text) (sub_82294B28): an element's text. (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t uiSetText(uiXuiHandle handle, const char16_t* text);

// XuiSystem_c::uiXuiSystemControlSetTexture_Obj(control, texture) (sub_82298680). (As in
// ui_xui_ingame_competition_pending.h.)
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);

}  // namespace detip::native::ui

namespace detip::native::libcmt {

// wcsncat_s(dst, size, src, count) (sub_82AE05D8).
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt
