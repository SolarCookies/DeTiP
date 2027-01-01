#pragma once

// ui_xui_ingame_starmenu, native: the star menu's structures (stage 1 ui_xui_ingame_starmenu.cpp, and the fields its
// front end part, stage 1 ui_xui_frontend_starmenu.cpp, reads): the menu scene, the block it is opened with, the items
// asset its rings are built from and its dummy control. Fields keep the guest's order; the sizes are asserted in 32 bit
// mode.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {
struct entitySceneControlPinataFrontendInst_s;   // the front end's scene controller
struct entitySceneControlPinataJournalPage_s;    // a page of the journal's history (the journal ring's)
}  // namespace detip::native::entity::scenecontrol

namespace detip::native::fx {
struct effectScreenBlur;
}  // namespace detip::native::fx

namespace detip::native::ds {
struct dsList2_s;
}  // namespace detip::native::ds

namespace detip::native::ui {

struct uiXuiSpeechBubble_s;  // an html speech bubble (ui_xui_class_controls_types.h)

// The menu's display types (StarMenu.type): the avatar's ring, the journal's, the village's, the competition's, the
// front end's, the pause menu, the tool ring's packets, and native only the tool ring's bags (the More Bags setting).
inline constexpr int32_t kStarMenuAvatar = 0;
inline constexpr int32_t kStarMenuJournal = 1;
inline constexpr int32_t kStarMenuVillage = 2;
inline constexpr int32_t kStarMenuCompetition = 3;
inline constexpr int32_t kStarMenuFrontend = 4;
inline constexpr int32_t kStarMenuPause = 5;
inline constexpr int32_t kStarMenuPacket = 6;
inline constexpr int32_t kStarMenuBags = 7;

inline constexpr uint32_t kStarMenuLeaves = 8;
inline constexpr uint32_t kStarMenuNoLeaf = 8;
inline constexpr uint32_t kStarMenuSaveTextChars = 256;

// StarMenu (scene 77, 2456 bytes on the guest): eight leaves round a selection pointer, each with a button running an
// item of the ring's items asset; the texts above, below and beside them; the waits the items start (a rename, a
// helper's money, the crate's alerts); the front end's save game slots and texts.
struct uiStarMenu_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle leaves[kStarMenuLeaves];               // +0x1D8 "leaf_%d"
  uiXuiHandle leafButtons[kStarMenuLeaves];          // +0x1F8 "leafbutton_%d"
  Ptr<void> leafIcons[kStarMenuLeaves];              // +0x218 each leaf's icon texture
  int32_t canFreeIcon[kStarMenuLeaves];              // +0x238 the menu opened the icon and closes it
  int32_t textIsHtml[kStarMenuLeaves];               // +0x258 the leaf's text goes in the html bubble
  uiXuiHandle btnSelection;                          // +0x278 "button_Selection", the pointer
  uiXuiHandle selectedLeafText;                      // +0x27C "text_Selection"
  uiXuiHandle dummyControl;                          // +0x280 "control_Dummy"
  uint32_t unknown_284;                              // +0x284 -1
  uint32_t unknown_288;                              // +0x288 -1
  uint32_t unknown_28C;                              // +0x28C -1
  uint32_t shopId;                                   // +0x290 the service a networked client asked for (12 at first)
  int32_t shopAway;                                  // +0x294 the focus went to the shop and the menu waits for it back
  int32_t talking;                                   // +0x298 the cursor's item menu is told when the menu goes
  uint32_t interfaceParam;                           // +0x29C passed on to _MeUpdateInterfaceForAvatar
  int32_t shopPending;                               // +0x2A0 waiting for the shop's reply
  int32_t helperPending;                             // +0x2A4 waiting for a helper's reply
  int32_t commandHeld;                               // +0x2A8 a rename runs, the command held back
  uint32_t unknown_2AC[7];                           // +0x2AC
  int32_t type;                                      // +0x2C8 kStarMenu*
  int32_t sackEvent;                                 // +0x2CC the helper sack's game event, -1 for none
  int32_t giveMoney;                                 // +0x2D0 the helper give money alert, -1 for none
  int32_t cashPip;                                   // +0x2D4 the crate cash pip, -1 for none
  uint32_t interfaceSelection;                       // +0x2D8 what _MeRefreshOrBuildMenu hands on as the parameter
  int32_t giveMoneyPending;                          // +0x2DC a helper's give money waits for its money level
  Ptr<entity::scenecontrol::entitySceneControlPinataJournalPage_s> journalPage;  // +0x2E0 the journal ring's page
  int32_t journalEnabled;                            // +0x2E4 the page's enable word, as last seen
  int32_t hasTopText;                                // +0x2E8
  uiXuiHandle topControl;                            // +0x2EC "control_TopText"
  uiXuiHandle bottomControl;                         // +0x2F0 "control_BottomText"
  uiXuiHandle topText;                               // +0x2F4 "text_TopText"
  Ptr<uiXuiSpeechBubble_s> topBubble;                // +0x2F8 "text_TopTextHtml"
  uiXuiHandle bottomText;                            // +0x2FC "text_BottomText"
  Ptr<uiXuiSpeechBubble_s> bottomBubble;             // +0x300 "text_BottomTextHtml"
  int32_t showsHtmlText;                             // +0x304
  uiXuiHandle bottomLeftControl;                     // +0x308 "control_BottomLeftText"
  uiXuiHandle bottomLeftText;                        // +0x30C "text_BottomLeftText"
  int32_t showNewBackground;                         // +0x310 a leaf shows its new or hint background
  int32_t refreshOnShow;                             // +0x314 1 at first: the first show does not rebuild
  Ptr<fx::effectScreenBlur> blurEffect;              // +0x318 the screen blur behind the menu
  int32_t heldPopup;                                 // +0x31C the menu holds the credits scene
  uint32_t hadSelection;                             // +0x320 the action pressed while the menu was idle and shown
  ml::mlVec2 stickPrevious;                          // +0x324 the stick's last direction
  int32_t hintShown;                                 // +0x32C the menu is on the journal's hint list
  uint32_t selected;                                 // +0x330 the selected leaf, kStarMenuNoLeaf for none
  Ptr<avatar::avatarInst_s> target;                  // +0x334
  Ptr<entity::scenecontrol::entitySceneControlPinataFrontendInst_s> frontendController;  // +0x338
  uint32_t frontendMenu;                             // +0x33C the front end menu shown (its mode)
  int32_t noNested;                                  // +0x340 there is no scene to go back to
  uint32_t signedIn;                                 // +0x344 the sign in state and user the menu was built for
  uint32_t signedUser;                               // +0x348
  uint32_t unknown_34C;                              // +0x34C
  int32_t goBack;                                    // +0x350 the front end goes back to backTarget when it is up
  int32_t refreshLater;                              // +0x354 the front end rebuilds once it is idle
  uint32_t unknown_358;                              // +0x358
  uint32_t unknown_35C;                              // +0x35C -1
  uint32_t unknown_360;                              // +0x360
  float seenTime;                                    // +0x364 how long the front end has been up before its first press
  uint32_t unknown_368;                              // +0x368
  int32_t autoSaveCountdown;                         // +0x36C ticks until the menu closes and saves
  int32_t guideOnClose;                              // +0x370 the guide's texture goes when the menu closes
  int32_t saveMode;                                  // +0x374 6 while the front end shows the save game slots
  uint32_t saveSelected;                             // +0x378
  uint32_t saveFlags;                                // +0x37C
  uint32_t backTarget;                               // +0x380 the scene the front end goes back to (its save title)
  Ptr<void> saveJob;                                 // +0x384 the save games' enumeration
  Ptr<ds::dsList2_s> saveList;                       // +0x388 the save game slots (a description at +408 of each)
  int32_t saveListOwned;                             // +0x38C
  uint32_t saveCount;                                // +0x390
  uint32_t saveFirstSlot;                            // +0x394
  char16_t saveDescription[kStarMenuSaveTextChars];          // +0x398 the front end's save game texts
  char16_t saveDescriptionInvalid[kStarMenuSaveTextChars];   // +0x598
  char16_t saveDescriptionCorrupt[kStarMenuSaveTextChars];   // +0x798
};

// The block the menu is opened with (32 bytes): its type, then by type the target (the avatar ring, the competition),
// the journal page (the journal ring), the front end's controller and its set up words (the front end), or the pause
// mode (the pause menu); and whether the cursor's item menu is told when it goes.
struct uiStarMenuInit_s {
  int32_t type;            // +0x00 kStarMenu*
  union {
    Ptr<void> data;        // +0x04
    uint32_t pauseMode;
  };
  uint32_t mode;           // +0x08 the front end's
  uint32_t title;          // +0x0C
  uint32_t slot;           // +0x10
  Ptr<void> list;          // +0x14
  uint32_t selection;      // +0x18
  uint32_t talking;        // +0x1C
};

// uiStarMenuItems_s: the items asset of a ring (aid_misc_pinata_ui_starmenu_*, aid_misc_pinata_ui_journal_*), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): eight items in leaf order (the
// json's items[i], each record of 136 bytes on the console), then the loc text's aid and the top text's key. The texts
// took 32 bytes each on the console, the loc text's aid 128; the asset ends 32 bytes into topText, though the reader may
// look 128 bytes far.
struct uiStarMenuItemRecord_s {
  int32_t item;                 // dbUIMenuItemParam_e
  uint8_t texture[8];           // the icon's asset id
  std::string label;            // a key of the loc text's "starmenu" section
  int32_t colour;               // uiXuiIngameStarMenuColour_e
  uint8_t disabledTexture[8];
  std::string disabledLabel;
  std::string description;      // the pause menu's description key
};
struct uiStarMenuItems_s {
  uiStarMenuItemRecord_s records[kStarMenuLeaves];
  std::string locText;          // the loc text's aid
  std::string topText;          // the top text's key
};

// StarMenuDummyControl (8 bytes on the guest): the control the focus goes to while no leaf can take it.
struct uiStarMenuDummyControl_s {
  uiXuiElementImpl_s impl;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiStarMenu_s) == 2456 && offsetof(uiStarMenu_s, btnSelection) == 632 && offsetof(uiStarMenu_s, type) == 712);
static_assert(offsetof(uiStarMenu_s, journalPage) == 736 && offsetof(uiStarMenu_s, blurEffect) == 792 && offsetof(uiStarMenu_s, selected) == 816);
static_assert(offsetof(uiStarMenu_s, frontendController) == 824 && offsetof(uiStarMenu_s, autoSaveCountdown) == 876 && offsetof(uiStarMenu_s, saveList) == 904);
static_assert(offsetof(uiStarMenu_s, saveDescription) == 920 && offsetof(uiStarMenu_s, saveDescriptionCorrupt) == 1944);
static_assert(sizeof(uiStarMenuInit_s) == 32 && sizeof(uiStarMenuDummyControl_s) == 8);
#endif

}  // namespace detip::native::ui
