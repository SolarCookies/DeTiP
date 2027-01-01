#pragma once

// ui_xui_ingame_crate_sendmenu, native: the block the crate's send menu (CrateSendMenu, scene 78) is opened with, apart
// from the menu's other structs (ui_xui_ingame_crate_sendmenu_types.h) so the code that opens it
// (supportPinataCrateBeginSend) can fill it without the XUI types. Offsets in the comments are the guest's.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

// The callback the send menu tells of the friend picked (its context, the friend's xuid and gamer tag, the message typed
// and whether the entry is the user's): nonzero closes the menu. Told with a zero xuid and no names on back.
using uiCrateSendFunc = uint32_t (*)(void* context, uint64_t xuid, const char16_t* gamertag, const char16_t* message, uint32_t isUser);

// The block the send menu is opened with: the crate, the send callback and its context, whether the keyboard may open
// and whether the list holds the user alone (supportPinataCrateBeginSend sets it for a dragon or a dinosaur, which
// cannot go to a friend), rather than the user and their friends.
struct uiCrateSendMenuInit_s {
  Ptr<avatar::avatarInst_s> crate;   // +0
  Fn<uiCrateSendFunc> send;          // +4
  Ptr<void> context;                 // +8
  uint32_t keyboard;                 // +12
  uint32_t userOnly;                 // +16
};

}  // namespace detip::native::ui
