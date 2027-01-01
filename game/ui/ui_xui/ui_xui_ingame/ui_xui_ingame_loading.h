#pragma once

// ui_xui_ingame_loading, native: the loading scene, the shared DestroyInstance of the game's XUI classes and the
// competition border's message map (stage 1 ui_xui_ingame_loading.cpp). XuiShared_XuiClassDestroyInstance and
// CompetitionBorder__DispatchMessageMap are declared by the avatar and competition headers as well, with the same
// signatures.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loading_types.h"

namespace detip::native::ui {

int32_t XuiShared_XuiClassDestroyInstance(void* instance);
int32_t CompetitionBorder__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
int32_t Loading__CreateInstance(uiXuiHandle object, void** out);
uint32_t Loading__OnInit(uiLoading_s* self);
uint32_t Loading__OnPress(uiLoading_s* self, uiXuiHandle control);

}  // namespace detip::native::ui
