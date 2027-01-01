#pragma once

// ui_xui_ingame_shop_displaybox, native: what the shop's display box, message box, requirements, accessoriser and the
// store call that has no native version yet, or whose native version sits in a header that can not be included beside
// these (copied word for word, as noted). Declared only, with the guest symbol each stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::ui {

struct XuiClass_SpeechBubble_s;  // a speech bubble (uiXuiSpeechBubble_s of ui_xui_class_controls_types.h)

// XuiClass_SpeechBubble::GetObjectFromHandle(handle) (sub_826222E0, stage 1 ui_xui_ingame_pip.cpp). (As in
// ui_xui_ingame_experiencebar_pending.h, whose stand in type is the native uiXuiSpeechBubble_s.)
XuiClass_SpeechBubble_s* XuiClass_SpeechBubble__GetControlFromHandle(uiXuiHandle handle);

// XuiElementGetBounds(element, width, height) (sub_823F1958): native in ui_xui_ingame_journal_entry.cpp. (As in
// ui_xui_ingame_journal.h.)
int32_t XuiElementGetBounds(uiXuiHandle element, float* width, float* height);

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (+496): a set's count
// at `offset`. Read and written inline. (As in cursor_inst_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

}  // namespace detip::native::ui
