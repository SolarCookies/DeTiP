#pragma once

// pinatascript, native: the pinata script's structures (stage 1 game/pinatascript). player_pending.h lays out the
// player's two, and entity_scenecontrol_pinata_gardenparts_pending.h the label and reference list, the same way until
// they include this header. The commands' own records are in pinatascript_callback_types.h.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::app {
struct appScene_s;  // the scene a script runs in (game/scene)
}  // namespace detip::native::app

namespace detip::native::cutscene {
struct cutsceneStackNode_s;  // a playing cutscene (stage 1 game/cutscene)
}  // namespace detip::native::cutscene

namespace detip::native::pinatascript {

// pinatascriptPlayerStatInst_s: a player's script stats (12 bytes, pinatascriptPlayerStatInstInit): three bit arrays
// by the stat's kind (1, 2, 3); the second holds the garden's player stats and may be missing.
struct pinatascriptPlayerStatInst_s {
  Ptr<ds::dsBitArray_s> arrays[3];
};

// pinatascriptPlayerActivityInst_s: a player's activities (8 bytes, pinatascriptPlayerActivityInstInit): a word set to
// 1 when made, and a dsList_s of 4 byte activities.
struct pinatascriptPlayerActivityInst_s {
  int32_t current;
  Ptr<ds::dsList_s> activities;
};

// pinatascriptLabel_s: a position in a script, also a reference list entry's name (32 bytes, pinatascriptLabel_Serialise).
struct pinatascriptLabel_s {
  uint8_t bytes[32];
};

// The item the script controller keeps in its reference list: an avatar's game id and a word (the owner flag when it
// is a key, whether the avatar came back after a load).
struct pinatascriptRefItem_s {
  obj::gameIdComplete_s id;
  uint8_t unknown_06[2];
  uint32_t value;
};

// pinatascriptReflistEntry_s (40 bytes on the guest): an entry's name, its item's size and a copy of the item.
struct pinatascriptReflistEntry_s {
  pinatascriptLabel_s name;  // +0x00 up to 31 characters
  uint32_t itemSize;         // +0x20
  Ptr<void> item;            // +0x24 glMemAlloc
};

// pinatascriptReflistInst_s (24 bytes): a script's reference list: its entries kept sorted by name, and the size of
// its items.
struct pinatascriptReflistInst_s {
  ds::dsList2_s list;
  uint32_t itemSize;  // +0x14
};

// ---------------------------------------------------------------------------------------------------------------------
// The script itself
// ---------------------------------------------------------------------------------------------------------------------

// pinatascriptOp_s: a command of a script asset, its header: a word the game does not read (the command's size on the
// console) and the command's opcode (0 ends the script). The command's own fields follow it in its record
// (pinatascript_callback_types.h); a script asset is a vector of the records (pinatascriptAsset_s), filled by the
// pinata script loader from the installed json.
struct pinatascriptOp_s {
  uint32_t unknown_00;  // +0x00
  uint32_t code;        // +0x04 pinatascriptOpcode_e
};

// The results a command's handler gives (the stage 1 kResult names): 1 waits for the next tick, 2 the script moved
// itself, 3 the command is done (true, for a check), 4 not yet (false), 5 ends the task or the script.
inline constexpr uint32_t kOpResultWait = 1;
inline constexpr uint32_t kOpResultMoved = 2;
inline constexpr uint32_t kOpResultDone = 3;
inline constexpr uint32_t kOpResultNotYet = 4;
inline constexpr uint32_t kOpResultEnd = 5;

struct pinatascriptInst_s;

// A command's handler (the table at 0x82BBBC18): the command and the script, its result.
using pinatascriptOpFunc = uint32_t (*)(pinatascriptOp_s* op, pinatascriptInst_s* inst);

// What a script calls once it finished (pinatascriptInstInitEx's endCallback), with the data it was given.
using pinatascriptEndFunc = void (*)(void* data);

// A subroutine the script calls (meAddSubroutine, an 8 byte block in the subroutines' list): its own labels and its
// script asset.
struct pinatascriptAsset_s;
struct pinatascriptSubroutine_s {
  Ptr<pinatascriptReflistInst_s> labels;  // +0x00 of Ptr<pinatascriptOp_s> items
  Ptr<pinatascriptAsset_s> asset;         // +0x04 its script asset
};

// A task of the task stack (8 bytes): the command to go back to after a subroutine and the labels it jumps by.
struct pinatascriptTask_s {
  Ptr<pinatascriptOp_s> op;               // +0x00
  Ptr<pinatascriptReflistInst_s> labels;  // +0x04
};

// pinatascriptInst_s: a running script (728 bytes on the guest, pinatascriptInstInitEx): its asset, where it is, its
// reference lists (the alerts it opened, the avatars it names, its labels, subroutines and checkpoints), its task
// stack, its scene and owner, its cutscene and the cutscene's camera, its timers, the callback for its end and the
// bundles it loads.
struct pinatascriptInst_s {
  uint8_t aid[obj::kAidSize];                       // +0x000 the script asset
  uint32_t value;                                   // +0x008 a value it was made with (1 for a nested script)
  uint32_t finished;                                // +0x00C also the script controller's pause
  Ptr<pinatascriptAsset_s> asset;                   // +0x010 the script asset
  Ptr<pinatascriptOp_s> current;                    // +0x014 the command running, null when finished
  Ptr<pinatascriptInst_s> child;                    // +0x018 a nested script run until it finishes
  Ptr<pinatascriptReflistInst_s> alerts;            // +0x01C uint32_t alert handles by name (Alert_TriggerCharacter)
  Ptr<pinatascriptReflistInst_s> avatars;           // +0x020 pinatascriptRefItem_s by name
  Ptr<pinatascriptReflistInst_s> labels;            // +0x024 Ptr<pinatascriptOp_s>: the labels (opcode 64)
  Ptr<pinatascriptReflistInst_s> subroutines;       // +0x028 Ptr<pinatascriptSubroutine_s> by short name
  Ptr<pinatascriptReflistInst_s> checkpoints;       // +0x02C Ptr<pinatascriptOp_s>: the checkpoints (opcode 94)
  Ptr<ds::dsList_s> taskStack;                      // +0x030 pinatascriptTask_s
  uint32_t ownsAvatars;                             // +0x034 the avatars list is its own
  Ptr<pinatascriptReflistInst_s> taskLabels;        // +0x038 the labels of the code running (a subroutine's own)
  Ptr<app::appScene_s> scene;                       // +0x03C
  Ptr<void> owner;                                  // +0x040 the scene controller that started it
  Ptr<cutscene::cutsceneStackNode_s> cutscene;           // +0x044
  cam::camVirt_s camera;                            // +0x048 the cutscene's camera
  uint32_t cutsceneSetupCam;                        // +0x0C0 the cursor camera is set up when the cutscene ends
  float timer;                                      // +0x0C4 Timer_Set, run down every tick
  float waitTime;                                   // +0x0C8 counted while waitCommand holds it
  Ptr<pinatascriptOp_s> waitCommand;                // +0x0CC the Sleep or WaitStart timing
  uint8_t unknown_0D0;                              // +0x0D0 cleared by the init
  uint8_t unknown_0D1[31];                          // +0x0D1
  Fn<pinatascriptEndFunc> endCallback;              // +0x0F0 called once as the script finishes
  Ptr<void> endCallbackData;                        // +0x0F4
  asset::assetDbPackageManagerLoadUnit_s loadUnit;  // +0x0F8 the bundles of UI_ShowCutsceneRemoteCamera
  uint32_t bundlesLoading;                          // +0x2D0
  uint8_t unknown_2D4[4];                           // +0x2D4
};

// The scene a video script command opens (scene 140; as the frontend's entitySceneControlPinataFrontendVideoData_s):
// the video's name, a word, whether it may be skipped, and the owner the frontend gives (none here).
inline constexpr uint32_t kPinataScriptVideoNameSize = 128;
struct pinatascriptVideoSceneData_s {
  char name[kPinataScriptVideoNameSize];  // +0x00
  uint32_t unknown_80;                    // +0x80 0
  uint32_t skippable;                     // +0x84
  Ptr<void> owner;                        // +0x88
};

// pinatascriptLocVideos_s: a localised video asset (UI_PlayLocVideo, aid_misc_pinata_locmovie_*), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): a name per language (128 bytes each
// on the console, the json's videos[i].name), an aid_ name where the language has one.
struct pinatascriptLocVideos_s {
  std::vector<std::string> names;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinatascriptReflistEntry_s) == 40 && sizeof(pinatascriptReflistInst_s) == 24);
static_assert(sizeof(pinatascriptPlayerStatInst_s) == 12 && sizeof(pinatascriptPlayerActivityInst_s) == 8);
static_assert(sizeof(pinatascriptSubroutine_s) == 8 && sizeof(pinatascriptTask_s) == 8 && sizeof(pinatascriptVideoSceneData_s) == 140);
// The native load unit is smaller than the guest's, so the offsets are the guest's up to it.
static_assert(offsetof(pinatascriptInst_s, camera) == 0x48 && offsetof(pinatascriptInst_s, cutsceneSetupCam) == 0xC0);
static_assert(offsetof(pinatascriptInst_s, waitCommand) == 0xCC && offsetof(pinatascriptInst_s, endCallback) == 0xF0 && offsetof(pinatascriptInst_s, loadUnit) == 0xF8);
#endif

}  // namespace detip::native::pinatascript
