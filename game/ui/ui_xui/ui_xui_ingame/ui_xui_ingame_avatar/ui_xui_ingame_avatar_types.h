#pragma once

// ui_xui_ingame_avatar, native: the scenes that follow an avatar on screen (AvatarDisplay and its icon, name, meter,
// hit counter and list), the avatar finder, and their class tables. Each struct keeps the guest's fields in the guest's
// order after its XuiClass_Scene_Pinata base; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"

namespace detip::native::asset {
struct assetManUnit_s;
}  // namespace detip::native::asset

namespace detip::native::cursor {
struct cursorInst_s;  // a player's cursor (game/cursor)
}  // namespace detip::native::cursor

namespace detip::native::db {
struct dbLocatorUnit_s;
struct dbTexture_s;
}  // namespace detip::native::db

namespace detip::native::ui {

struct uiAvatarDisplay_s;

// A game message about an avatar (an objMsg_s with the avatar after its id): the avatar gone (160), the hits asked
// for (349, the answer a byte at +4) and the like.
struct uiObjMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// The virtual functions an avatar display adds to the pinata scene's (+156 to +164 of its table).
struct uiAvatarDisplayVtable_s {
  uiXuiSceneFuncs_s scene;
  Fn<float (*)(uiAvatarDisplay_s*)> getXOffset;     // +156
  Fn<float (*)(uiAvatarDisplay_s*)> getYOffset;     // +160
  Fn<void (*)(uiAvatarDisplay_s*)> updateDisplay;   // +164
};

// The block an avatar display is opened with (its OnInit's init data): its owner, its avatar, whether it follows the
// avatar or what the owner's marker follows, and whether it shows only while the avatar is in the current scene. Each
// kind of display reads more after it.
struct uiAvatarDisplayInit_s {
  Ptr<cursor::cursorInst_s> owner;   // +0
  Ptr<avatar::avatarInst_s> avatar;  // +4
  int32_t followAvatar;              // +8
  int32_t onlyInScene;               // +12
};

// An icon's: the aid of its texture.
struct uiAvatarIconInit_s {
  uiAvatarDisplayInit_s display;
  Ptr<const uint8_t> textureAid;     // +16
};

// A name's: show the owning player's gamertag (cleared when the player is not in the session).
struct uiAvatarNameInit_s {
  uiAvatarDisplayInit_s display;
  int32_t playerName;                // +16
};

// A meter's: its kind and its slider's range.
struct uiAvatarMeterInit_s {
  uiAvatarDisplayInit_s display;
  int32_t kind;                      // +16
  int32_t min;                       // +20
  int32_t max;                       // +24
};

// A hit counter's blocks and a list's capacity.
struct uiAvatarCountInit_s {
  uiAvatarDisplayInit_s display;
  uint32_t count;                    // +16
};

// AvatarDisplay (512 bytes on the guest): the base of the displays over an avatar.
struct uiAvatarDisplay_s {
  uiXuiScenePinata_s scene;
  Ptr<cursor::cursorInst_s> owner;      // +472
  Ptr<avatar::avatarInst_s> avatar;     // +476 the avatar followed, null once it is gone
  int32_t heightMode;                   // +480 1 by its height, 2 by half of it, 3 fixed, 4 to a locator
  int32_t sideMode;                     // +484 1 centred, 2 to 5 beside it (3 and 5 to the other side)
  int32_t targetMode;                   // +488 what of the owner's marker it follows without an avatar: 1, 2 or 3
  float height;                         // +492 the height risen to
  Ptr<const db::dbLocatorUnit_s> locator;  // +496 the locator of height mode 4
  int32_t followAvatar;                 // +500 follow the avatar, not the owner's marker
  int32_t onlyInScene;                  // +504
  int32_t visible;                      // +508 may show this tick
};

// AvatarIcon (516 bytes): an icon over an avatar.
struct uiAvatarIcon_s {
  uiAvatarDisplay_s display;
  Ptr<const void> texture;  // +512 the icon's open texture, null when none
};

// AvatarName (520 bytes): the name over an avatar.
struct uiAvatarName_s {
  uiAvatarDisplay_s display;
  uiXuiHandle htmlChild;          // +512 the html name element
  Ptr<uiXuiHtmlText_s> html;      // +516 the html text drawn into it
};

// AvatarMeter (540 bytes): a meter over an avatar.
struct uiAvatarMeter_s {
  uiAvatarDisplay_s display;
  Ptr<uiXuiHandle> slider;  // +512 the handle field of the slider shown, null for a text meter
  uiXuiHandle happyMeter;   // +516
  uiXuiHandle waterMeter;   // +520
  uiXuiHandle textMeter;    // +524
  int32_t kind;             // +528 1 happiness, 2 watering, 3 a count, 4 a time left
  int32_t value;            // +532 the value last shown
  float countdown;          // +536 the watering meter's seconds left
};

// AvatarHitCounter (548 bytes): the hit counter over an avatar.
inline constexpr uint32_t kHitCounterBlocks = 6;

struct uiAvatarHitCounter_s {
  uiAvatarDisplay_s display;               // its heightMode and sideMode are the counter's anchor
  uiXuiHandle blocks[kHitCounterBlocks];   // +512 the "block<n>" elements
  uiXuiHandle chrome;                      // +536 the "chrome_blocks" element
  int32_t blockCount;                      // +540 the blocks in use
  int8_t shownHits;                        // +544 the hits last shown, -1 at first
  uint8_t unknown_221[3];
};

struct uiAvatarListList_s;

// AvatarList (528 bytes): the list over an avatar.
struct uiAvatarList_s {
  uiAvatarDisplay_s display;
  uiXuiHandle listChild;             // +512 the list element
  Ptr<uiAvatarListList_s> list;      // +516 its AvatarList_List
  float wanted;                      // +520 the y the list rises to
  float shown;                       // +524 the y it is at, NaN until first placed
};

// AvatarList_List (44 bytes): the list control of an avatar list: its avatar's entries.
struct uiAvatarListList_s {
  uiXuiList_s list;
  Ptr<ds::dsList2_s> entries;        // +28 the entries (a word each)
  uint32_t capacity;                 // +32
  uint32_t count;                    // +36
  Ptr<avatar::avatarInst_s> avatar;  // +40
};

// One avatar the avatar finder found (12 bytes): the avatar, its image's open asset and the open data of its juice's
// current item (its use counted), null for none.
struct uiAvatarFinderTarget_s {
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<void> image;
  Ptr<const void> item;
};

// AvatarFinder (520 bytes, scene 6): the list of avatars like the one the cursor points at.
struct uiAvatarFinder_s {
  uiXuiScenePinata_s scene;         // its owner (+12) is the cursor that opened it
  Ptr<uiXuiScrollyList_s> list;     // +472 the nested scrolly list
  ds::dsList2_s found;              // +476 of uiAvatarFinderTarget_s
  int32_t foundCount;               // +496 set once avatars were found
  int32_t moveCursor;               // +500 the cursor moves to the selection
  int32_t movedBack;                // +504
  int32_t movedForward;             // +508
  float closeDelay;                 // +512
  Ptr<const void> markerArt;        // +516 the art a gone avatar's item shows
};

// The match context of the avatar finder's search (meFindClose's match data): pests left out, only the named kinds,
// the camera focus and its distance (0 for no limit), and the finder's cursor.
struct uiAvatarFinderMatch_s {
  int32_t noPests;                     // +0 the kind sought was 27
  int32_t namedOnly;                   // +4
  float focusX;                        // +8
  float focusY;                        // +12
  float focusZ;                        // +16
  float distance;                      // +20
  Ptr<cursor::cursorInst_s> cursor;    // +24
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiAvatarDisplayVtable_s) == 168);
static_assert(sizeof(uiAvatarDisplayInit_s) == 16 && sizeof(uiAvatarIconInit_s) == 20 && sizeof(uiAvatarMeterInit_s) == 28);
static_assert(sizeof(uiAvatarDisplay_s) == 512 && offsetof(uiAvatarDisplay_s, owner) == 472 && offsetof(uiAvatarDisplay_s, visible) == 508);
static_assert(sizeof(uiAvatarIcon_s) == 516);
static_assert(sizeof(uiAvatarName_s) == 520);
static_assert(sizeof(uiAvatarMeter_s) == 540 && offsetof(uiAvatarMeter_s, kind) == 528);
static_assert(sizeof(uiAvatarHitCounter_s) == 548 && offsetof(uiAvatarHitCounter_s, shownHits) == 544);
static_assert(sizeof(uiAvatarList_s) == 528);
static_assert(sizeof(uiAvatarListList_s) == 44 && offsetof(uiAvatarListList_s, avatar) == 40);
static_assert(sizeof(uiAvatarFinderTarget_s) == 12);
static_assert(sizeof(uiAvatarFinder_s) == 520 && offsetof(uiAvatarFinder_s, foundCount) == 496 && offsetof(uiAvatarFinder_s, markerArt) == 516);
static_assert(sizeof(uiAvatarFinderMatch_s) == 28);
#endif

}  // namespace detip::native::ui
