#pragma once

// cursor_marker, native (stage 2): the cursor's marker (stage 1 game/cursor/cursor_marker.cpp and cursor_marker/), the
// pair of token avatars that show where a cursor points and what it carries, on host data.
//
// Stage 1 reaches the marker by offset only (cursorMarkerInit allocates 1416 bytes and clears them); the names here are
// proposed from what the code does with each field, and where stage 1 files name one field two ways (the shop's count
// at +340 is also the crate's unpacked count) the comment says both. Fields keep the guest's order, every guest address
// is a Ptr and every guest function pointer a Fn, so in 32 bit pointer mode the offsets are the retail ones up to the
// item's package load unit (+360). That load unit is the asset module's native one, whose section load unit differs in
// size from the guest's; the fields after it keep the guest's offsets shifted by that difference (checked at the end).
// Bytes no code reaches are kept as unknown_ arrays.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;     // the frontend scene controller the star menu steps through
struct entitySceneControlPinataSlotMachineInst_s;  // a shop (the slot machine scene controller sells its items)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePathObject_s;  // game/scene/scene_region_types.h

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiXuiScene_s;  // game/ui/ui_xui/ui_xui_types.h

}  // namespace detip::native::ui

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;

// The marker's modes (stage 1 cursor_marker.cpp MarkerMode). Combined is the default; Carry holds an avatar with the
// first token; the modes from Outer on that carry hold it with the second token (the carrier).
inline constexpr int32_t kMarkerModeNone = 0;
inline constexpr int32_t kMarkerModeCombined = 1;
inline constexpr int32_t kMarkerModePlace = 2;
inline constexpr int32_t kMarkerModeCarry = 3;
inline constexpr int32_t kMarkerModeOuter = 4;
inline constexpr int32_t kMarkerModeHeadCam = 5;
inline constexpr int32_t kMarkerModeMindMeld = 6;
inline constexpr int32_t kMarkerModeProcessing = 7;
inline constexpr int32_t kMarkerModeAccessory = 8;
inline constexpr int32_t kMarkerModeBuyFromShop = 9;
inline constexpr int32_t kMarkerModeSellToShop = 10;
inline constexpr int32_t kMarkerModeFertiliserFromShop = 11;
inline constexpr int32_t kMarkerModeDeliverCrate = 12;
inline constexpr int32_t kMarkerModePackCrate = 13;
inline constexpr int32_t kMarkerModeUnpackCrate = 14;
inline constexpr int32_t kMarkerModeUnpackCrateRemote = 15;
inline constexpr int32_t kMarkerModeCallOut = 16;
inline constexpr int32_t kMarkerModeSelectAccessoryAnimal = 17;
inline constexpr int32_t kMarkerModeTutorial = 18;
inline constexpr int32_t kMarkerModeStore = 19;
inline constexpr int32_t kMarkerModeCarryPlaced = 20;
inline constexpr int32_t kMarkerModeKilled = 21;

// The marker's two token avatars: the first, and the second that carries in the carrying modes.
inline constexpr uint32_t kMarkerTokenFirst = 0;
inline constexpr uint32_t kMarkerTokenCarrier = 1;
inline constexpr uint32_t kMarkerTokens = 2;

// The length of the marker's two cue names (strncpy_s into 128 characters).
inline constexpr uint32_t kMarkerCueNameSize = 128;

// The callback an item placed by the marker tells before (item null, before 1) and after it is made.
using cursorMarkerPlaceFunc = void (*)(avatar::avatarInst_s* item, int32_t tag, uint32_t before, cursorMarker_s* marker);

// cursorMarkerDesc_s: the marker's description asset (cursorParams_s.markerParams names it,
// aid_misc_pinata_cursor_marker_default), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records), the json's fields of the same names: its help mode, the carry offset, the two token tags, the two
// cue names (128 bytes each on the console), the two colours, and the colour a token takes for each player (session
// keys 0 to 3).
struct cursorMarkerDesc_s {
  int32_t helpMode;
  float carryOffset;
  int32_t tokenTags[kMarkerTokens];
  std::string selectCue;
  std::string putDownCue;
  uint8_t colours[kMarkerTokens][4];  // red, green, blue and one more byte each
  uint8_t playerColours[4][4];        // red, green, blue, alpha
};

// The gift the marker hands out (cursorMarkerSetGift): the callout image's asset id, its size, its look, the tag and
// the tinker's ticket of a crate (also the shop service the marker shops with).
struct cursorMarkerGift_s {
  uint8_t image[8];        // +0x380 an asset id
  uint32_t imageSize;      // +0x388 the callout's properties
  uint32_t look[3];        // +0x38C the callout's flags
  int32_t tag;             // +0x398 2260 when made
  uint32_t extra;          // +0x39C the ticket, or the shop service
};

// The request a client waits on the host for: what it asked for (+944), its kind (+948), the avatar's game id (+936).
struct cursorMarkerRequest_s {
  obj::gameIdComplete_s gameId;  // +0x3A8
  uint8_t unknown_3AE[2];        // +0x3AE
  uint32_t argument;             // +0x3B0
  uint32_t kind;                 // +0x3B4 the RequestKind cursorMarkerHandleProcessingReply takes
};

// The accessory the marker gives (cursorMarker_meInitAccessory): shown, its tag, its colour, its model, whether it is
// off the target, whether the target wore it already, and the two values the giver passes.
struct cursorMarkerAccessory_s {
  int32_t shown;                      // +0x3D0
  int32_t tag;                        // +0x3D4 1 for none
  int32_t colour;                     // +0x3D8 14 when made; also the place it attaches to
  Ptr<model::modelInst_s> model;      // +0x3DC
  int32_t off;                        // +0x3E0 not on a target (drawn above the token)
  int32_t worn;                       // +0x3E4 the target wore it before
  uint32_t given;                     // +0x3E8 the giver's first value
  int32_t price;                      // +0x3EC the giver's second value
};

// cursorMarker_s: 1416 bytes on the guest.
struct cursorMarker_s {
  int32_t mode;                                         // +0x000 kMarkerMode*
  int32_t enteringMode;                                 // +0x004 the mode being entered (1 when made)
  Ptr<cursorInst_s> cursor;                             // +0x008
  uint8_t unknown_00C[4];                               // +0x00C
  int32_t hidden;                                       // +0x010 the tokens are hidden
  uint32_t showRing;                                    // +0x014 the tokens show their ring (1 when made)
  int32_t ended;                                        // +0x018 the scene ended
  int32_t hideHeld;                                     // +0x01C hiding holds a ui game count
  uint8_t unknown_020[4];                               // +0x020
  Ptr<avatar::avatarInst_s> tokens[kMarkerTokens];      // +0x024 kMarkerTokenFirst, kMarkerTokenCarrier
  char selectCue[kMarkerCueNameSize];                   // +0x02C
  char putDownCue[kMarkerCueNameSize];                  // +0x0AC
  uint8_t unknown_12C[4];                               // +0x12C
  Ptr<player::playerInst_s> shopPlayer;                 // +0x130 the player who pays
  Ptr<entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s> shop;  // +0x134
  uint8_t colours[kMarkerTokens][4];                    // +0x138 the second is also the colour of what is unaffordable
  uint32_t carrySurface;                                // +0x140 what it carries keeps to the surface
  uint32_t carryAligned;                                // +0x144 and aligns to it
  int32_t shopCost;                                     // +0x148 the cost of the item picked
  int32_t shopTotal;                                    // +0x14C the total marked
  int32_t shopPrice;                                    // +0x150 the price on show (the callout's cost)
  uint32_t shopCount;                                   // +0x154 the count marked; the crate's count unpacked
  uint32_t shopLimit;                                   // +0x158 the most that may be marked (50), or placed
  uint32_t shopShortcut;                                // +0x15C the slot machine is open
  int32_t replyAction;                                  // +0x160 the shop's mode; the reply the crate waits for
  uint8_t unknown_164[4];                               // +0x164
  asset::assetDbPackageManagerLoadUnit_s placeUnit;     // +0x168 the bundles of the item to place
  uint32_t placing;                                     // +0x340 an item to place is loading (the menu is open)
  uint32_t placeDone;                                   // +0x344 placed; the checkout sold anything
  uint32_t fromShop;                                    // +0x348 a delivery came from the post office; shortcutted
  float fade;                                           // +0x34C the blocked placement fade, 0 to 1
  uint32_t fadeRising;                                  // +0x350
  int32_t placeTag;                                     // +0x354 the item to place
  uint32_t placeArgument;                               // +0x358 the create argument, 15 for a placed avatar
  uint32_t placeMode;                                   // +0x35C the mode to go to once made
  uint32_t placeOwnSurface;                             // +0x360 carried on its own surface
  Fn<cursorMarkerPlaceFunc> placeCallback;              // +0x364
  ds::dsList2_s lifted;                                 // +0x368 the avatars it moved out of the way (4 byte blocks)
  uint8_t unknown_37C[4];                               // +0x37C
  cursorMarkerGift_s gift;                              // +0x380
  int32_t busy;                                         // +0x3A0 waiting for a live reply; a select request is out
  uint32_t selectArgument;                              // +0x3A4
  cursorMarkerRequest_s request;                        // +0x3A8
  uint8_t unknown_3B8[4];                               // +0x3B8
  float waitTime;                                       // +0x3BC seconds left to wait for the reply
  uint32_t waitRequest;                                 // +0x3C0 the request waited on
  float carryOffset;                                    // +0x3C4 how high the hanging kinds are carried
  int32_t helpMode;                                     // +0x3C8 the action group of its target
  int32_t previousInterface;                            // +0x3CC the action group before (23 when made)
  cursorMarkerAccessory_s accessory;                    // +0x3D0
  uint32_t axisKept;                                    // +0x3F0 the carried avatar's axis is kept
  int32_t attached;                                     // +0x3F4 attached to (talking to) an avatar
  Ptr<ui::uiXuiScene_s> shopBox;                        // +0x3F8 the shop's display box
  Ptr<ui::uiXuiScene_s> crateBox;                       // +0x3FC the crate's display box
  int32_t unknown_400;                                  // +0x400 -1 when made, read by nothing
  int32_t starMenuScene;                                // +0x404 the star menu scene's handle, -1 while shut
  float settle;                                         // +0x408 the time left before a placed item settles
  Ptr<scene::scenePathObject_s> pathObject;             // +0x40C keeps the A* clear of what it carries
  Ptr<model::modelInst_s> crateModel;                   // +0x410 the carried crate's model
  int32_t crateBlocked;                                 // +0x414 the crate may not go down here
  int32_t delivery;                                     // +0x418 the post office's delivery, -1 for none
  pinatajuice::pinatajuiceFloatIcons_s floatIcons;      // +0x41C
  Ptr<entity::scenecontrol::entitySceneControlPinataFrontendInst_s> frontend;  // +0x57C
  Ptr<avatar::avatarInst_s> directed;                   // +0x580 the avatar directed (waited on)
  Ptr<avatar::avatarInst_s> litPaving;                  // +0x584 the paving it lit
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The fields after the item's load unit sit `kMarkerUnitShift` bytes from the guest's offsets.
inline constexpr size_t kMarkerUnitShift = sizeof(asset::assetDbPackageManagerLoadUnit_s) - 472;

static_assert(sizeof(cursorMarkerGift_s) == 32 && sizeof(cursorMarkerRequest_s) == 16);
static_assert(sizeof(cursorMarkerAccessory_s) == 32 && sizeof(ds::dsList2_s) == 20 && sizeof(pinatajuice::pinatajuiceFloatIcons_s) == 352);
static_assert(offsetof(cursorMarker_s, cursor) == 8 && offsetof(cursorMarker_s, hidden) == 16 && offsetof(cursorMarker_s, hideHeld) == 28);
static_assert(offsetof(cursorMarker_s, tokens) == 36 && offsetof(cursorMarker_s, selectCue) == 44 && offsetof(cursorMarker_s, putDownCue) == 172);
static_assert(offsetof(cursorMarker_s, shopPlayer) == 304 && offsetof(cursorMarker_s, colours) == 312 && offsetof(cursorMarker_s, shopCost) == 328);
static_assert(offsetof(cursorMarker_s, shopCount) == 340 && offsetof(cursorMarker_s, replyAction) == 352 && offsetof(cursorMarker_s, placeUnit) == 360);
static_assert(offsetof(cursorMarker_s, placing) == 832 + kMarkerUnitShift && offsetof(cursorMarker_s, fade) == 844 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, placeCallback) == 868 + kMarkerUnitShift && offsetof(cursorMarker_s, lifted) == 872 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, gift) == 896 + kMarkerUnitShift && offsetof(cursorMarker_s, busy) == 928 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, request) == 936 + kMarkerUnitShift && offsetof(cursorMarker_s, waitTime) == 956 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, helpMode) == 968 + kMarkerUnitShift && offsetof(cursorMarker_s, accessory) == 976 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, axisKept) == 1008 + kMarkerUnitShift && offsetof(cursorMarker_s, shopBox) == 1016 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, starMenuScene) == 1028 + kMarkerUnitShift && offsetof(cursorMarker_s, pathObject) == 1036 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, delivery) == 1048 + kMarkerUnitShift && offsetof(cursorMarker_s, floatIcons) == 1052 + kMarkerUnitShift);
static_assert(offsetof(cursorMarker_s, frontend) == 1404 + kMarkerUnitShift && sizeof(cursorMarker_s) == 1416 + kMarkerUnitShift);
#endif

}  // namespace detip::native::cursor
