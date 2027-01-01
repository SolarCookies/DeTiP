#pragma once

// pinatascript_callback, native: the records of the script commands (stage 1 game/pinatascript/pinatascript_callback.cpp
// reads them by offset). Each starts with the command's header; the sizes are the opcode table's. A script is a raw
// asset record the native loader fills from the installed json; no record holds a pointer, so each is laid out as on
// the guest in both pointer modes (checked below). Names are proposed from what the handlers do with the fields.

#include <cstdint>
#include <vector>

#include "game/pinatascript/pinatascript_types.h"
#include "ml/ml_types.h"

namespace detip::native::pinatascript {

// The bytes of a text field (a cue, a video, a phrase) and of a strategy's name.
inline constexpr uint32_t kCmdTextSize = 128;
inline constexpr uint32_t kCmdStrategyNameSize = 64;

// An asset id as a command holds it.
struct pinatascriptCmdAid_s {
  uint8_t bytes[obj::kAidSize];
};

// Commands with a word or two and nothing else (16 bytes): a stat, a time, a tool, an id.
struct pinatascriptCmdWord_s {
  pinatascriptOp_s op;
  uint32_t value;        // +0x08
  uint32_t second;       // +0x0C
};

// Commands of one float (16 bytes): a sleep's time, the timer, the clock's scale.
struct pinatascriptCmdFloat_s {
  pinatascriptOp_s op;
  float value;           // +0x08
  uint8_t unknown_0C[4];  // +0x0C
};

// Commands of one asset (16 bytes): a subroutine, a nested script, a width.
struct pinatascriptCmdAidOnly_s {
  pinatascriptOp_s op;
  pinatascriptCmdAid_s aid;  // +0x08
};

// Commands of one name (40 bytes): an avatar's reference, a label, an alert's name, a checkpoint.
struct pinatascriptCmdName_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;  // +0x08
};

// Commands of an avatar's reference and two words (48 bytes).
struct pinatascriptCmdNameWords_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;  // +0x08
  uint32_t first;            // +0x28
  uint32_t second;           // +0x2C
};

// Alert_TriggerCharacter (152 bytes): the name the alert it opens is kept by, the character, the line's asset, the
// alert's parameters (laid out as gameEventAlertParams_s; the original writes the address of its answer into +76),
// and the references of the avatar the line is said by and of its subject.
struct pinatascriptCmdTriggerCharacter_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;      // +0x08
  uint32_t character;            // +0x28
  uint8_t unknown_2C[4];         // +0x2C
  pinatascriptCmdAid_s line;     // +0x30
  uint32_t automatic;            // +0x38
  uint32_t keepOpen;             // +0x3C
  uint32_t timed;                // +0x40
  uint32_t dismissable;          // +0x44
  uint32_t viewedCancelled;      // +0x48
  uint32_t answer;               // +0x4C the guest address of the answer, written by the handler
  uint32_t returnMode;           // +0x50
  uint32_t unknown_54;           // +0x54
  pinatascriptLabel_s speaker;   // +0x58
  pinatascriptLabel_s subject;   // +0x78
};

// Actor_AddPhrase (248 bytes): the actor's reference, the phrase, its repetitions and priority, the strategy it leads
// to and its type.
struct pinatascriptCmdAddPhrase_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;                 // +0x08
  char phrase[kCmdTextSize];                // +0x28
  uint32_t repetitions;                     // +0xA8
  uint32_t priority;                        // +0xAC
  char strategy[kCmdStrategyNameSize];      // +0xB0
  uint32_t type;                            // +0xF0
  uint8_t unknown_F4[4];                    // +0xF4
};

// Actor_SetStrategy and Actor_SetNextStrategy (104 bytes): the actor's reference and the strategy's name.
struct pinatascriptCmdStrategy_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;                 // +0x08
  char strategy[kCmdStrategyNameSize];      // +0x28
};

// Actor_TalkToPlayer (248 bytes): the actor's reference, whether its strategy is left alone, what it says, the strategy
// it goes on with (1000 none) and two words the talk is started with.
struct pinatascriptCmdTalkToPlayer_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;                 // +0x08
  uint32_t keepStrategy;                    // +0x28
  char speech[kCmdTextSize];                // +0x2C
  char strategy[kCmdStrategyNameSize];      // +0xAC
  uint32_t first;                           // +0xEC
  uint32_t second;                          // +0xF0
  uint8_t unknown_F4[4];                    // +0xF4
};

// Search_CheckTargetInGroup1083 (24 bytes) and 1105 (32 bytes, with its flag): the tag and the tag group.
struct pinatascriptCmdTargetInGroup_s {
  pinatascriptOp_s op;
  int32_t tag;                    // +0x08
  uint8_t unknown_0C[4];          // +0x0C
  pinatascriptCmdAid_s group;     // +0x10
  uint32_t flagged;               // +0x18 1105 only
  uint8_t unknown_1C[4];          // +0x1C
};

// Audio_PlayOneShot (144 bytes): the cue and its volume.
struct pinatascriptCmdPlayOneShot_s {
  pinatascriptOp_s op;
  char cue[kCmdTextSize];         // +0x08
  float volume;                   // +0x88
  uint8_t unknown_8C[4];          // +0x8C
};

// Avatar_Place (80 bytes): the reference, the tag, the position (its height cleared), the yaw in degrees, the age, the
// owner and the reference's value.
struct pinatascriptCmdAvatarPlace_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;       // +0x08
  int32_t tag;                    // +0x28
  ml::mlVec position;             // +0x2C
  int32_t yaw;                    // +0x38
  float age;                      // +0x3C
  uint32_t owner;                 // +0x40
  uint32_t value;                 // +0x44
  uint8_t unknown_48[8];          // +0x48
};

// Avatar_SetPosition (56 bytes): the reference, the position and the yaw in degrees.
struct pinatascriptCmdAvatarSetPosition_s {
  pinatascriptOp_s op;
  pinatascriptLabel_s name;       // +0x08
  ml::mlVec position;             // +0x28
  int32_t yaw;                    // +0x34
};

// The cursor commands' tests of an avatar (20 bytes): whether residency is tested and the residency wanted (an avatar
// of class 0 or 2 with a body has its wants resident flag, any other counts as resident); the maturity wanted (0 and 1
// for any); whether the class 0 avatar's can mate word must be set (1) or clear (other values); whether it must have
// (1) or not have (2) a memory of requirement 1615, or (3, the target check only) its body flag 24 clear.
struct pinatascriptCmdAvatarChecks_s {
  uint32_t testResidency;         // +0x00
  uint32_t residency;             // +0x04
  int32_t maturity;               // +0x08
  int32_t canMate;                // +0x0C
  int32_t memories;               // +0x10
};

// Cursor_CheckCarrying (24 bytes), Cursor_CheckPickedUp and Cursor_CheckHeld (40 bytes): the tag, the class, whether
// the class is tested instead of the tag, and the avatar's tests.
struct pinatascriptCmdCursorCheck_s {
  pinatascriptOp_s op;
  int32_t tag;                            // +0x08
  int32_t tagClass;                       // +0x0C
  uint32_t byClass;                       // +0x10
  pinatascriptCmdAvatarChecks_s checks;   // +0x14 CheckPickedUp and CheckHeld only
};

// Cursor_CheckTarget (48 bytes): as the other checks, with the tool's type the cursor must hold (when testTool is set;
// 8 is no tool).
struct pinatascriptCmdCursorCheckTarget_s {
  pinatascriptOp_s op;
  int32_t tag;                            // +0x08
  int32_t tagClass;                       // +0x0C
  uint32_t byClass;                       // +0x10
  uint32_t testTool;                      // +0x14
  uint32_t tool;                          // +0x18
  pinatascriptCmdAvatarChecks_s checks;   // +0x1C
};

// Cursor_SetCameraParams (40 bytes): each of the cursor camera's pitch, height, distance and yaw, with whether it is set.
struct pinatascriptCmdCameraParams_s {
  pinatascriptOp_s op;
  uint32_t setPitch;              // +0x08
  float pitch;                    // +0x0C
  uint32_t setHeight;             // +0x10
  float height;                   // +0x14
  uint32_t setDistance;           // +0x18
  float distance;                 // +0x1C
  uint32_t setYaw;                // +0x20
  float yaw;                      // +0x24
};

// Cursor_SetPosition (24 bytes): the position (its height cleared) and the yaw in degrees.
struct pinatascriptCmdCursorSetPosition_s {
  pinatascriptOp_s op;
  ml::mlVec position;             // +0x08
  int32_t yaw;                    // +0x14
};

// Cutscene_Play (152 bytes): the cutscene, its one shot cue and volume, and whether the cursor camera is set up after it.
struct pinatascriptCmdCutscenePlay_s {
  pinatascriptOp_s op;
  pinatascriptCmdAid_s cutscene;  // +0x08
  char cue[kCmdTextSize];         // +0x10
  float volume;                   // +0x90
  uint32_t setupCamera;           // +0x94
};

// The search filter some commands give the scene's searches (pinatascriptSearchFilter, 12 bytes): the maturity wanted
// (0 and 1 for any), the mating flag (1 wants it set, others clear) and a mode (1 and 2 want or forbid a memory of
// requirement 1615, 3 a clear body flag 24).
struct pinatascriptSearchFilter_s {
  int32_t maturity;               // +0x00
  int32_t mating;                 // +0x04
  int32_t mode;                   // +0x08
};

// Flagging_SetAvatarFlagged (48 bytes): the flag to give the closest pinata, its tag or class, the search's two
// attribute flags and its filter.
struct pinatascriptCmdSetAvatarFlagged_s {
  pinatascriptOp_s op;
  uint32_t flagged;                       // +0x08
  int32_t tag;                            // +0x0C
  int32_t tagClass;                       // +0x10
  uint32_t byClass;                       // +0x14
  uint32_t attributeA;                    // +0x18 0x00400000
  uint32_t attributeB;                    // +0x1C 0x00800000
  pinatascriptSearchFilter_s filter;      // +0x20
  uint8_t unknown_2C[4];                  // +0x2C
};

// UI_ShowClosestPinataInfo (40 bytes): the tag or class, the search's two attribute flags and its filter.
struct pinatascriptCmdShowClosestPinataInfo_s {
  pinatascriptOp_s op;
  int32_t tag;                            // +0x08
  int32_t tagClass;                       // +0x0C
  uint32_t byClass;                       // +0x10
  uint32_t attributeA;                    // +0x14 0x00400000
  uint32_t attributeB;                    // +0x18 0x00800000
  pinatascriptSearchFilter_s filter;      // +0x1C
};

// FlowControl_IfEnd (56 bytes): what follows the if (0 a subroutine call, 1 a jump to a label, 2 a return), the
// subroutine and the label.
struct pinatascriptCmdIfEnd_s {
  pinatascriptOp_s op;
  uint32_t action;                        // +0x08
  uint8_t unknown_0C[4];                  // +0x0C
  pinatascriptCmdAid_s subroutine;        // +0x10
  pinatascriptLabel_s label;              // +0x18
};

// FlowControl_WaitStart (16 bytes): whether the wait is timed and its time.
struct pinatascriptCmdWaitStart_s {
  pinatascriptOp_s op;
  uint32_t timed;                 // +0x08
  float time;                     // +0x0C
};


// How a count is compared with the wanted count: 0 equal, 1 more than it, 2 fewer than it.
struct pinatascriptCmdCountCompare_s {
  uint32_t compare;               // +0x00
  uint32_t wanted;                // +0x04
};

// Garden_CheckTagClassCount (48 bytes): the three location flags, the class, the count's three values and the compare.
struct pinatascriptCmdTagClassCount_s {
  pinatascriptOp_s op;
  uint32_t locations[3];                  // +0x08
  int32_t tagClass;                       // +0x14
  uint32_t values[3];                     // +0x18
  pinatascriptCmdCountCompare_s compare;  // +0x24
  uint8_t unknown_2C[4];                  // +0x2C
};

// Garden_CheckTagCount (56 bytes): the three location flags, the tag, the count's three values, an attribute flag, two
// kinds each picking one of two attribute flags, and the compare.
struct pinatascriptCmdTagCount_s {
  pinatascriptOp_s op;
  uint32_t locations[3];                  // +0x08
  int32_t tag;                            // +0x14
  uint32_t values[3];                     // +0x18
  uint32_t attributeA;                    // +0x24
  int32_t kindB;                          // +0x28
  int32_t kindC;                          // +0x2C
  pinatascriptCmdCountCompare_s compare;  // +0x30
};

// Garden_CheckTagGroupCount (56 bytes): the three location flags, the tag group, the count's three values and the
// compare.
struct pinatascriptCmdTagGroupCount_s {
  pinatascriptOp_s op;
  uint32_t locations[3];                  // +0x08
  uint8_t unknown_14[4];                  // +0x14
  pinatascriptCmdAid_s group;             // +0x18
  uint32_t values[3];                     // +0x20
  pinatascriptCmdCountCompare_s compare;  // +0x2C
  uint8_t unknown_34[4];                  // +0x34
};

// Player_CheckStatValue (24 bytes): the stat, the compare (0 equal, 1 more, 2 fewer), the value and whether the local
// player is asked rather than the current one.
struct pinatascriptCmdCheckStatValue_s {
  pinatascriptOp_s op;
  uint32_t stat;                  // +0x08
  uint32_t compare;               // +0x0C
  uint32_t value;                 // +0x10
  uint32_t useLocal;              // +0x14
};

// Player_GenerateRandomStatValue (24 bytes): the stat and the range of values.
struct pinatascriptCmdRandomStat_s {
  pinatascriptOp_s op;
  uint32_t stat;                  // +0x08
  uint32_t low;                   // +0x0C
  uint32_t high;                  // +0x10
  uint8_t unknown_14[4];          // +0x14
};

// Player_MaskStatValue (24 bytes): the stat, the value and the operation (0 and, 1 or, 2 set).
struct pinatascriptCmdMaskStat_s {
  pinatascriptOp_s op;
  uint32_t stat;                  // +0x08
  uint32_t value;                 // +0x0C
  uint32_t operation;             // +0x10
  uint8_t unknown_14[4];          // +0x14
};

// Player_ModifyStatValue (24 bytes): the stat, the operation (0 to 3) and whether the local player is told.
struct pinatascriptCmdModifyStat_s {
  pinatascriptOp_s op;
  uint32_t stat;                  // +0x08
  uint32_t operation;             // +0x0C
  uint32_t useLocal;              // +0x10
  uint8_t unknown_14[4];          // +0x14
};

// Time_CheckTime (32 bytes) and Time_ForceTime (24 bytes): a time of day, and for the check whether a day is given and
// the day.
struct pinatascriptCmdTime_s {
  pinatascriptOp_s op;
  int32_t hours;                  // +0x08
  int32_t minutes;                // +0x0C
  int32_t seconds;                // +0x10
  uint32_t useDay;                // +0x14 CheckTime only
  uint32_t day;                   // +0x18 CheckTime only
  uint8_t unknown_1C[4];          // +0x1C
};

// UI_PlayLocVideo (144 bytes): the localised video's asset (an aid string) and whether it may be skipped.
struct pinatascriptCmdPlayLocVideo_s {
  pinatascriptOp_s op;
  char aid[kCmdTextSize];         // +0x08
  uint32_t skippable;             // +0x88
  uint8_t unknown_8C[4];          // +0x8C
};

// UI_PlayVideo (136 bytes): the video's name.
struct pinatascriptCmdPlayVideo_s {
  pinatascriptOp_s op;
  char name[kCmdTextSize];        // +0x08
};

// UI_SetInterface (24 bytes): whether each of the three button menus shows, and whether the cursor's marker shows.
struct pinatascriptCmdSetInterface_s {
  pinatascriptOp_s op;
  uint32_t showMenu125;           // +0x08
  uint32_t showMenu136;           // +0x0C
  uint32_t showMarker;            // +0x10
  uint32_t showMenu126;           // +0x14
};

// UI_ShowCutsceneRemoteCamera (280 bytes): the cutscene, its cue and volume, and its caption (an aid string, read
// when it is an aid_ name).
struct pinatascriptCmdCutsceneCamera_s {
  pinatascriptOp_s op;
  pinatascriptCmdAid_s cutscene;  // +0x08
  char cue[kCmdTextSize];         // +0x10
  float volume;                   // +0x90
  char caption[kCmdTextSize];     // +0x94
  uint8_t unknown_114[4];         // +0x114
};

// UI_ShowPip (32 bytes): the speaker, whether the pip is kept open and may be cancelled while opening, and the pip.
struct pinatascriptCmdShowPip_s {
  pinatascriptOp_s op;
  uint32_t speaker;               // +0x08
  uint32_t keepOpen;              // +0x0C
  uint32_t cancelOpen;            // +0x10
  uint8_t unknown_14[4];          // +0x14
  pinatascriptCmdAid_s pip;       // +0x18
};

// Opcode 72 (32 bytes): a condition that never holds; its handler reads none of its six words.
struct pinatascriptCmdWords72_s {
  pinatascriptOp_s op;
  uint32_t words[6];              // +0x08
};

// pinatascriptCommand_s: one command of a pinata script, the record its opcode names, all of them starting with the
// header. A script asset's commands are a vector of these (pinatascriptAsset_s), so the next command is the next
// element (pinatascriptOpNext) and a handler reads its own record through CommandOf.
union pinatascriptCommand_s {
  pinatascriptOp_s op;
  pinatascriptCmdWord_s word;
  pinatascriptCmdFloat_s floatValue;
  pinatascriptCmdAidOnly_s aidOnly;
  pinatascriptCmdName_s name;
  pinatascriptCmdNameWords_s nameWords;
  pinatascriptCmdTriggerCharacter_s triggerCharacter;
  pinatascriptCmdAddPhrase_s addPhrase;
  pinatascriptCmdStrategy_s strategy;
  pinatascriptCmdTalkToPlayer_s talkToPlayer;
  pinatascriptCmdTargetInGroup_s targetInGroup;
  pinatascriptCmdPlayOneShot_s playOneShot;
  pinatascriptCmdAvatarPlace_s avatarPlace;
  pinatascriptCmdAvatarSetPosition_s avatarSetPosition;
  pinatascriptCmdCursorCheck_s cursorCheck;
  pinatascriptCmdCursorCheckTarget_s cursorCheckTarget;
  pinatascriptCmdCameraParams_s cameraParams;
  pinatascriptCmdCursorSetPosition_s cursorSetPosition;
  pinatascriptCmdCutscenePlay_s cutscenePlay;
  pinatascriptCmdSetAvatarFlagged_s setAvatarFlagged;
  pinatascriptCmdShowClosestPinataInfo_s showClosestPinataInfo;
  pinatascriptCmdIfEnd_s ifEnd;
  pinatascriptCmdWaitStart_s waitStart;
  pinatascriptCmdTagClassCount_s tagClassCount;
  pinatascriptCmdTagCount_s tagCount;
  pinatascriptCmdTagGroupCount_s tagGroupCount;
  pinatascriptCmdCheckStatValue_s checkStatValue;
  pinatascriptCmdRandomStat_s randomStat;
  pinatascriptCmdMaskStat_s maskStat;
  pinatascriptCmdModifyStat_s modifyStat;
  pinatascriptCmdTime_s time;
  pinatascriptCmdPlayLocVideo_s playLocVideo;
  pinatascriptCmdPlayVideo_s playVideo;
  pinatascriptCmdSetInterface_s setInterface;
  pinatascriptCmdCutsceneCamera_s cutsceneCamera;
  pinatascriptCmdShowPip_s showPip;
  pinatascriptCmdWords72_s words72;
};

// pinatascriptAsset_s: a pinata script asset (aid_scriptpinata_<name>), the data assetManOpen gives for one
// (docs/native_install.md 10.4, Scriptpinata). It is installed as content/scriptpinata/<name>.json by the installer's
// pinata script converter (install/converters/scriptpinata.cpp) and filled by the pinata script loader
// (assets/loaders/scriptpinata.cpp): the commands in order, each its opcode and its record's members by name,
// then an end command (opcode 0). The commands are the script's own: a handler may write into its command (the
// character line's answer), as the console's did.
struct pinatascriptAsset_s {
  std::vector<pinatascriptCommand_s> commands;
};

// A script asset's first command (its end command when it has none).
inline pinatascriptOp_s* pinatascriptAssetFirstCommand(pinatascriptAsset_s* asset) {
  return &asset->commands.front().op;
}

// A command's record from its header.
template <typename T>
T* CommandOf(pinatascriptOp_s* op) {
  return reinterpret_cast<T*>(op);
}

static_assert(sizeof(pinatascriptCmdWord_s) == 16 && sizeof(pinatascriptCmdFloat_s) == 16 && sizeof(pinatascriptCmdAidOnly_s) == 16 && sizeof(pinatascriptCmdName_s) == 40);
static_assert(sizeof(pinatascriptCmdNameWords_s) == 48 && sizeof(pinatascriptCmdTriggerCharacter_s) == 152 && sizeof(pinatascriptCmdAddPhrase_s) == 248);
static_assert(sizeof(pinatascriptCmdStrategy_s) == 104 && sizeof(pinatascriptCmdTalkToPlayer_s) == 248 && sizeof(pinatascriptCmdTargetInGroup_s) == 32);
static_assert(sizeof(pinatascriptCmdPlayOneShot_s) == 144 && sizeof(pinatascriptCmdAvatarPlace_s) == 80 && sizeof(pinatascriptCmdAvatarSetPosition_s) == 56);
static_assert(sizeof(pinatascriptCmdCursorCheck_s) == 40 && sizeof(pinatascriptCmdCursorCheckTarget_s) == 48 && sizeof(pinatascriptCmdCameraParams_s) == 40);
static_assert(sizeof(pinatascriptCmdCursorSetPosition_s) == 24 && sizeof(pinatascriptCmdCutscenePlay_s) == 152 && sizeof(pinatascriptCmdSetAvatarFlagged_s) == 48);
static_assert(sizeof(pinatascriptCmdShowClosestPinataInfo_s) == 40 && sizeof(pinatascriptCmdIfEnd_s) == 56 && sizeof(pinatascriptCmdWaitStart_s) == 16);
static_assert(sizeof(pinatascriptCmdTagClassCount_s) == 48 && sizeof(pinatascriptCmdTagCount_s) == 56 && sizeof(pinatascriptCmdTagGroupCount_s) == 56);
static_assert(sizeof(pinatascriptCmdCheckStatValue_s) == 24 && sizeof(pinatascriptCmdRandomStat_s) == 24 && sizeof(pinatascriptCmdMaskStat_s) == 24);
static_assert(sizeof(pinatascriptCmdModifyStat_s) == 24 && sizeof(pinatascriptCmdTime_s) == 32 && sizeof(pinatascriptCmdPlayLocVideo_s) == 144);
static_assert(sizeof(pinatascriptCmdPlayVideo_s) == 136 && sizeof(pinatascriptCmdSetInterface_s) == 24 && sizeof(pinatascriptCmdCutsceneCamera_s) == 280);
static_assert(sizeof(pinatascriptCmdShowPip_s) == 32 && sizeof(pinatascriptSearchFilter_s) == 12 && sizeof(pinatascriptCmdWords72_s) == 32);

}  // namespace detip::native::pinatascript
