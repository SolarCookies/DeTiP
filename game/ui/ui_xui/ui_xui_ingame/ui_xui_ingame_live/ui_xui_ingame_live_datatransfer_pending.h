#pragma once

// ui_xui_ingame_live_datatransfer, native: what the data transfer scenes and CoOpHud::_MeShowMessage call that has no
// native version yet, besides the co-op hud's pending declarations (ui_xui_ingame_live_coop_hud_pending.h, included
// beside this). Declared only, with the guest symbol each stands for.

#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveConnection_s;

// A session member's connection's gamer tag (its +28, a wide string). Read inline.
const char16_t* liveConnectionGetGamerTag(const liveConnection_s* connection);

}  // namespace detip::native::live

namespace detip::native::ui {
struct uiLocTextArgList_s;
}  // namespace detip::native::ui

namespace detip::native::game {

// What a pip's line calls when it is answered: (context, result, value), as Pip::_MeCallFinishedCallbacks calls it (stage
// 1 ui_xui_ingame_pip.cpp). The kick and permission answers read the value, the purchase answer the result.
using gameEventPipResultFunc = void (*)(void* context, uint32_t result, uint32_t value);

// gameEventSendCharacterFromTableEx(character, line, a, b, owner, c, callback, context, args, d .. j) (sub_824CB760): a
// character's line in a pip, about the owner, that calls back when it is answered; the pip's id. Other pending headers
// declare it with other callback and owner types (the competition lobby's one argument popup callback, the star menu's
// two argument one, the crate's words); the pip calls the callback with three.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t c, gameEventPipResultFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

}  // namespace detip::native::game

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
