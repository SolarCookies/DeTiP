#pragma once

// cursor, native (stage 2): the structures of a player's cursor (stage 1 game/cursor, everything but the marker) on
// host data: the cursor instance (a scene controller of 5528 bytes on the guest) and its parameters, its controls,
// camera, area, target, surface monitor and cookie cutter, the scene's cursor block, and what every tool starts with.
//
// Stage 1 reaches these structures by offset only (the retail layout differs from the beta's, so there are no PDB
// names); the names here are proposed from what the code does with each field. Fields keep the guest's order, every
// guest address is a Ptr and every guest function pointer a Fn, so in 32 bit pointer mode the sizes and offsets are
// the retail ones (checked at the end). Bytes no code reaches are kept as unknown_ arrays.
//
// The marker (stage 1 cursor_marker.cpp and cursor_marker/) is converted separately: cursorMarker_s stays declared
// only here, and what the cursor reads of it goes through the accessors in cursor_pending.h.

#include <cstddef>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native_ptr.h"
#include "game/cursor/cursor_area_types.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types_pending.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_pinata_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a game id patch up (stage 1 game/game)

}  // namespace detip::native::game

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;          // the cursor's marker (stage 1 cursor_marker.cpp), converted on its own
struct cursorTool_s;
struct cursorCamera_s;
struct cursorControls_s;
struct cursorTarget_s;
struct cursorSurfaceMonitor_s;
struct cursorCookieCutter_s;

// The other pending headers' names for the cursor's parts (their forward declarations name the same structures).
using cursorController_s = cursorControls_s;

// The bytes of an asset name in a parameter record (an aid_ name).
inline constexpr uint32_t kCursorAidTextSize = 128;

// The area a cursor marks out with the spade (embedded at cursorInst_s +228, 1016 bytes) is cursorArea_s, in
// cursor_area_types.h.

// ---------------------------------------------------------------------------------------------------------------------
// The target lists (cursorTargetList_s, 12 bytes, is laid out in scene_pinata_types.h: its back link, its first node
// and the most it holds)
// ---------------------------------------------------------------------------------------------------------------------

// cursorTargetListNode_s: a node of a target list (40 bytes): its links, the avatar, the cursor that put it there, a
// position, a distance and a priority, and whether it is fixed (a fixed node has no priority and ends the sorted
// part). A list's first two words are the same links, so the list is the node before its first.
struct cursorTargetListNode_s {
  Ptr<cursorTargetListNode_s> previous;  // +0x00
  Ptr<cursorTargetListNode_s> next;      // +0x04
  Ptr<avatar::avatarInst_s> avatar;      // +0x08
  Ptr<cursorInst_s> owner;               // +0x0C
  ml::mlVec position;                    // +0x10
  float distance;                        // +0x1C
  float priority;                        // +0x20
  uint32_t isFixed;                      // +0x24
};

// ---------------------------------------------------------------------------------------------------------------------
// What the cursor targets (cursorTarget_s, 160 bytes, made by cursorTargetInit)
// ---------------------------------------------------------------------------------------------------------------------

// The action interface a target offers none of (actionInterfaceId_MAX).
inline constexpr int32_t kCursorInterfaceNone = 23;

// cursorTargetInfo_s: the avatar targeted, the point to target and the action interface it offers (20 bytes).
struct cursorTargetInfo_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00
  ml::mlVec pos;                     // +0x04
  int32_t interfaceId;               // +0x10
};

// The callback a target asks whether its cursor takes a new target (cursor_meTargetChangeFunc): the cursor, the new
// info, the current one, the marker's suck flag, whether it is refilled and whether the old one is being removed.
using cursorTargetChangeFunc = uint32_t (*)(cursorInst_s* cursor, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t refill, uint32_t removing);

// The target's modes (cursorTarget_s.mode): none, at the cursor and clamped, along the view, talking.
inline constexpr int32_t kCursorTargetModeNone = 0;
inline constexpr int32_t kCursorTargetModeClamp = 1;
inline constexpr int32_t kCursorTargetModeView = 2;
inline constexpr int32_t kCursorTargetModeTalking = 3;

inline constexpr int kCursorTargetKinds = 5;

// cursorTarget_s: its cursor, its mode and the one before, the target info, the change callback, the radius it looks
// round the cursor, the tool list (every tool avatar), the candidates of this tick and the avatars it leaves out, the
// kinds it takes (46 first for any), the tag it looks for (1 for any) and whether only that base tag will do, whether
// the info is refilled every time, whether the target is being removed, its aim line and that aim on the screen, and
// its search flags.
struct cursorTarget_s {
  Ptr<cursorInst_s> cursor;                          // +0x00
  int32_t mode;                                      // +0x04
  int32_t previousMode;                              // +0x08
  cursorTargetInfo_s info;                           // +0x0C
  Fn<cursorTargetChangeFunc> changeFunc;             // +0x20
  float radius;                                      // +0x24
  Ptr<cursorTargetList_s> toolList;                  // +0x28
  Ptr<cursorTargetList_s> candidates;                // +0x2C
  Ptr<cursorTargetList_s> excluded;                  // +0x30
  int32_t kinds[kCursorTargetKinds];                 // +0x34
  int32_t kindCount;                                 // +0x48
  int32_t wantTag;                                   // +0x4C
  int32_t wantExact;                                 // +0x50
  int32_t alwaysRefill;                              // +0x54
  int32_t removing;                                  // +0x58
  ml::mlVec aimFar;                                  // +0x5C
  ml::mlVec aimNear;                                 // +0x68
  uint8_t unknown_74[12];                            // +0x74
  ml::mlVec aim;                                     // +0x80 where the targets are looked for
  float aimPixel[2];                                 // +0x8C the aim on the screen
  scene::scenePinataSearchFlags_s searchFlags;       // +0x94
};

// cursorAppearanceAsset_s: a cursor appearance asset (aid_misc_pinata_cursor_marker_appearance_*), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records), the json's tokens[i] (colours, goal,
// style, oneColour) and ring: per marker token its eight wedge colours (red first, the first also its one colour), its
// goal size, its style and whether it takes the one colour, then whether the tokens show their ring. The tools copy it
// into the marker's look (CopyAppearance), and the couch cursor's cookie cutter reads a player's as its cell colours.
inline constexpr uint32_t kCursorAppearanceTokens = 2;
inline constexpr uint32_t kCursorAppearanceColours = 8;
struct cursorAppearanceToken_s {
  uint8_t colours[kCursorAppearanceColours][4];
  float goal;
  uint32_t style;
  int32_t oneColour;
};
struct cursorAppearanceAsset_s {
  cursorAppearanceToken_s tokens[kCursorAppearanceTokens];
  uint32_t ring;

  // The cookie cutter's view (cursorCookieCutterColourRecord_s on the console): the record as 23 packed words, eleven a
  // token (its eight colours as 0xRRGGBBAA, then its goal's bits, its style and its one colour flag) and the ring last.
  // The cutter reads a token's first cells as colours and the ring as its outline.
  static constexpr uint32_t kWordsPerToken = kCursorAppearanceColours + 3;
  uint32_t Word(uint32_t index) const {
    const uint32_t token = index / kWordsPerToken;
    const uint32_t slot = index % kWordsPerToken;
    if (token >= kCursorAppearanceTokens) {
      return token == kCursorAppearanceTokens && slot == 0 ? ring : 0u;
    }
    const cursorAppearanceToken_s& look = tokens[token];
    if (slot < kCursorAppearanceColours) {
      const uint8_t* c = look.colours[slot];
      return (uint32_t(c[0]) << 24) | (uint32_t(c[1]) << 16) | (uint32_t(c[2]) << 8) | c[3];
    }
    if (slot == kCursorAppearanceColours) {
      return std::bit_cast<uint32_t>(look.goal);
    }
    return slot == kCursorAppearanceColours + 1 ? look.style : static_cast<uint32_t>(look.oneColour);
  }
};

// The marker's look (cursorAppearance_s, the 92 bytes the tools fill and the marker reads) set from an appearance
// asset, field by field: the first token's colours, goal, style and flag, the second's, then the ring.
inline void CopyAppearance(const cursorAppearanceAsset_s& asset, cursorAppearance_s* look) {
  const cursorAppearanceToken_s& first = asset.tokens[0];
  const cursorAppearanceToken_s& second = asset.tokens[1];
  std::memcpy(look->oddCells, first.colours, sizeof(look->oddCells));
  look->seedHoleRadius = first.goal;
  std::memcpy(look->unknown_24, &first.style, sizeof(look->unknown_24));
  look->unknown_28 = static_cast<uint32_t>(first.oneColour);
  std::memcpy(look->evenCells, second.colours, sizeof(look->evenCells));
  look->pondHoleReach = second.goal;
  std::memcpy(look->unknown_50, &second.style, sizeof(look->unknown_50));
  look->unknown_54 = static_cast<uint32_t>(second.oneColour);
  look->unknown_58 = asset.ring;
}

// cursorTargetParamsRecord_s: the target's parameters asset (cursorParams_s.targetParams names it,
// aid_misc_pinata_cursor_target_*), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native
// records): the radius the target looks round the cursor, the json's radius.
struct cursorTargetParamsRecord_s {
  float radius;
};

// ---------------------------------------------------------------------------------------------------------------------
// The scene's cursor block (sceneMainPinataWorkspace_s +2280, 208 bytes)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kCursorMainKeys = 4;
inline constexpr int kCursorMainIgnoreLists = 3;

// cursorMain_s: the scene's cursors as the cursor module sees the pinata workspace's ui game block (scene's
// scenePinataCursorTargets_s, whose field types it repeats): whether it is made, the cursor of each session key, the
// box's own cursor and its couch cursor, the three lists of avatars the cursors ignore, and the box's pad (pushed on
// the pad manager while +204 is set). The two views must lay out alike (cursor_support.h checks them).
struct cursorMain_s {
  int32_t active;                                               // +0x00
  Ptr<cursorInst_s> byKey[kCursorMainKeys];                     // +0x04 by session key 0 to 3
  Ptr<cursorInst_s> main;                                       // +0x14 the box's main cursor
  Ptr<cursorInst_s> couch;                                      // +0x18 the box's couch cursor
  int32_t unknown_1C;                                           // +0x1C 8 after the construct
  int32_t unknown_20;                                           // +0x20 60 after the construct
  uint8_t unknown_24[4];                                        // +0x24
  int32_t unknown_28;                                           // +0x28
  int32_t unknown_2C;                                           // +0x2C
  uint8_t unknown_30[4];                                        // +0x30
  Ptr<cursorTargetList_s> ignoreLists[kCursorMainIgnoreLists];  // +0x34
  int32_t padActive;                                            // +0x40
  Ptr<pad::padInfo_s> pad;                                      // +0x44
  char padName[128];                                            // +0x48 the name it is pushed under
  int32_t unknown_C8;                                           // +0xC8
  int32_t padPushed;                                            // +0xCC
};

// ---------------------------------------------------------------------------------------------------------------------
// The cursor's controls (cursorControls_s, 140 bytes, made by cursorControlsInit)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kCursorControlInputs = 6;

// The control schemes (cursorControls_s.type): advanced, basic, and the couch versions of both.
inline constexpr uint32_t kCursorControlsAdvanced = 0;
inline constexpr uint32_t kCursorControlsBasic = 1;
inline constexpr uint32_t kCursorControlsAdvancedCouch = 2;
inline constexpr uint32_t kCursorControlsBasicCouch = 3;

// cursorControlInput_s: one input (20 bytes, the control scheme asset's record): the pad input it reads (0 for none),
// its sensitivity, whether it is inverted, the value read this tick and the scale a remote cursor's delta takes.
struct cursorControlInput_s {
  uint32_t kind;       // +0x00
  float sensitivity;   // +0x04
  uint32_t inverted;   // +0x08
  float value;         // +0x0C
  float scale;         // +0x10
};

// The inputs by index: the two movement sticks, the camera's pitch and yaw (the player's options invert them), then two
// more the schemes fill.
inline constexpr uint32_t kCursorInputMoveA = 0;
inline constexpr uint32_t kCursorInputMoveB = 1;
inline constexpr uint32_t kCursorInputPitch = 2;
inline constexpr uint32_t kCursorInputYaw = 3;

// cursorControls_s: whether it reads input, its cursor, its pad, the control scheme, the six inputs and the ticks left
// with input held off.
struct cursorControls_s {
  int32_t active;                                       // +0x00
  Ptr<cursorInst_s> cursor;                             // +0x04
  Ptr<pad::padInfo_s> pad;                              // +0x08
  uint32_t type;                                        // +0x0C
  cursorControlInput_s inputs[kCursorControlInputs];    // +0x10
  uint32_t frozen;                                      // +0x88
};

// ---------------------------------------------------------------------------------------------------------------------
// The cursor's locks (cursorInst_s +3692 to +3832, cleared together by the constructor)
// ---------------------------------------------------------------------------------------------------------------------

// cursorLocks_s: words each set while something holds the cursor (rex_cursorInstLocksIsLockSet groups them by mask
// bits), each counted in cursorInst_s.holdCount while set. Names are proposed from the code that sets them.
struct cursorLocks_s {
  int32_t feed;            // +3692
  int32_t talk;            // +3696 a talking animal holds the cursor
  int32_t watch;           // +3700
  int32_t position;        // +3704 lock bit 4 answers it as it is
  int32_t camera;          // +3708 the cursor camera is taken
  int32_t menu;            // +3712 the birds eye menu
  int32_t hijack;          // +3716 cursorInstHijack's talk lock
  int32_t locked;          // +3720
  int32_t targetTalk;      // +3724 the target is in its talking mode (3)
  int32_t unknown_3728;    // +3728 lock bit 0x800 answers it as it is
  int32_t unknown_372C;    // +3732
  int32_t unknown_3730;    // +3736
  int32_t unknown_3734;    // +3740
  int32_t unknown_3738;    // +3744
  int32_t unknown_373C;    // +3748
  int32_t unknown_3740;    // +3752
  int32_t cameraLock;      // +3756
  int32_t screen;          // +3760 a held screen
  int32_t unknown_3764;    // +3764
  int32_t wateredAnimal;   // +3768 an animal reacting to the watering can
  int32_t animal;          // +3772 a reacting animal
  int32_t unknown_3776;    // +3776
  int32_t busy;            // +3780 a cursor busy with something (its partner is too)
  int32_t unknown_3784;    // +3784
  int32_t unknown_3788;    // +3788
  int32_t unknown_3792;    // +3792
  int32_t unknown_3796;    // +3796
  int32_t unknown_3800;    // +3800
  int32_t unknown_3804;    // +3804
  int32_t unpacking;       // +3808 a crate being unpacked
  int32_t bag;             // +3812 a bag held
  int32_t unknown_3816;    // +3816
  int32_t hijacked;        // +3820 hijacked (cursorInstHandBack then keeps the camera)
  int32_t unknown_3824;    // +3824
  int32_t unknown_3828;    // +3828
};

// ---------------------------------------------------------------------------------------------------------------------
// What every tool starts with (cursorTool_s, 92 bytes; each tool's own fields follow, cursor_tool_types.h)
// ---------------------------------------------------------------------------------------------------------------------

// The tool types (cursorTool_s.type, by the guest's tool tables at 0x820E87E8: ToolClassParams_Cursor and on); a
// cursor without a tool reports 8.
inline constexpr int32_t kCursorToolCursor = 0;
inline constexpr int32_t kCursorToolWateringCan = 1;
inline constexpr int32_t kCursorToolSpade = 2;
inline constexpr int32_t kCursorToolPacket = 3;
inline constexpr int32_t kCursorToolFertiliser = 4;
inline constexpr int32_t kCursorToolBag = 5;
inline constexpr int32_t kCursorToolTrickStick = 6;
inline constexpr int32_t kCursorToolCamera = 7;
inline constexpr int32_t kCursorNoTool = 8;
inline constexpr int kCursorToolTypes = 8;

// A tool's functions (filled by each tool's _SetFunctionTable; the guest's nullsub_1 where a tool has none): made with
// its class and instance parameter records and the data it was opened with, killed (with the explodo or not), drawn
// with an alpha, ticked before and after the cursor moves and once more, a message, whether it takes a target change,
// its appearance for a target, whether it is busy, the cursor's position and the offset it is looked at from, the
// opening's progress and curve, and held or let go.
using cursorToolInitFunc = void (*)(cursorTool_s* tool, const void* classParams, const void* instParams, const void* data);
using cursorToolKillFunc = void (*)(cursorTool_s* tool, uint32_t explode);
using cursorToolDrawFunc = void (*)(cursorTool_s* tool, float alpha);
using cursorToolTickFunc = void (*)(cursorTool_s* tool);
using cursorToolMessageFunc = void (*)(cursorTool_s* tool, obj::objMsg_s* msg);
using cursorToolTargetChangeFunc = uint32_t (*)(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, uint32_t removing);
using cursorToolAppearanceFunc = uint32_t (*)(cursorTool_s* tool, avatar::avatarInst_s* target, cursorAppearance_s* appearance);
using cursorToolIsBusyFunc = int32_t (*)(cursorTool_s* tool);
using cursorToolSetPosRotFunc = void (*)(cursorTool_s* tool, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot);
using cursorToolOpenCloseFunc = void (*)(cursorTool_s* tool, float progress, float curve);
using cursorToolSetEnabledFunc = void (*)(cursorTool_s* tool, uint32_t held);

// cursorToolFunc_s: a tool's function table, held in the tool from +8.
struct cursorToolFunc_s {
  Fn<cursorToolInitFunc> init;                  // +0x08
  Fn<cursorToolKillFunc> kill;                  // +0x0C
  Fn<cursorToolDrawFunc> draw;                  // +0x10
  Fn<cursorToolTickFunc> preCursorTick;         // +0x14 before the cursor moves (modes 1 and 2)
  Fn<cursorToolTickFunc> tick;                  // +0x18 after it (modes 1 and 2)
  Fn<cursorToolTickFunc> postTick;              // +0x1C
  Fn<cursorToolMessageFunc> message;            // +0x20
  Fn<cursorToolTargetChangeFunc> targetChange;  // +0x24
  Fn<cursorToolAppearanceFunc> setAppearance;   // +0x28
  Fn<cursorToolIsBusyFunc> getIsBusy;           // +0x2C
  Fn<cursorToolSetPosRotFunc> setPosRot;        // +0x30
  Fn<cursorToolOpenCloseFunc> setOpenClose;     // +0x34
  Fn<cursorToolSetEnabledFunc> setEnabled;      // +0x38
};

// cursorTool_s: its cursor, type, functions, the avatar it shows (spawned for the types that have one), whether that
// avatar was placed, the skin from its instance parameters, its level (the sub type), the target mode its class
// parameters give, a callout owed to the avatar, whether the explodo ran (set for a local tool from the start), and
// whether it is held (hidden while the cursor is hijacked).
struct cursorTool_s {
  Ptr<cursorInst_s> cursor;            // +0x00
  int32_t type;                        // +0x04
  cursorToolFunc_s funcs;              // +0x08
  Ptr<avatar::avatarInst_s> avatar;    // +0x3C
  int32_t avatarPlaced;                // +0x40
  int32_t avatarSkin;                  // +0x44
  int32_t level;                       // +0x48
  int32_t targetMode;                  // +0x4C
  int32_t calloutOwed;                 // +0x50
  int32_t explodoDone;                 // +0x54
  int32_t held;                        // +0x58
};

// ---------------------------------------------------------------------------------------------------------------------
// The cursor's parameters (1312 bytes, kept whole in the cursor at +4176)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kCursorCurveKeys = 10;
inline constexpr int kCursorStickCurves = 2;
inline constexpr uint32_t kCursorTargetParamsSize = 128;
inline constexpr uint32_t kCursorMarkerParamsSize = 128;

// The cookie cutter's parameters (cursorParams_s.cookieCutter, 452 bytes at the cursor's +5024, read by
// cursor_cookiecutter.cpp).
inline constexpr uint32_t kCursorCookieCutterSplineKeys = 10;

// A random time range a cell phase draws from: the least time, the offset and the end (the time is the offset plus a
// random share of end less offset, plus the least).
struct cursorCookieCutterTimeRange_s {
  float least;   // +0x00
  float offset;  // +0x04
  float end;     // +0x08
};

// cursorCookieCutterParams_s: the shape and outline assets' names, the colour the cell colours blend towards, the
// cells' count, a flight's reach (the height of its hop) and how close it lands, and per cell phase the spline its
// movement eases by and the time range of the phase after it.
struct cursorCookieCutterParams_s {
  char shapeAid[kCursorAidTextSize];                // +0x000 the shape asset: the cells' colour tables first
  char outlineAid[kCursorAidTextSize];              // +0x080
  uint32_t blendColour;                             // +0x100 packed RGBA
  int32_t cellCount;                                // +0x104
  uint8_t unknown_108[24];                          // +0x108
  float flightReach;                                // +0x120
  float flightClose;                                // +0x124
  float risingKeys[kCursorCookieCutterSplineKeys];  // +0x128
  cursorCookieCutterTimeRange_s risingTime;         // +0x150
  float flyingKeys[kCursorCookieCutterSplineKeys];  // +0x15C
  cursorCookieCutterTimeRange_s flyingTime;         // +0x184 drawn when a rising cell starts to fly
  float landingKeys[kCursorCookieCutterSplineKeys]; // +0x190
  cursorCookieCutterTimeRange_s landingTime;        // +0x1B8 drawn when a flying cell starts to land
};

// cursorParams_s: what a cursor is made from: the scene controller's parameters, the control scheme, the sticks'
// response curves, the camera's asset, the target's and the marker's own parameters (handed over in place), the
// movement's suck, snap, speeds and scales, the tool opened first, the tool opening curve and time, the offset the
// cursor is looked at from, the frontend's repeat delay, the tutorial's speed, the couch tether, whether it is a couch
// cursor and its user, the cookie cutter's parameters, the player slot and whether it opens in the garden.
struct cursorParams_s {
  scene::sceneControlObjParams_s base;            // +0x000
  uint32_t controlsType;                          // +0x0D0
  float stickCurves[kCursorStickCurves][kCursorCurveKeys];  // +0x0D4 the response of each stick by its size
  uint8_t unknown_124[52];                        // +0x124
  char cameraAid[kCursorAidTextSize];             // +0x158 the cursor camera's parameters
  char targetParams[kCursorTargetParamsSize];     // +0x1D8 cursorTargetInit's: an aid_ asset name
  char markerParams[kCursorMarkerParamsSize];     // +0x258 cursorMarkerInit's: an aid_ asset name
  float suck;                                     // +0x2D8 the share of the gap a step closes near the destination
  float snapAngle;                                // +0x2DC times pi
  float suckDistance;                             // +0x2E0
  float speed;                                    // +0x2E4
  float boostScale;                               // +0x2E8
  float turboRingScale;                           // +0x2EC
  uint32_t defaultTool;                           // +0x2F0 the tool kind opened on the first tick
  uint32_t defaultToolSub;                        // +0x2F4
  float toolCurve[kCursorCurveKeys];              // +0x2F8 the tool opening curve
  float toolOpenTime;                             // +0x320
  float offsetMin;                                // +0x324
  float offsetHeight;                             // +0x328
  float offsetDistance;                           // +0x32C
  uint8_t unknown_330[8];                         // +0x330
  float repeatDelay;                              // +0x338 the frontend's
  float tutorialSpeed;                            // +0x33C
  float tether;                                   // +0x340 how far a couch cursor may get from its partner
  uint32_t couch;                                 // +0x344 a box's second (couch) cursor
  int8_t user;                                    // +0x348 the couch cursor's pad
  uint8_t unknown_349[3];                         // +0x349
  int32_t userData;                               // +0x34C
  cursorCookieCutterParams_s cookieCutter;        // +0x350 the cookie cutter's parameters (cursor_cookiecutter.cpp)
  uint32_t playerSlot;                            // +0x514
  uint32_t inGarden;                              // +0x518 placed at a sub garden's door; the tool then opens at once
  uint8_t unknown_51C[4];                         // +0x51C
};

// ---------------------------------------------------------------------------------------------------------------------
// The cursor instance (5528 bytes on the guest; cursor_meGetSize)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kCursorToolBundles = 5;
inline constexpr uint32_t kCursorGuestLoadUnitSize = 472;

// A levelled tool's bundles (the asset manager's 472 byte load unit, held in place; the native unit is smaller in 32
// bit pointer mode, so the guest's bytes are kept round it).
union cursorToolBundle_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kCursorGuestLoadUnitSize];
};

// The cursor's modes (cursorInst_s.mode).
inline constexpr int32_t kCursorModeIdle = 0;
inline constexpr int32_t kCursorModeTool = 1;
inline constexpr int32_t kCursorModeOpeningTool = 2;
inline constexpr int32_t kCursorModeHeadCam = 3;
inline constexpr int32_t kCursorModeBirdsEye = 5;
inline constexpr int32_t kCursorModeBoundary = 6;
inline constexpr int32_t kCursorModeBirdsEyeZoomed = 7;

// cursorInst_s: a player's cursor. A scene controller (the base), then: the scene's cursor block while it is owned,
// its mode and the one asked for, its session and player keys, its controls, camera, target, marker and area, its
// surface monitor, cookie cutter and target list, the tool opening time, what it is attached to and targets, its look
// at, the flags of its tools, pad and couch role, the levelled tools' bundles, the info scene, its busy count and
// locks, the cookie cutter's state, its movement (position, destination, rotations, speeds), the tool in hand and the
// one asked for, the offset it is looked at from, the avatar action it borrowed, the crate it unpacks, its parameters,
// its dead reckoning and the scene it belongs to.
struct cursorInst_s {
  scene::sceneControlObjInst_s base;            // +0x000 (scene +108, clock +144)
  Ptr<cursorMain_s> players;                    // +0x0A0 the scene's cursor block while owned
  int32_t mode;                                 // +0x0A4
  int32_t wantedMode;                           // +0x0A8 the mode being set (cursor_meSetCursorMode)
  int8_t sessionKey;                            // +0x0AC
  int8_t playerKey;                             // +0x0AD the key of the cursor's player (its box's own cursor)
  uint8_t unknown_0AE[2];                       // +0x0AE
  ml::mlVec netPointA;                          // +0x0B0 another box's cursor clears its stick when nearer B than A
  uint8_t unknown_0BC[12];                      // +0x0BC
  ml::mlVec netPointB;                          // +0x0C8
  Ptr<cursorControls_s> controls;               // +0x0D4
  Ptr<cursorCamera_s> camera;                   // +0x0D8 the main cursor's only
  Ptr<cursorTarget_s> target;                   // +0x0DC
  Ptr<cursorMarker_s> marker;                   // +0x0E0
  cursorArea_s area;                            // +0x0E4
  Ptr<cursorSurfaceMonitor_s> surfaceMonitor;   // +0x4DC
  Ptr<cursorCookieCutter_s> cookieCutter;       // +0x4E0
  Ptr<cursorTargetList_s> targetList;           // +0x4E4 every avatar the cursor's tools placed
  float toolTime;                               // +0x4E8 the tool opening's time left
  Ptr<avatar::avatarInst_s> attached;           // +0x4EC the avatar it follows
  Ptr<avatar::avatarInst_s> targetAvatar;       // +0x4F0
  Ptr<scene::sceneLookAt_s> lookAt;             // +0x4F4
  int32_t toolsOpened;                          // +0x4F8 the default tool was opened (tools may open)
  int32_t padPushed;                            // +0x4FC its pad is on the scene's pad list
  int32_t couch;                                // +0x500 a box's second (couch) cursor, which its partner's camera shows
  int32_t removeMe;                             // +0x504 removed on its next tick; also keeps the camera on hand back
  int32_t released;                             // +0x508 control handed back (cursorInstHandBack)
  int32_t targetTicking;                        // +0x50C set while birds eye ticks the targets
  cursorToolBundle_u toolBundles[kCursorToolBundles];  // +0x510
  int32_t infoScene;                            // +0xE48 the info scene's handle, -1 for none
  uint32_t busyCount;                           // +0xE4C hijacks and talks (cursorInstHijack, cursorInstEndBusy)
  int32_t busyTargetMode;                       // +0xE50 the target's mode was cleared by a hijack
  uint32_t lockMask;                            // +0xE54 lock bits set directly
  ds::dsList2_s lockList;                       // +0xE58 4 byte blocks
  cursorLocks_s locks;                          // +0xE6C
  int32_t holdCount;                            // +0xEF8 the locks set
  Ptr<void> cutterShapeData;                    // +0xEFC the cookie cutter shape asset's data
  Ptr<void> cutterCells;                        // +0xF00 its cells
  Ptr<void> cutterOutlineData;                  // +0xF04
  int32_t cutterState;                          // +0xF08
  int32_t cutterCellsLeft;                      // +0xF0C
  int32_t playerSlot;                           // +0xF10
  int32_t deflect;                              // +0xF14 (from here to +0xF50 cleared by the constructor)
  uint8_t unknown_F18[4];                       // +0xF18
  int32_t deflectionFlag;                       // +0xF1C puts the cursor ahead of its partner; cleared with the tool
  uint8_t unknown_F20[28];                      // +0xF20
  int32_t delivering;                           // +0xF3C
  uint8_t unknown_F40[8];                       // +0xF40
  int32_t clipX;                                // +0xF48 on the garden's edge in x
  int32_t clipZ;                                // +0xF4C and in z
  int32_t help;                                 // +0xF50 the help shows
  ml::mlVec position;                           // +0xF54
  ml::mlVec destination;                        // +0xF60
  ml::mlVec positionDelta;                      // +0xF6C this tick's change of position
  ml::mlRot_s rotation;                         // +0xF78
  ml::mlRot_s destRotation;                     // +0xF84
  float suck;                                   // +0xF90
  float snapAngle;                              // +0xF94
  float suckDistance;                           // +0xF98
  float speed;                                  // +0xF9C
  float speedScale;                             // +0xFA0 a fertiliser being poured sets it
  float stickX;                                 // +0xFA4 the stick's move
  float stickZ;                                 // +0xFA8
  int32_t moved;                                // +0xFAC
  int32_t fast;                                 // +0xFB0
  float ease;                                   // +0xFB4
  float acceleration;                           // +0xFB8
  float boostScale;                             // +0xFBC
  float turboRingScale;                         // +0xFC0
  int32_t boosted;                              // +0xFC4 the turbo is on
  Ptr<cursorTool_s> tool;                       // +0xFC8
  int32_t openKind;                             // +0xFCC the tool open (8 for none)
  int32_t openSub;                              // +0xFD0
  int32_t nextKind;                             // +0xFD4 the tool asked for
  int32_t nextSub;                              // +0xFD8
  Ptr<void> toolData;                           // +0xFDC a copy of the data it opens with
  float toolCurve[kCursorCurveKeys];            // +0xFE0
  float toolOpenTime;                           // +0x1008
  float offsetMin;                              // +0x100C
  float offsetHeight;                           // +0x1010
  float offsetDistance;                         // +0x1014
  ml::mlVec offset;                             // +0x1018 the point it is looked at from
  ml::mlRot_s offsetRot;                        // +0x1024
  Ptr<avatar::avatarInst_s> borrowedAvatar;     // +0x1030 the avatar whose interface action it changed
  uint32_t borrowedGroup;                       // +0x1034
  uint32_t borrowedAction;                      // +0x1038 the action it had
  uint32_t borrowedSlot;                        // +0x103C
  float repeat;                                 // +0x1040 the frontend's repeat delay left
  Ptr<avatar::avatarInst_s> crate;              // +0x1044 the crate it unpacks
  Ptr<game::gameIdPatchupTask_s> patchupTask;  // +0x1048 the game id patch up waiting for an unpacked item
  Ptr<avatar::avatarInst_s> patchupData;        // +0x104C the slot that patch up fills
  cursorParams_s params;                        // +0x1050
  ml::mlVec start;                              // +0x1570 dead reckoning: where it started
  ml::mlVec drawPos;                            // +0x157C
  float startScale;                             // +0x1588
  float movementTime;                           // +0x158C
  Ptr<app::appScene_s> ownerScene;              // +0x1590
  uint8_t unknown_1594[4];                      // +0x1594
};

// ---------------------------------------------------------------------------------------------------------------------
// Checks against the retail layout (32 bit pointer mode)
// ---------------------------------------------------------------------------------------------------------------------

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorAreaVertex_s) == 20 && sizeof(cursorArea_s) == 1016 && offsetof(cursorArea_s, count) == 1000);
static_assert(sizeof(cursorTargetListNode_s) == 40 && offsetof(cursorTargetListNode_s, distance) == 28 && offsetof(cursorTargetListNode_s, isFixed) == 36);
static_assert(sizeof(cursorToolFunc_s) == 52 && sizeof(cursorTool_s) == 92 && offsetof(cursorTool_s, avatar) == 60 && offsetof(cursorTool_s, held) == 88);
static_assert(sizeof(cursorTargetInfo_s) == 20 && sizeof(cursorTarget_s) == 160 && offsetof(cursorTarget_s, changeFunc) == 32 && offsetof(cursorTarget_s, kinds) == 52);
static_assert(offsetof(cursorTarget_s, removing) == 88 && offsetof(cursorTarget_s, aim) == 128 && offsetof(cursorTarget_s, searchFlags) == 148);
static_assert(sizeof(cursorMain_s) == 208 && offsetof(cursorMain_s, main) == 20 && offsetof(cursorMain_s, ignoreLists) == 52);
static_assert(offsetof(cursorMain_s, pad) == 68 && offsetof(cursorMain_s, padName) == 72 && offsetof(cursorMain_s, padPushed) == 204);
static_assert(sizeof(cursorMain_s) == sizeof(scene::scenePinataCursorTargets_s));
static_assert(sizeof(cursorControlInput_s) == 20 && sizeof(cursorControls_s) == 140 && offsetof(cursorControls_s, frozen) == 136);
static_assert(sizeof(cursorLocks_s) == 140);
static_assert(sizeof(cursorParams_s) == 1312 && offsetof(cursorParams_s, controlsType) == 208 && offsetof(cursorParams_s, cameraAid) == 344);
static_assert(offsetof(cursorParams_s, targetParams) == 472 && offsetof(cursorParams_s, markerParams) == 600 && offsetof(cursorParams_s, suck) == 728);
static_assert(offsetof(cursorParams_s, defaultTool) == 752 && offsetof(cursorParams_s, toolOpenTime) == 800 && offsetof(cursorParams_s, repeatDelay) == 824);
static_assert(offsetof(cursorParams_s, couch) == 836 && offsetof(cursorParams_s, cookieCutter) == 848 && offsetof(cursorParams_s, playerSlot) == 1300);
static_assert(offsetof(cursorInst_s, netPointA) == 176 && offsetof(cursorInst_s, netPointB) == 200 && offsetof(cursorInst_s, patchupData) == 4172);
static_assert(offsetof(cursorInst_s, players) == 160 && offsetof(cursorInst_s, sessionKey) == 172 && offsetof(cursorInst_s, controls) == 212);
static_assert(offsetof(cursorInst_s, marker) == 224 && offsetof(cursorInst_s, area) == 228 && offsetof(cursorInst_s, surfaceMonitor) == 1244);
static_assert(offsetof(cursorInst_s, attached) == 1260 && offsetof(cursorInst_s, couch) == 1280 && offsetof(cursorInst_s, toolBundles) == 1296);
static_assert(offsetof(cursorInst_s, infoScene) == 3656 && offsetof(cursorInst_s, lockList) == 3672 && offsetof(cursorInst_s, locks) == 3692);
static_assert(offsetof(cursorInst_s, locks.busy) == 3780 && offsetof(cursorInst_s, holdCount) == 3832 && offsetof(cursorInst_s, cutterState) == 3848);
static_assert(offsetof(cursorInst_s, deflectionFlag) == 3868 && offsetof(cursorInst_s, clipX) == 3912 && offsetof(cursorInst_s, position) == 3924);
static_assert(offsetof(cursorInst_s, rotation) == 3960 && offsetof(cursorInst_s, suck) == 3984 && offsetof(cursorInst_s, moved) == 4012);
static_assert(offsetof(cursorInst_s, tool) == 4040 && offsetof(cursorInst_s, toolCurve) == 4064 && offsetof(cursorInst_s, offset) == 4120);
static_assert(offsetof(cursorInst_s, borrowedAvatar) == 4144 && offsetof(cursorInst_s, crate) == 4164 && offsetof(cursorInst_s, params) == 4176);
static_assert(offsetof(cursorInst_s, start) == 5488 && offsetof(cursorInst_s, movementTime) == 5516 && sizeof(cursorInst_s) == 5528);
#endif

}  // namespace detip::native::cursor
