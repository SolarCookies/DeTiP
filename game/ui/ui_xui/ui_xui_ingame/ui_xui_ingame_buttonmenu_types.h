#pragma once

// ui_xui_ingame_buttonmenu, native: the structs of ButtonMenu (scene 125, stage 1 ui_xui_ingame_buttonmenu.cpp), the
// button prompts panel of the garden, and of its proxy XuiButtonMenuProxy (ui_xui_ingame_buttonmenu_proxy.cpp), through
// which the xui system tells the menu of focus, state and action changes. The menu has two panels: the player's (the
// main cursor's, +640) and the couch player's (+796), each showing the actions of an avatar or of a focused scene in
// five slot buttons. Offsets in the comments are the guest's; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

inline constexpr uint32_t kButtonMenuSlots = 5;
inline constexpr uint32_t kButtonMenuPanels = 2;
inline constexpr uint32_t kButtonMenuArts = 8;

// An action as an avatar's juice or a scene keeps it (16 bytes, the support module's supportPinataActionExec_s): its id
// (+0), its hold kind (+4: 1 and 3 held), whether it is on (+8) and whether a hold was asked (+12).
using uiButtonMenuAction_s = support::supportPinataActionExec_s;

// A slot's art (16 bytes): the button's texture, its leaf and flash textures (open asset data), and its text's colour
// (red, green, blue and alpha bytes). The menu keeps one per slot key from +472 and three more for the couch panel's
// own actions (join +552, leave +568, swap +584).
struct uiButtonMenuArt_s {
  Ptr<const void> button;  // +0x0
  Ptr<const void> leaf;    // +0x4
  Ptr<const void> flash;   // +0x8
  uint8_t colour[4];       // +0xC
};

// One of a panel's five slots (16 bytes from the panel's +68): the art it shows, its button, whether its text waits to
// be set (or the button shows), and its fade's seconds.
struct uiButtonMenuSlot_s {
  Ptr<const uiButtonMenuArt_s> artShown;  // +0x0 (+68 of the panel)
  Ptr<uiXuiButton_s> button;              // +0x4 (+72)
  int32_t shows;                          // +0x8 (+76)
  float fade;                             // +0xC (+80)
};

// A panel's kinds (+40).
inline constexpr int32_t kButtonMenuPanelAvatar = 0;
inline constexpr int32_t kButtonMenuPanelScene = 1;
inline constexpr int32_t kButtonMenuPanelNone = 2;

// uiButtonMenuPanel_s (156 bytes): the handles of its controls (the five slot buttons A, B, X, Y and Back, then the
// d-pad left, right and up and the two thumb sticks), what it shows (an avatar's actions in a mode, through the
// commands text of the avatar's class, or a scene's), its slots, its user and whether a press is under way.
struct uiButtonMenuPanel_s {
  uiXuiHandle buttons[kButtonMenuSlots];    // +0x00 "buttonA" to "buttonBack" ("...cs" for the couch panel)
  uiXuiHandle dpadLeft;                     // +0x14
  uiXuiHandle dpadRight;                    // +0x18
  uiXuiHandle dpadUp;                       // +0x1C
  uiXuiHandle leftThumb;                    // +0x20 the bag
  uiXuiHandle rightThumb;                   // +0x24 the journal
  int32_t kind;                             // +0x28 kButtonMenuPanel*
  Ptr<avatar::avatarInst_s> avatar;         // +0x2C the avatar whose actions an avatar panel shows
  Ptr<const void> commands;                 // +0x30 the avatar's commands loc text (open asset data)
  uint32_t scene;                           // +0x34 the scene's id, -1 for none
  Ptr<const void> sceneCommands;            // +0x38 the scene's action command loc text
  uint32_t frozen;                          // +0x3C the panel ignores the cursor's avatars
  uint32_t mode;                            // +0x40 the action group (the avatar's juice mode) it shows
  uiButtonMenuSlot_s slots[kButtonMenuSlots];  // +0x44
  uint8_t user;                             // +0x94 the user its buttons answer, 66 before the first
  uint8_t unknown_95[3];
  uint32_t locked;                          // +0x98 set while a press is sent: its interface waits
};

struct XuiButtonMenuProxy_s;

// ButtonMenu (952 bytes): the slot art, the fade time, where the menu sits and how far its couch slide has gone, the
// held actions the story wants flashed, the button with the guide's focus, the focus proxy and the two panels.
struct uiButtonMenu_s {
  uiXuiScenePinata_s scene;
  uiButtonMenuArt_s art[kButtonMenuArts];   // +472
  float fadeTime;                           // +600 a slot's fade, from the menu's params
  ml::mlVec home;                           // +604 the menu's position
  uint32_t slideKind;                       // +616 0 home, 1 out of the way, 2 halfway
  Ptr<ds::dsList2_s> storyActions;          // +620 action ids, 8 byte blocks
  Ptr<uiXuiButton_s> focusButton;           // +624 the button with the guide's focus
  int32_t focusSent;                        // +628 the guide was told of focusButton
  Ptr<XuiButtonMenuProxy_s> proxy;          // +632
  float slideTime;                          // +636 the couch slide's seconds, counting down to 0
  uiButtonMenuPanel_s panels[kButtonMenuPanels];  // +640 the player's, +796 the couch player's
};

// The art blocks of the couch panel's own actions.
inline constexpr uint32_t kButtonMenuArtJoin = 5;
inline constexpr uint32_t kButtonMenuArtLeave = 6;
inline constexpr uint32_t kButtonMenuArtSwap = 7;

// ButtonMenu's vtable: the scene's, then SetPosition (+0x9C).
using uiButtonMenuSetPositionFunc = int32_t (*)(uiButtonMenu_s* self, const ml::mlVec* position);
struct uiButtonMenuFuncs_s {
  uiXuiSceneFuncs_s scene;
  Fn<uiButtonMenuSetPositionFunc> setPosition;  // +0x9C
};

// The block of the action a press holds (20 bytes, the menu keeps one for each panel at 0x83D1FA60): a copy of the action
// and the button pressed.
struct uiButtonMenuHeldAction_s {
  uiButtonMenuAction_s action;    // +0x00
  Ptr<uiXuiButton_s> button;      // +0x10
};

// XuiButtonMenuProxy (8 bytes): the menu's id in the handle manager and the xui system it was made on.
struct XuiButtonMenuProxy_s {
  uint32_t menu;                  // +0x0
  Ptr<uiXuiSystem_s> system;      // +0x4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiButtonMenuArt_s) == 16 && sizeof(uiButtonMenuSlot_s) == 16 && sizeof(uiButtonMenuAction_s) == 16);
static_assert(sizeof(uiButtonMenuPanel_s) == 156 && offsetof(uiButtonMenuPanel_s, kind) == 40 && offsetof(uiButtonMenuPanel_s, slots) == 68 && offsetof(uiButtonMenuPanel_s, user) == 148 && offsetof(uiButtonMenuPanel_s, locked) == 152);
static_assert(sizeof(uiButtonMenu_s) == 952 && offsetof(uiButtonMenu_s, art) == 472 && offsetof(uiButtonMenu_s, fadeTime) == 600 && offsetof(uiButtonMenu_s, home) == 604);
static_assert(offsetof(uiButtonMenu_s, storyActions) == 620 && offsetof(uiButtonMenu_s, proxy) == 632 && offsetof(uiButtonMenu_s, panels) == 640);
static_assert(sizeof(uiButtonMenuFuncs_s) == 160 && sizeof(uiButtonMenuHeldAction_s) == 20 && sizeof(XuiButtonMenuProxy_s) == 8);
#endif

}  // namespace detip::native::ui
