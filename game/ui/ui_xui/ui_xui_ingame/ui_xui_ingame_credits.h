#pragma once

// ui_xui_ingame_credits, native: the credits counter scene's functions (stage 1 ui_xui_ingame_credits.cpp), each marked
// with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_credits_types.h"

namespace detip::native::ui {

int32_t Credits__CreateInstance(uiXuiHandle object, void** out);
uint32_t Credits__OnInit(uiCredits_s* self);
void Credits___MeSetCreditsDisplay(uiCredits_s* self, uint32_t credits);
void Credits__OnTick(uiCredits_s* self, float seconds);
void Credits__OnOpenShow(uiCredits_s* self);

}  // namespace detip::native::ui
