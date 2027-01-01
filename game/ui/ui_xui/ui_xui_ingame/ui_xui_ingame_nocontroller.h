#pragma once

// ui_xui_ingame_nocontroller, native: the no controller scene (NoController, vtbl_NoController 0x821568D8, scene 146, a
// plain pinata scene; stage 1 ui_xui_ingame_nocontroller.cpp).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

int32_t NoController__CreateInstance(uiXuiHandle object, void** out);
uint32_t NoController__OnInit(uiXuiScenePinata_s* self);

}  // namespace detip::native::ui
