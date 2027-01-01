#pragma once

// entity_scenecontrol_pinata_garden, native: the pinata garden scene controller's instance (232 bytes on the guest, as
// its getSize and serialiser give it), its parameters (464 bytes), the payloads of the messages it answers and the
// data of the live message that starts a competition. Names follow stage 1's comments where the beta has none.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsgsInboxHandler_s;  // a handler registered with the live messages' inbox (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::entity::scenecontrol {

// The garden controller's modes (+0xA0), as its tick steps them.
inline constexpr int32_t kGardenModeStart = 0;          // the garden marked for saving, then 10
inline constexpr int32_t kGardenModeStartLive = 1;      // the live controller started, then 2
inline constexpr int32_t kGardenModeLive = 2;           // a live game runs until it is to end
inline constexpr int32_t kGardenModeSave = 3;           // the profile saved once it is safe
inline constexpr int32_t kGardenModeLeaveAlert = 4;     // the save alert shown, then 9
inline constexpr int32_t kGardenModePanicAlert = 5;     // the panic alert shown, then 7
inline constexpr int32_t kGardenModeLeftPanic = 7;
inline constexpr int32_t kGardenModeEnding = 8;         // the save alert once nothing blocks it
inline constexpr int32_t kGardenModeLeft = 9;
inline constexpr int32_t kGardenModeStarted = 10;       // then 1

// entitySceneControlPinataGardenInst_s: the garden controller.
struct entitySceneControlPinataGardenInst_s {
  scene::sceneControlObjInst_s base;
  int32_t mode;                                        // +0xA0 kGardenMode*
  int32_t modeReason;                                  // +0xA4 the panic or leave reason (messages 669 and 670)
  uint8_t unknown_A8[8];                               // +0xA8
  uint32_t modeValue;                                  // +0xB0 set by message 670
  uint8_t unknown_B4[4];                               // +0xB4
  Ptr<ds::dsBitArray_s> gardenPlayerStats;             // +0xB8 a bit per garden object, given to the player
  uint32_t alert;                                      // +0xBC the alert shown in modes 4 and 5, -1 for none
  uint32_t dayCount;                                   // +0xC0 the passings of hour 0.99
  int32_t endGame;                                     // +0xC4 the live game is to end
  int32_t panicking;                                   // +0xC8 set by meEntitySceneControlPinataGardenPanicButton
  uint32_t sessionErrorKind;                           // +0xCC from message 338; a set one keeps later errors quiet
  int32_t runningSent;                                 // +0xD0 the ui was told the garden runs (message 340)
  int32_t competitionPending;                          // +0xD4 a competition waits to start
  uint32_t competitionHost;                            // +0xD8 this box hosts it
  uint32_t liveHandler;                                // +0xDC the inbox handle of the garden's live messages (0 for none)
  float saveTimer;                                     // +0xE0 counts down to the ui's garden timer, -1 when off
  uint8_t unknown_E4[4];                               // +0xE4
};

// The characters of a script's asset name in the garden controller's parameters.
inline constexpr uint32_t kGardenScriptNameSize = 128;

// entitySceneControlPinataGardenParams_s: the garden controller's parameters, the scene controller's and two scripts'
// asset names no code reads (the beta PDB's names).
struct entitySceneControlPinataGardenParams_s {
  scene::sceneControlObjParams_s base;
  char startOfTheGameScript[kGardenScriptNameSize];  // +0xD0
  char emptyGardenScript[kGardenScriptNameSize];     // +0x150
};

// The payloads of the messages the garden answers (objMsg_e numbers in the comments).

// 131: a live session error.
struct entityScenePinataGardenMsgLiveError_s {
  obj::objMsg_s header;
  uint32_t error;       // +4 the HRESULT
  uint32_t handled;     // +8 set once the garden panicked for it
  uint32_t signedOut;   // +12 the error was a sign out
  uint8_t kind;         // +16 1 already handled; another nonzero kind is quiet while the garden's error kind is set
  uint8_t player;       // +17 whose shop list is cleared
  uint8_t unknown_12[2];
};

// 134: a session's state changed (its state at +4 of the record it points at).
struct entityScenePinataGardenSessionState_s {
  uint32_t unknown_00;
  uint32_t state;
};
struct entityScenePinataGardenMsgSessionState_s {
  obj::objMsg_s header;
  Ptr<const entityScenePinataGardenSessionState_s> session;
};

// 135: a user signed out.
struct entityScenePinataGardenMsgSignedOut_s {
  obj::objMsg_s header;
  uint8_t host;          // +4 1 when it was the host's user
  uint8_t unknown_05[3];
  uint32_t handled;      // +8
  uint32_t shown;        // +12
};

// 136 and 137: a byte flag (136 online, 137 the garden is to be returned to).
struct entityScenePinataGardenMsgFlag_s {
  obj::objMsg_s header;
  uint8_t flag;
  uint8_t unknown_05[3];
};

// 139: a user joined; 245 and 338 carry a value and a flag the same way.
struct entityScenePinataGardenMsgValue_s {
  obj::objMsg_s header;
  uint32_t value;        // +4
  uint32_t flag;         // +8
};

// 160: an avatar removed.
struct entityScenePinataGardenMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// 246: the controllers changed: the pads lost, the users who left and whether it was answered.
struct entityScenePinataGardenMsgControllers_s {
  obj::objMsg_s header;
  uint32_t lostMask;     // +4
  uint32_t leftMask;     // +8
  uint32_t handled;      // +12
};

// 669: the garden's mode reason asked for (its address answered).
struct entityScenePinataGardenMsgGetReason_s {
  obj::objMsg_s header;
  Ptr<int32_t> reason;
};

// The data of live message 428, a competition to start (unpacked from the message; 88 bytes): who hosts it, the
// session's 64 bit id and the competition's, a word, 60 bytes of details and whether it is a join.
struct entityScenePinataGardenCompetitionData_s {
  uint32_t host;            // +0
  uint32_t sessionId[2];    // +4 high word first
  uint32_t secondId[2];     // +12 high word first
  uint32_t extra;           // +20
  uint8_t details[60];      // +24
  uint32_t joinFlag;        // +84
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataGardenInst_s) == 232 && offsetof(entitySceneControlPinataGardenInst_s, gardenPlayerStats) == 0xB8);
static_assert(offsetof(entitySceneControlPinataGardenInst_s, panicking) == 0xC8 && offsetof(entitySceneControlPinataGardenInst_s, liveHandler) == 0xDC && offsetof(entitySceneControlPinataGardenInst_s, saveTimer) == 0xE0);
static_assert(sizeof(entitySceneControlPinataGardenParams_s) == 464);
static_assert(sizeof(entityScenePinataGardenMsgLiveError_s) == 20 && offsetof(entityScenePinataGardenMsgLiveError_s, kind) == 16);
static_assert(sizeof(entityScenePinataGardenMsgControllers_s) == 16 && sizeof(entityScenePinataGardenMsgAvatar_s) == 8);
#endif
static_assert(sizeof(entityScenePinataGardenCompetitionData_s) == 88 && offsetof(entityScenePinataGardenCompetitionData_s, details) == 24 && offsetof(entityScenePinataGardenCompetitionData_s, joinFlag) == 84);

}  // namespace detip::native::entity::scenecontrol
