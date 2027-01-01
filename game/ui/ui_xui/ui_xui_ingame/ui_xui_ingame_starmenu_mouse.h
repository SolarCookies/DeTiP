#pragma once

// ui xui ingame star menu mouse, native only: the star menu's pointer following the mouse, as stage 1's PC port gave
// it (src/tip_engine/Input/StarMenuMouse.cpp; docs/native_mouse.md). While a ring has the focus and the mouse is free
// (not the camera's, platform/platform_input.h), the leaf the pointer points at is picked as the stick would pick it:
// by its direction from the ring's middle, wherever along the leaf the pointer is, and none while it is on the middle
// itself. Only a move of the pointer (or its coming onto another leaf) picks, so the stick and keys still steer.
//
// A ring drawn into a texture a model shows (the front end's signpost) is left to the stick: its leaves are not where
// the screen's pointer is.

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// StarMenu::_MeCheckPadSelection's: the stick direction of the leaf the pointer points at written over `stick` when the
// pointer picks one this frame. False, `stick` left alone, when it does not.
bool uiStarMenuMousePointStick(const uiStarMenu_s* self, ml::mlVec2* stick);

}  // namespace detip::native::ui
