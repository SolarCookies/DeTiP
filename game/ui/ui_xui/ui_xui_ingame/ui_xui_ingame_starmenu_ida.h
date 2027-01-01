#pragma once

// ui xui ingame star menu (from the IDB), native (stage 2): StarMenu::_MeCheckPadSelection (retail 0x8263B500, never
// decompiled in stage 1 game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.cpp, converted straight from the IDB).

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a pad info object (game/pad)

}  // namespace detip::native::pad

namespace detip::native::ui {

void StarMenu___MeCheckPadSelection(uiStarMenu_s* self);

// The menu pad every open star menu shares (0x83E9A1F0), defined beside it in ui_xui_ingame_starmenu.cpp; and
// StarMenu::_MeFrontendButtonPressed(this) (sub_825CB710). (As in ui_xui_ingame_starmenu_pending.h.)
pad::padInfo_s* uiStarMenuGetPad();
void StarMenu___MeFrontendButtonPressed(uiStarMenu_s* self);

}  // namespace detip::native::ui
