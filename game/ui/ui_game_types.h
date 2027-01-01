#pragma once

// ui_game, native: the structs of the game's ui state (stage 1 game/ui/ui_game.cpp and its ui_game folder's alert,
// avatar and helper files): the can do sets the menus and scenes hold to keep the player from doing things, the saved
// alerts the journal shows again, the avatar ui workspace, and the init data the in game scenes are opened with. The
// same fields and order as the guest; offsets in the comments are the guest's, checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/support/support_core_types.h"
#include "game/ui/ui_game_alert_types.h"
#include "game/ui/ui_game_state_types.h"
#include "game/ui/ui_game_avatar_types.h"
#include "game/ui/ui_game_pending.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorInst_s;
}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiLocTextArgList_s;

// ---------------------------------------------------------------------------------------------------------------------
// The avatar ui workspace (0x83D1E058)
// ---------------------------------------------------------------------------------------------------------------------

// The workspace: the parameters, the keyboard's buffer a rename is typed into, and the net pack the new resident
// messages pack their mode with (one entry, its table kept here: the guest's at 0x82BA1850).
inline constexpr uint32_t kRenameChars = 24;
struct uiGameAvatarUi_s {
  uiGameAvatarParams_s params;      // +0x00
  char16_t rename[kRenameChars];    // +0x04
  live::netPackInst_s modePack;     // +0x34
};

// ---------------------------------------------------------------------------------------------------------------------
// The init data the in game scenes are opened with
// ---------------------------------------------------------------------------------------------------------------------

// What a remote camera scene's init data starts with (stage 1 ui_xui_ingame_remotecamera.cpp): the callback told when
// the camera is done and its context, whether the view may be left early and whether it closes on its own.
using uiGameRemoteCameraDoneFunc = void (*)(void* context);
struct uiGameRemoteCameraInit_s {
  Fn<uiGameRemoteCameraDoneFunc> done;  // +0x00
  Ptr<void> context;                    // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t canLeave;                    // +0x10
  uint32_t closes;                      // +0x14
};

// The cutscene remote camera's (scene 33, 56 bytes): the scene it plays in, the cutscene's aid, an audio cue and its
// volume, the binoculars (else the border), the overlay text, and the tag kind and cast tag of the animals it casts.
struct uiGameCutsceneCameraInit_s {
  uiGameRemoteCameraInit_s camera;    // +0x00
  Ptr<app::appScene_s> scene;         // +0x18
  Ptr<const uint8_t> cutscene;        // +0x1C
  Ptr<const char> cue;                // +0x20
  float volume;                       // +0x24
  uint32_t binoculars;                // +0x28
  Ptr<const char16_t> text;           // +0x2C
  uint32_t tagKind;                   // +0x30
  int32_t castTag;                    // +0x34
};

// The mate remote camera's (scene 35, 56 bytes): the two mates, the tag, house, viewing and alone flag the mating
// interior is loaded with (supportPinataHouseLoadInteriorForMatingEx's last four).
struct uiGameMateCameraInit_s {
  uiGameRemoteCameraInit_s camera;    // +0x00
  Ptr<avatar::avatarInst_s> mateA;    // +0x18
  Ptr<avatar::avatarInst_s> mateB;    // +0x1C
  int32_t tag;                        // +0x20
  Ptr<avatar::avatarInst_s> house;    // +0x24
  uint32_t unknown_28;
  uint32_t unknown_2C;
  uint32_t viewing;                   // +0x30
  uint32_t alone;                     // +0x34
};

// The fight remote camera's (scene 34, 36 bytes): the two fighters, and the binoculars (else the border).
struct uiGameFightCameraInit_s {
  uiGameRemoteCameraInit_s camera;    // +0x00
  Ptr<avatar::avatarInst_s> fighterA; // +0x18
  Ptr<avatar::avatarInst_s> fighterB; // +0x1C
  uint32_t binoculars;                // +0x20
};

// The pip's (scene 114, 212 bytes; stage 1 ui_xui_ingame_pip.cpp, Pip::OnInit): two finished callbacks with their
// contexts (the second is the one uiGameShowPipEx is given), the pip asset and its text arguments, whether it may be
// cancelled while opening and kept open, the speaker whose portrait it shows, whether it switches to the journal, the
// ability it keeps, the extra actions, the object it was opened for, whether that is the second player's cursor (the
// border turned round), and whether it is a cutscene pip.
using uiGamePipClosedFunc = void (*)(void* context);
inline constexpr uint32_t kPipCueChars = 128;
struct uiGamePipInit_s {
  Fn<uiGamePipClosedFunc> finished;          // +0x00
  Ptr<void> finishedContext;                 // +0x04
  Fn<uiGamePipClosedFunc> closed;            // +0x08
  Ptr<void> closedContext;                   // +0x0C
  Ptr<const uint8_t> pipAid;                 // +0x10
  Ptr<uiLocTextArgList_s> args;              // +0x14
  char cue[kPipCueChars];                    // +0x18
  uint32_t cancelOpen;                       // +0x98
  uint32_t keepOpen;                         // +0x9C
  uint32_t slot;                             // +0xA0
  uint32_t speaker;                          // +0xA4
  uint32_t switchToJournal;                  // +0xA8
  uint32_t keepActions;                      // +0xAC 0 takes ability 82 away
  uint32_t unknown_B0;                       // +0xB0 1
  uint32_t unknown_B4;                       // +0xB4
  uint32_t extraActions;                     // +0xB8
  uint32_t noActions;                        // +0xBC
  Ptr<void> owner;                           // +0xC0
  uint32_t secondPlayer;                     // +0xC4
  uint32_t cutsceneTimer;                    // +0xC8
  uint32_t unknown_CC;                       // +0xCC 22
  uint32_t cutscene;                         // +0xD0
};

// The house border's (scene 116, 16 bytes on the guest): the house to look inside, its tag (used when there is no
// house) and whether the cursor it opens for is the couch cursor. The same layout as the border's own
// uiHouseBorderInit_s (asserted in ui_xui_ingame_houseborder.cpp).
struct uiGameHouseBorderInit_s {
  uint32_t unknown_00;              // +0x00
  Ptr<avatar::avatarInst_s> house;  // +0x04
  int32_t houseTag;                 // +0x08
  int32_t couch;                    // +0x0C
};

// A command the button menu flashes (its story actions, 8 byte blocks): the command and whether the flash stays until it
// is cleared by hand.
struct uiGameButtonFlash_s {
  uint32_t command;             // +0x00
  uint32_t manuallyClearFlash;  // +0x04
};

// The said phrases a player keeps (its conversations' speech bubble items, 132 bytes each): the phrase's name and the
// tag of who said it.
inline constexpr uint32_t kSaidPhraseNameSize = 128;
struct uiGameSaidPhrase_s {
  char name[kSaidPhraseNameSize];  // +0x00
  int32_t tag;                     // +0x80
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiGameAvatarUi_s) == 68 && offsetof(uiGameAvatarUi_s, modePack) == 52);
static_assert(sizeof(uiGameRemoteCameraInit_s) == 24 && sizeof(uiGameCutsceneCameraInit_s) == 56 && sizeof(uiGameMateCameraInit_s) == 56);
static_assert(sizeof(uiGameFightCameraInit_s) == 36 && sizeof(uiGamePipInit_s) == 212 && offsetof(uiGamePipInit_s, owner) == 192);
static_assert(sizeof(uiGameHouseBorderInit_s) == 16 && sizeof(uiGameSaidPhrase_s) == 132 && sizeof(uiGameButtonFlash_s) == 8);
#endif

}  // namespace detip::native::ui
