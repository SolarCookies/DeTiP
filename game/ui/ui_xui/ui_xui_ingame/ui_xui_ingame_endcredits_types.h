#pragma once

// ui_xui_ingame_endcredits, native: EndCredits (vtbl_EndCredits 0x82152C08, scene 76, 536 bytes), the end credits: an
// html text that scrolls over a blurred screen while the scene grows from a locator's place on screen to its full size
// (stage 1 ui_xui_ingame_endcredits.cpp). Offsets in the comments are the guest's.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::fx {
struct effectScreenBlur;  // the screen blur effect (game/fx)
}  // namespace detip::native::fx

namespace detip::native::ui {

// What the end credits are opened with (XuiIngameEndCreditsInitData_s, 32 bytes on the guest), kept in the scene: how
// long the scene takes to grow, the avatar whose locator it grows out of (null for the screen's centre), the loc text
// the title and the credits come from with their names (a null or empty title name for no title), and the callback
// told, with its argument, as a button closes the scene.
using uiEndCreditsCloseFunc = void (*)(void* argument);
struct uiEndCreditsInit_s {
  float growSeconds;                       // +0x00
  Ptr<avatar::avatarInst_s> locator;       // +0x04
  uint8_t locText[8];                      // +0x08 the loc text's asset id
  Ptr<const char> titleName;               // +0x10
  Ptr<const char> creditName;              // +0x14
  Fn<uiEndCreditsCloseFunc> closeCallback; // +0x18
  Ptr<void> closeArgument;                 // +0x1C
};

// The pinata scene's +0x1D4 (localPlayer) is set when the credits run for a player other than the ui's own.
struct uiEndCredits_s {
  uiXuiScenePinata_s scene;
  uiEndCreditsInit_s init;                 // +472
  uint32_t unknown_1F8;                    // +504
  float currentTime;                       // +508 seconds since the scene opened
  uint32_t grown;                          // +512 the scene has reached its full size
  Ptr<fx::effectScreenBlur> blurEffect;    // +516
  uiXuiHandle text;                        // +520 the "text" html control
  Ptr<uiXuiHtmlText_s> htmlText;           // +524 the credits written into it
  uint32_t scrolled;                       // +528 the text has been scrolled to its end
  uint32_t unknown_214;                    // +532
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiEndCreditsInit_s) == 32 && sizeof(uiEndCredits_s) == 536);
#endif

}  // namespace detip::native::ui
