#pragma once

// scene, native: the pinata game's own structures (scene_main_pinata.cpp, scene_main_pinata/, scene_pinata_loading.cpp,
// scene_pinata_pause.cpp, scene_pinata_lighting.cpp): its lighting, its loading screen and pause, and what the pinata
// workspace's head holds (the cursor targets and the render jobs). The workspace itself is in scene_types.h.
//
// The cursor's target list (stage 1 game/cursor) is laid out here because only the pinata workspace holds it; the
// render manager's screen mask manager is its own (game/rendermanager/rendermanager_screenmask_types.h). Names are
// proposed where the beta PDB has none; offsets are the retail ones stage 1 uses, checked in 32 bit pointer
// mode.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

// cursorTargetList_s: a list of the avatars a cursor may target (12 bytes, stage 1 game/cursor/cursor_target/
// cursor_target_list.cpp): the end of its back links (always empty here), its first node, and the most it holds (-1
// for no limit). Laid out here until the cursor module is native.
struct cursorTargetList_s {
  Ptr<void> previous;
  Ptr<void> first;
  int32_t max;
};

}  // namespace detip::native::cursor

namespace detip::native::rendermanager {

// rendermanagerScreenMaskManager_s: the render manager's screen masks of a pinata scene, kept at
// sceneMainPinataWorkspace_s +0x8E0. Defined once, by the render manager (game/rendermanager/rendermanager.h), which
// reads its query list; the scene makes and clears it there.
struct rendermanagerScreenMaskManager_s;

}  // namespace detip::native::rendermanager

namespace detip::native::scene {

// scenePinataLightingWorkspace_s: the pinata game's lighting (held in place at sceneMainPinataWorkspace_s +0x83C, 4
// bytes; scenePinataLightingWorkspace_Serialise saves it).
struct scenePinataLightingWorkspace_s {
  int32_t mode;
};

// The function a scene keeps at sceneMainWorkspace_s +0x42B0 (its doneCallback): (scene, out), each writing a word
// through out. The pinata game's lighting installs scenePinataLightingPreRenderSetupCallback, which writes the draw mode;
// the race and the slot machine install meSetDoneCallback, which writes 1.
using sceneRenderSetupCallbackFunc = void (*)(app::appScene_s* scene, uint32_t* out);

// scenePinataLoadingWorkspace_s: the pinata garden's loading screen (8 bytes, scenePinataLoadingWorkspace_Serialise):
// its XUI handle and its mode.
struct scenePinataLoadingWorkspace_s {
  uint32_t handle;
  int32_t mode;
};

// scenePinataPauseWorkspace_s (name proposed): the pinata game's pause (the guest's at 0x83DBED8C, its first 16 bytes;
// the words at +0x3860 and +0x3864 that the pause reads belong to the tutorial and are reached through the ui module).
struct scenePinataPauseWorkspace_s {
  int32_t unknown_00;  // -1 after scenePinataPauseInit
  int32_t mode;        // kPauseMode*, scenePiantaPauseSetMode keeps it
  uint32_t cue;        // the pause tune's cue token (XACT_CUE_MUSPAUSE)
  int32_t streamRef;   // the pause tune's stream ref, -1 when none plays
};

// The pause's modes.
inline constexpr int32_t kPauseModeRunning = 1;
inline constexpr int32_t kPauseModePaused = 2;

// scenePinataCursorTargets_s (name proposed): the pinata workspace's ui game block (sceneMainPinataWorkspace_s +0x8E8,
// 208 bytes): the cursors that show an avatar's display, three target lists and the cursor's pad. Only the fields the
// construct and destruct touch are named. The cursor module reads the same block as cursor::cursorMain_s, so the two
// lay their fields out alike in both pointer modes (checked in game/cursor/cursor_support.h).
inline constexpr int kScenePinataTargetLists = 3;
struct scenePinataCursorTargets_s {
  int32_t active;                                // +0x00 1 while made
  Ptr<cursor::cursorInst_s> cursorsByKey[4];     // +0x04 the cursor of each session key (cursorMain_s.byKey), cleared by the construct
  Ptr<cursor::cursorInst_s> cursorShown;         // +0x14 the cursor whose display is shown (slot 0)
  Ptr<cursor::cursorInst_s> cursorOther;         // +0x18 the other one (slot 1)
  int32_t unknown_1C;                            // +0x1C 8 after the construct
  int32_t unknown_20;                            // +0x20 60 after the construct
  uint8_t unknown_24[4];                         // +0x24
  int32_t unknown_28;                            // +0x28 cleared by the construct
  int32_t unknown_2C;                            // +0x2C cleared by the construct
  uint8_t unknown_30[4];                         // +0x30
  Ptr<cursor::cursorTargetList_s> targetLists[kScenePinataTargetLists];  // +0x34
  int32_t padActive;                             // +0x40 1 while the pad is made
  Ptr<pad::padInfo_s> pad;                       // +0x44 made by padInfoInit
  uint8_t padFlag;                               // +0x48
  uint8_t unknown_49[127];                       // +0x49
  int32_t unknown_C8;                            // +0xC8 cleared by the construct and the destruct
  int32_t unknown_CC;                            // +0xCC likewise
};

// scenePinataRenderJobs_s: the pinata workspace's animation manager (sceneMainPinataWorkspace_s +0x9BC, 24 bytes): the
// same structure as avatar::avatarAnimManagerWorkspace_s (stage 1 game/avatar), which avatars point at. It is mirrored
// here because the avatar types header lays out scene structures of its own and cannot be included by the scene's.
// Newly registered avatars wait in the first list; the two lists are animated on alternate ticks.
inline constexpr int kScenePinataRenderTurns = 2;
struct scenePinataRenderJobs_s {
  Ptr<ds::dsList2_s> newlyRegisteredList;                     // +0x00 avatar pointers
  Ptr<ds::dsList2_s> avatarLists[kScenePinataRenderTurns];    // +0x04 avatar pointers
  int32_t totalNumAvatars;                                    // +0x0C the lists are walked while above 0
  int32_t curTickList;                                        // +0x10 the list animated next
  int32_t curInsertList;                                      // +0x14 the shorter list, which the next avatar joins
};

// The pinata game's settings that sceneMainPinataReset puts back (the guest's at 0x82BA6C98; names proposed after the
// stage 1 values).
struct scenePinataGameSettings_s {
  float range;     // 40 after a reset
  int32_t count;   // 25 after a reset
  float seconds;   // 25 after a reset
};

// The generator's peek numbering sceneMainPinataConstruct makes once: each usable species numbered in order (the
// guest's table of 166 words at 0x83D1DD18, by tag - 3; natively a word for each of the game's, none for a mod's) and
// how many there are (the word at 0x83DC2358).
struct scenePinataPeek_s {
  std::vector<uint32_t> speciesIndex;
  uint32_t count;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursor::cursorTargetList_s) == 12);
static_assert(sizeof(scenePinataLightingWorkspace_s) == 4 && sizeof(scenePinataLoadingWorkspace_s) == 8 && sizeof(scenePinataPauseWorkspace_s) == 16);
static_assert(sizeof(scenePinataCursorTargets_s) == 208 && offsetof(scenePinataCursorTargets_s, cursorShown) == 20 && offsetof(scenePinataCursorTargets_s, targetLists) == 52);
static_assert(offsetof(scenePinataCursorTargets_s, pad) == 68 && offsetof(scenePinataCursorTargets_s, padFlag) == 72 && offsetof(scenePinataCursorTargets_s, unknown_C8) == 200);
static_assert(sizeof(scenePinataRenderJobs_s) == 24 && offsetof(scenePinataRenderJobs_s, totalNumAvatars) == 12 && offsetof(scenePinataRenderJobs_s, curTickList) == 16);
#endif

}  // namespace detip::native::scene
