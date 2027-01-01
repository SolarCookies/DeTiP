#pragma once

// ui_xui_ingame_saving and ui_xui_ingame_live_datatransfer, native: what these scenes read that has no native version
// yet. Declared only.

#include <cstdint>

namespace detip::native::loc {

// The loc settings' language (0x82BF18D8 +256). Read inline. (As in ui_xui_ingame_competition_pending.h.)
int32_t locGetLanguage();

}  // namespace detip::native::loc

namespace detip::native::video {

// Whether the display is wide (the word at 0x83A561F0, Me.wideScreen). Read inline. (As in
// ui_xui_ingame_experiencebar_pending.h.)
int32_t videoMainIsWideScreen();

}  // namespace detip::native::video
