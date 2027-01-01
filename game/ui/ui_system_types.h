#pragma once

// ui_system, native: the structs of the ui system (stage 1 game/ui/ui_system.cpp and ui_system/ui_system_pinata.cpp):
// the ui system instance (MeUiSystemInst at 0x83DBD4C0) with its callbacks and the xui system it runs, the pinata ui
// system's hook context, and the pinata ui system's state (the journal it opens and the guide that reminds the player
// what to do, 0x82BA1618). The same fields and order as the guest; offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_sfx_unit_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

struct uiXuiSystem_s;

// The ui system's callbacks (+0x04 to +0x24), set by uiSystemInit: the hook context's maker and killer, the tick, the
// draw hook, the message hook (answers nonzero when it took the message), the hooks the scene calls when it loads and
// when it is killed (both do nothing in the retail build), and the maker of the xui system (given the context and where
// to put it).
using uiSystemMakeContextFunc = void* (*)();
using uiSystemContextFunc = void (*)(void* context);
using uiSystemTickFunc = void (*)();
using uiSystemMessageHookFunc = uint32_t (*)(void* context, void* msg);
using uiSystemMakeRootFunc = void (*)(void* context, uiXuiSystem_s** root);
struct uiSystemCallbacks_s {
  Fn<uiSystemMakeContextFunc> onInit;       // +0x04 meOnInit (uiSystemPinata_meOnInit)
  Fn<uiSystemContextFunc> onKill;           // +0x08 meOnKill (uiSystemPinata_meOnKill)
  Fn<uiSystemTickFunc> onTick;              // +0x0C uiSystemPinata_meOnTick
  Fn<uiSystemContextFunc> drawHook;         // +0x10 none in the retail build
  Fn<uiSystemMessageHookFunc> messageHook;  // +0x14 meOnMessage (uiSystemPinata_meOnMessage)
  Fn<uiSystemContextFunc> onSceneLoad;      // +0x18 does nothing
  Fn<uiSystemContextFunc> onSceneKill;      // +0x1C does nothing
  Fn<uiSystemContextFunc> unknown_20;       // +0x20 none
  Fn<uiSystemMakeRootFunc> makeRoot;        // +0x24 uiXuiPinataInit
};

// The ui system instance (MeUiSystemInst, 0x83DBD4C0), its first 64 bytes. The guest's block goes on far past them
// (the bag cursor at +480, the saving screen's close request at +19116 and others); those are not this struct's.
struct uiSystemInst_s {
  uint32_t holdCount;                 // +0x00 nonzero: the ui system is held (nothing is drawn)
  uiSystemCallbacks_s callbacks;      // +0x04
  Ptr<uiXuiSystem_s> xuiSystem;       // +0x28 the root, null before the ui starts
  uint32_t user;                      // +0x2C the signed in user (the default pad)
  Ptr<ds::dsList_s> orthoAvatars;     // +0x30 Ptr<avatar::avatarInst_s> drawn in the orthographic camera
  Ptr<void> hookContext;              // +0x34 what onInit made (uiSystemPinata_s)
  Ptr<app::appScene_s> scene;         // +0x38 the scene the ui belongs to (stage 1 game/app/app_scene.cpp)
  int32_t capturePending;             // +0x3C the frame is resolved into the cursor tool camera's texture next draw
};

// The pinata ui system's hook context (8 bytes, glMemAlloc): the character event table at +4.
struct uiSystemPinata_s {
  uint32_t unknown_00;
  Ptr<void> characterEvents;  // +0x04 gameEventCharacterTableInit's table (stage 1 game/game_event)
};

// The journal's states (uiSystemPinataState_s.journalState): what to open once the journal is up.
inline constexpr uint32_t kJournalStateClosed = 0;
inline constexpr uint32_t kJournalStateTagEntry = 2;

// The pinata ui system's state (0x82BA1618, 568 bytes).
inline constexpr uint32_t kGuideCueChars = 128;
inline constexpr uint32_t kPressEffectKeys = 10;
struct uiSystemPinataState_s {
  uint32_t journalState;              // +0x000 kJournalState*, 1 to 10 the page to open once the journal is up
  uint32_t journalBorder;             // +0x004 the journal border scene's id, -1 none
  uint32_t journalPage;               // +0x008 the page scene's id, -1 none
  uint32_t journalFromGarden;         // +0x00C
  union {
    int32_t tag;                      // the species whose entry it opens on, or the page's tag
    Ptr<avatar::avatarInst_s> avatar; // state 3: the avatar the journal opens on
  } journalTarget;                    // +0x010
  uint32_t journalExtra;              // +0x014
  uint32_t guideFlag;                 // +0x018
  ds::dsList2_s guideClouds;          // +0x01C int32_t blocks
  ds::dsList2_s guideAlerts;          // +0x030 uint32_t: the scene ids of the alerts showing the guide
  uint32_t guideTune;                 // +0x044 the alert whose tune plays, -1 none
  scene::sceneSfxUnit_s guideSfx;     // +0x048 the tune's sound unit
  ds::dsList2_s guideFlagged;         // +0x09C Ptr<avatar::avatarInst_s>: the avatars the guide may speak through
  ds::dsList2_s guideSpeakers;        // +0x0B0 Ptr<avatar::avatarInst_s>: those of the active scene
  Ptr<avatar::avatarInst_s> guideSpeaking;  // +0x0C4 the avatar saying the reminder line
  char guideIntroCue[kGuideCueChars]; // +0x0C8 the tune's on cue and the speaker's intro line
  char guideLineCue[kGuideCueChars];  // +0x148 the tune's off cue and the speaker's reminder line
  float guideVolume;                  // +0x1C8 the tune's volume
  uint32_t guideRefresh;              // +0x1CC the guide is refreshed on the next tick
  float guideTimer;                   // +0x1D0 seconds to the reminder line (the tune's fade), a quiet NaN while off
  float guideInterval;                // +0x1D4 what the timer starts from
  float guideParam2;                  // +0x1D8 the button press effect's length in seconds
  float pressEffectOpacityKeys[kPressEffectKeys];  // +0x1DC the button press effect's opacity curve
  float pressEffectScaleKeys[kPressEffectKeys];    // +0x204 and its scale curve
  uint32_t guideTextScene;            // +0x22C the guide text scene's id, -1 none
  Ptr<avatar::avatarInst_s> guideShownSpeaker;  // +0x230 the speaker the guide text shows, null none
  uint32_t guideShownAlert;           // +0x234 the alert the guide text shows, -1 none
};

// uiSystemParams_s: the uiSystemParams asset (aid_misc_pinata_ui_params_system), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records), the json's fields of the same names. The cues took 128 bytes
// each on the console; the offsets are the console's.
struct uiSystemParams_s {
  std::string introCue;               // +0x000
  std::string lineCue;                // +0x080
  float volume;                       // +0x100
  float interval;                     // +0x104
  float param2;                       // +0x108 the button press effect's length
  float pressEffectOpacityKeys[kPressEffectKeys];  // +0x10C
  float pressEffectScaleKeys[kPressEffectKeys];    // +0x134
  uint8_t assetA[8];                  // +0x160 a pip list the system keeps open (tweaks +4)
  uint8_t assetB[8];                  // +0x168 a pip list the system keeps open (tweaks +0)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiSystemInst_s) == 64);
static_assert(sizeof(uiSystemPinata_s) == 8);
static_assert(sizeof(uiSystemPinataState_s) == 568);
static_assert(offsetof(uiSystemInst_s, xuiSystem) == 0x28 && offsetof(uiSystemInst_s, hookContext) == 0x34 && offsetof(uiSystemInst_s, capturePending) == 0x3C);
static_assert(offsetof(uiSystemPinataState_s, guideAlerts) == 0x30 && offsetof(uiSystemPinataState_s, guideSfx) == 0x48 && offsetof(uiSystemPinataState_s, guideFlagged) == 0x9C);
static_assert(offsetof(uiSystemPinataState_s, guideSpeaking) == 0xC4 && offsetof(uiSystemPinataState_s, guideVolume) == 0x1C8 && offsetof(uiSystemPinataState_s, pressEffectOpacityKeys) == 0x1DC);
static_assert(offsetof(uiSystemPinataState_s, pressEffectScaleKeys) == 0x204 && offsetof(uiSystemPinataState_s, guideTextScene) == 0x22C && offsetof(uiSystemPinataState_s, guideShownAlert) == 0x234);
#endif

}  // namespace detip::native::ui
