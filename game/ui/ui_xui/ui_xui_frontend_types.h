#pragma once

// ui_xui_frontend, native: the structs of the front end's XUI scenes and lists (stage 1
// game/ui/ui_xui/ui_xui_frontend): the attract sequence, the options list and its list, the player status, the title
// screen and its press start scene, the search list and its list, and the search options, with the blocks they are
// opened with. The same fields and order as the guest's objects after their base class; offsets in the comments are
// the guest's, checked in 32 bit pointer mode. The star menu (stage 1 ui_xui_frontend_starmenu.cpp) derives from the
// title screen here; its own structs are that file's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_system_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFrontendInst_s;  // the title screen's frontend controller

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::ui {

struct JournalCursor_s;  // the journal's cursor (ui_xui_ingame_journal_types.h)

using uiFrontendControl_s = entity::scenecontrol::entitySceneControlPinataFrontendInst_s;

// The choice callbacks the frontend controller hands its lists: the options list's and the search list's (context,
// kind, item) and the search options' (context, kind, title category, value band). The kinds are kFrontendChoose*.
// The first is the frontend's entitySceneControlPinataFrontendListFunc, the second its
// entitySceneControlPinataFrontendKeyboardFunc, type for type.
using uiFrontendChooseFunc = void (*)(uiFrontendControl_s* context, uint32_t kind, uint32_t item);
using uiSearchOptionsFunc = void (*)(uiFrontendControl_s* context, uint32_t kind, uint32_t category, uint32_t band);

inline constexpr uint32_t kFrontendChooseBack = 0;
inline constexpr uint32_t kFrontendChooseItem = 1;
inline constexpr uint32_t kFrontendChooseCancel = 3;
inline constexpr uint32_t kFrontendChooseClosed = 4;
inline constexpr uint32_t kFrontendNoItem = 0xFFFFFFFFu;

// ---------------------------------------------------------------------------------------------------------------------
// AttractSequence (scene 140, 496 bytes): the attract mode's videos.
// ---------------------------------------------------------------------------------------------------------------------

// uiAttractSequenceParams_s: the parameters asset ("attractSequenceParams", aid_misc_pinata_ui_params_attractsequence,
// copied whole into 0x83DC35A8), also its native record (docs/native_install.md 10.4, Misc as native records), the
// json's fields of the same names.
struct uiAttractSequenceParams_s {
  uint32_t unknown_00;
  float idleTime;       // +0x04 the seconds the title screen waits before it plays the attract sequence
  float attractLength;  // +0x08 the seconds before the attract sequence may end
};

// The block the attract sequence is opened with (the frontend's entitySceneControlPinataFrontendVideoData_s): a video
// asset's name (used when it starts "aid_"), whether it starts paused and may be skipped, and the frontend controller.
inline constexpr uint32_t kAttractVideoChars = 128;
struct uiAttractSequenceInit_s {
  char aid[kAttractVideoChars];   // +0x00
  uint32_t paused;                // +0x80
  uint32_t skippable;             // +0x84
  Ptr<uiFrontendControl_s> control;  // +0x88
};

struct uiAttractSequence_s {
  uiXuiScenePinata_s base;           // +0x000
  float time;                        // +0x1D8 the seconds it has run
  uint32_t timeUp;                   // +0x1DC it ran past the attract length
  Ptr<uiFrontendControl_s> control;  // +0x1E0
  uint32_t video;                    // +0x1E4 the nested video scene's id
  uint32_t paused;                   // +0x1E8
  uint32_t skippable;                // +0x1EC
};

// ---------------------------------------------------------------------------------------------------------------------
// FrontendOptionsList (scene 109, 496 bytes) and its list FrontendOptionsListItems (112 bytes).
// ---------------------------------------------------------------------------------------------------------------------

// The block the options list is opened with (the frontend's entitySceneControlPinataFrontendOptionsListBlock_s).
struct uiFrontendOptionsListInit_s {
  uint32_t checked;                    // +0x00 the item checked and selected
  uint32_t textless;                   // +0x04 the items show no numbers (and the list has none of its own)
  Fn<uiFrontendChooseFunc> choose;     // +0x08
  Ptr<uiFrontendControl_s> context;    // +0x0C
};

struct uiFrontendOptionsListItems_s {
  uiXuiHyperList_s hyper;   // +0x00 its entryName "frontend_options_list_entry"
  int32_t itemCount;        // +0x64
  uint32_t textless;        // +0x68
  uint32_t checked;         // +0x6C -1 for none
};

struct uiFrontendOptionsList_s {
  uiXuiScenePinata_s base;                  // +0x000
  Ptr<uiFrontendOptionsListItems_s> list;   // +0x1D8 "list_options"
  Fn<uiFrontendChooseFunc> choose;          // +0x1DC
  Ptr<uiFrontendControl_s> chooseContext;   // +0x1E0
  Ptr<JournalCursor_s> cursor;              // +0x1E4
  uiXuiHandle cursorButton;                 // +0x1E8 "button_Cursor"
  uint32_t cursorSnap;                      // +0x1EC the cursor jumps to the next selection
};

// ---------------------------------------------------------------------------------------------------------------------
// SearchOptions (scene 110, 528 bytes): the title category and garden value band to search for.
// ---------------------------------------------------------------------------------------------------------------------

// The block the search options are opened with (the frontend's entitySceneControlPinataFrontendKeyboardBlock_s).
struct uiSearchOptionsInit_s {
  Fn<uiSearchOptionsFunc> callback;    // +0x00
  Ptr<uiFrontendControl_s> control;    // +0x04
};

inline constexpr uint32_t kSearchOptionsArrows = 2;
struct uiSearchOptions_s {
  uiXuiScenePinata_s base;                        // +0x000
  Fn<uiSearchOptionsFunc> callback;               // +0x1D8
  Ptr<uiFrontendControl_s> control;               // +0x1DC the callback's context
  uiXuiHandle currentTitle;                       // +0x1E0 "currenttitle_text"
  uiXuiHandle titleChooser;                       // +0x1E4 "gardenertitle_option"
  uiXuiHandle valueChooser;                       // +0x1E8 "gardenvalue_option"
  uiXuiHandle titleArrows[kSearchOptionsArrows];  // +0x1EC "gardenertitle_left", "gardenertitle_right"
  uiXuiHandle valueArrows[kSearchOptionsArrows];  // +0x1F4 "gardenvalue_left", "gardenvalue_right"
  uiXuiHandle optionLeft;                         // +0x1FC "option_left", the navigation up from a chooser
  uiXuiHandle optionRight;                        // +0x200 "option_right", the navigation down
  uiXuiHandle searchButton;                       // +0x204 "search_button"
  int32_t titleCategory;                          // +0x208 0 to 9, 0 for any
  int32_t valueBand;                              // +0x20C 0 to 5, 0 for any
};

// ---------------------------------------------------------------------------------------------------------------------
// FrontendPlayerStatus (scene 81, 504 bytes): the garden's player, rank, cash and play time.
// ---------------------------------------------------------------------------------------------------------------------

struct uiFrontendPlayerStatus_s {
  uiXuiScenePinata_s base;           // +0x000
  uiXuiHandle gamertagText;          // +0x1D8 "text_Gamertag"
  uiXuiHandle rankText;              // +0x1DC "text_RankData"
  uiXuiHandle cashText;              // +0x1E0 "text_CashData"
  uiXuiHandle daysText;              // +0x1E4 "text_DaysData"
  uiXuiHandle hoursText;             // +0x1E8 "text_HoursData"
  uiXuiHandle minutesText;           // +0x1EC "text_MinutesData"
  uiXuiHandle gamerPicture;          // +0x1F0 "image_Gamerpiccy"
  Ptr<uiFrontendControl_s> control;  // +0x1F4 the init data itself
};

// ---------------------------------------------------------------------------------------------------------------------
// TitleScreen (508 bytes) and PressStart (scene 90, 520 bytes, a TitleScreen).
// ---------------------------------------------------------------------------------------------------------------------

// The title screen's modes (SetMode).
inline constexpr int32_t kTitleModeNone = 0;
inline constexpr int32_t kTitleModeWaitPress = 1;
inline constexpr int32_t kTitleModeSignIn = 2;
inline constexpr int32_t kTitleModeProfile = 3;
inline constexpr int32_t kTitleModeComplete = 4;

struct uiTitleScreen_s {
  uiXuiScenePinata_s base;   // +0x000
  uint32_t user;             // +0x1D8 the user who pressed start
  float idle;                // +0x1DC the idle seconds left before the attract sequence, -1 while off
  int32_t mode;              // +0x1E0 kTitleMode*
  uint32_t attractScene;     // +0x1E4 the attract sequence's id, -1 for none
  uint32_t unknown_1E8;      // +0x1E8 -1
  uint32_t signedInMask;     // +0x1EC the users signed in when the sign in started
  uint32_t guestUser;        // +0x1F0 the user has no live group of their own
  uiXuiHandle button;        // +0x1F4 "button_PressStart"
  uint32_t pressed;          // +0x1F8 a press message (135) came
};

// TitleScreen's vtable (vtbl_TitleScreen 0x8214CBC0): the scene's, then the mode 4 completion (+0x9C).
using uiTitleScreenCompleteFunc = uint32_t (*)(uiTitleScreen_s* self);
struct uiTitleScreenFuncs_s {
  uiXuiSceneFuncs_s scene;                    // +0x00
  Fn<uiTitleScreenCompleteFunc> onComplete;   // +0x9C
};

// The block the press start scene is opened with (the frontend's entitySceneControlPinataFrontendSceneData_s).
struct uiPressStartInit_s {
  Ptr<uiFrontendControl_s> control;  // +0x00
};

struct uiPressStart_s {
  uiTitleScreen_s title;             // +0x000
  uiXuiHandle pressButton;           // +0x1FC "button_PressA"
  uiXuiHandle extrasButton;          // +0x200 "button_PressBack"
  Ptr<uiFrontendControl_s> control;  // +0x204
};

// ---------------------------------------------------------------------------------------------------------------------
// FrontendSearchList (scene 111, 4176 bytes) and its list FrontendSearchListItems (124 bytes, uiFrontendSearchListItems_s
// of ui_xui_ingame_partymap_types.h, which the party map's functions share; here its entries are the uint32_t
// indices of the live search's open sessions).
// ---------------------------------------------------------------------------------------------------------------------

// The search kinds.
inline constexpr uint32_t kSearchListLive = 1;         // a custom Live search
inline constexpr uint32_t kSearchListSystemLink = 2;   // a System Link search

// The search list's modes (_MeUiXuiFrontendLiveSearchSetMode).
inline constexpr int32_t kSearchListModeSearching = 1;
inline constexpr int32_t kSearchListModeResults = 2;

// The block the search list is opened with (the frontend's entitySceneControlPinataFrontendOptionsBlock_s).
inline constexpr uint32_t kSearchListParams = 2;
struct uiFrontendSearchListInit_s {
  Fn<uiFrontendChooseFunc> choose;          // +0x00
  Ptr<uiFrontendControl_s> context;         // +0x04
  uint32_t searchType;                      // +0x08 kSearchList*
  uint32_t params[kSearchListParams];       // +0x0C the custom search's two words
};

// The QoS probe the list runs over the sessions found (a live::liveQosInst_s inside the scene, 3628 bytes on the
// guest; natively its pointers make it bigger). The scene keeps it as bytes, as the frontend's pending headers can not
// see the live types beside their own; live_qos_inst.cpp checks the size and alignment against the type.
inline constexpr uint32_t kSearchListQosBytes = DETIP_NATIVE_POINTER_BITS == 32 ? 3628 : 4240;
inline constexpr uint32_t kSearchListQosAlign = DETIP_NATIVE_POINTER_BITS == 32 ? 4 : 8;

struct uiFrontendSearchList_s {
  uiXuiScenePinata_s base;                   // +0x000
  uiXuiHandle list;                          // +0x1D8 "list_sessions"
  uiXuiHandle progress;                      // +0x1DC "text_progress"
  uint64_t valueMin;                         // +0x1E0 the garden value range, 0
  uint64_t valueMax;                         // +0x1E8 9999999
  int32_t searching;                         // +0x1F0 kSearchListMode*, 0 before the first
  Fn<uiFrontendChooseFunc> choose;           // +0x1F4
  Ptr<uiFrontendControl_s> chooseContext;    // +0x1F8
  uint32_t searchType;                       // +0x1FC
  uint32_t searchParams[kSearchListParams];  // +0x200
  Ptr<JournalCursor_s> cursor;               // +0x208
  uiXuiHandle cursorButton;                  // +0x20C "button_Cursor"
  uint32_t cursorSnap;                       // +0x210
  alignas(kSearchListQosAlign) uint8_t qos[kSearchListQosBytes];  // +0x214 a live::liveQosInst_s
  uint32_t qosOpen;                          // +0x1040
  uint32_t searchOpen;                       // +0x1044 the live search runs
  uint32_t chosen;                           // +0x1048 a session was chosen, until the scene shows again
  uint32_t unknown_104C;                     // +0x104C
};

static_assert(sizeof(uiAttractSequenceParams_s) == 12);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiAttractSequenceInit_s) == 140);
static_assert(sizeof(uiAttractSequence_s) == 496 && offsetof(uiAttractSequence_s, control) == 480 && offsetof(uiAttractSequence_s, skippable) == 492);
static_assert(sizeof(uiFrontendOptionsListInit_s) == 16 && sizeof(uiFrontendOptionsListItems_s) == 112 && offsetof(uiFrontendOptionsListItems_s, checked) == 108);
static_assert(sizeof(uiFrontendOptionsList_s) == 496 && offsetof(uiFrontendOptionsList_s, cursor) == 484 && offsetof(uiFrontendOptionsList_s, cursorSnap) == 492);
static_assert(sizeof(uiSearchOptionsInit_s) == 8 && sizeof(uiSearchOptions_s) == 528 && offsetof(uiSearchOptions_s, optionLeft) == 508 && offsetof(uiSearchOptions_s, titleCategory) == 520);
static_assert(sizeof(uiFrontendPlayerStatus_s) == 504 && offsetof(uiFrontendPlayerStatus_s, gamerPicture) == 496 && offsetof(uiFrontendPlayerStatus_s, control) == 500);
static_assert(sizeof(uiTitleScreen_s) == 508 && offsetof(uiTitleScreen_s, mode) == 480 && offsetof(uiTitleScreen_s, button) == 500);
static_assert(sizeof(uiTitleScreenFuncs_s) == 160 && sizeof(uiPressStart_s) == 520 && offsetof(uiPressStart_s, control) == 516);
static_assert(sizeof(uiFrontendSearchListInit_s) == 20 && sizeof(uiFrontendSearchList_s) == 4176);
static_assert(offsetof(uiFrontendSearchList_s, searching) == 496 && offsetof(uiFrontendSearchList_s, cursor) == 520 && offsetof(uiFrontendSearchList_s, qos) == 532);
static_assert(offsetof(uiFrontendSearchList_s, qosOpen) == 4160 && offsetof(uiFrontendSearchList_s, chosen) == 4168);
#endif

}  // namespace detip::native::ui
