#pragma once

// pad, native: the structures of stage 1 game/pad/pad_types.h: the XInput hardware layer, its rumble, the per frame
// button history, the pad info objects game code reads its input through, and the pad manager's stacks.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::pad {

// padHistoryPage_s: one frame of a controller.
struct padHistoryPage_s {
  uint32_t pressed;        // +0x00 buttons down this frame and up the last
  uint32_t released;       // +0x04 buttons up this frame and down the last
  uint32_t held;           // +0x08 buttons down this frame and the last
  uint32_t buttons;        // +0x0C buttons down this frame
  ml::mlVec2 sticks[2];    // +0x10 the main and the sub stick, each -1..1
  float analogues[2];      // +0x20 the left and right trigger, 0..1
};
static_assert(sizeof(padHistoryPage_s) == 0x28);

// padHistoryProperties_e
enum : uint32_t {
  kPropertiesChanged = 2,
  kPropertiesMainStickSet = 4,
  kPropertiesSubStickSet = 8,
  kPropertiesButtonsPressed = 16,
  kPropertiesButtonsReleased = 32,
  kPropertiesButtonsHeld = 64,
  kPropertiesButtons = 128,
  kPropertiesMainStickReleased = 256,
  kPropertiesSubStickReleased = 512,
  kPropertiesTriggersSet = 1024,
  kPropertiesTriggersReleased = 2048,
};

inline constexpr int kHistoryPages = 2;
inline constexpr int kHistoryButtons = 32;

// padHistory_s: the current and the previous frame of a controller, how many frames each button has been down, and how
// long the controller has been idle.
struct padHistory_s {
  int32_t currentPage;                      // +0x00 0 or 1
  padHistoryPage_s history[kHistoryPages];  // +0x04
  uint32_t held[kHistoryButtons];           // +0x54 frames each button has been down
  uint32_t properties;                      // +0xD4 padHistoryProperties_e of the current page
  float inactive;                           // +0xD8 seconds without input
};
static_assert(sizeof(padHistory_s) == 0xDC);

// padHardwareState_s: one controller port.
struct padHardwareState_s {
  uint32_t handle;        // +0x00 the user index
  padHistory_s history;   // +0x04
};
static_assert(sizeof(padHardwareState_s) == 0xE0);

inline constexpr int kHardwarePads = 4;

// padHardwareXTL_s: the XInput layer (0x82C4AC54 on the guest).
struct padHardwareXTL_s {
  uint32_t status;                              // +0x00 the bits of the controllers connected this frame
  uint32_t insertion;                           // +0x04
  uint32_t removal;                             // +0x08
  Ptr<padHardwareState_s> pads[kHardwarePads];  // +0x0C
};

// XINPUT_GAMEPAD and XINPUT_STATE.
struct XINPUT_GAMEPAD {
  uint16_t wButtons;      // +0x00
  uint8_t bLeftTrigger;   // +0x02
  uint8_t bRightTrigger;  // +0x03
  int16_t sThumbLX;       // +0x04
  int16_t sThumbLY;       // +0x06
  int16_t sThumbRX;       // +0x08
  int16_t sThumbRY;       // +0x0A
};
static_assert(sizeof(XINPUT_GAMEPAD) == 0xC);

struct XINPUT_STATE {
  uint32_t dwPacketNumber;  // +0x00
  XINPUT_GAMEPAD Gamepad;   // +0x04
};
static_assert(sizeof(XINPUT_STATE) == 0x10);

// XINPUT_VIBRATION: the motor speeds.
struct XINPUT_VIBRATION {
  uint16_t wLeftMotorSpeed;   // +0x00
  uint16_t wRightMotorSpeed;  // +0x02
};
static_assert(sizeof(XINPUT_VIBRATION) == 0x4);

inline constexpr int kRumbleMotors = 2;  // bass and treble

// dbPadRumble_Motor_s: how one motor rumbles over the effect. The beta PDB's names; the two nested structures have no
// name there (proposed here).
struct dbPadRumble_Motor_Osc_s {
  float min;    // +0x00
  float max;    // +0x04
  float rate;   // +0x08 degrees a second
  float phase;  // +0x0C
};
struct dbPadRumble_Motor_Prim_s {
  float innerRadius;  // +0x00 the distance band starts this far past the wave
  float outerRadius;  // +0x04 and ends this far past it; both 0 for no distance falloff
  float speed;        // +0x08 how fast the wave spreads, units a second
};
struct dbPadRumble_Motor_s {
  float timeLine[10];             // +0x00 spline keys of the power over the effect's time
  float inOutFade[10];            // +0x28 spline keys of the power over the distance band
  dbPadRumble_Motor_Osc_s osc;    // +0x50
  dbPadRumble_Motor_Prim_s prim;  // +0x60
};
static_assert(sizeof(dbPadRumble_Motor_s) == 0x6C);

// dbPadRumble_s: an fx rumble asset (aid_fxrumble_<name>), the native record the fxrumble loader
// (assets/loaders/fxrumble.cpp) fills from content/fxrumble/<name>.json by the beta PDB's names
// (docs/native_install.md 10.4).
struct dbPadRumble_s {
  float time;                                 // +0x00 the effect's length in seconds
  dbPadRumble_Motor_s motors[kRumbleMotors];  // +0x04
  int32_t localEffect;                        // +0xDC only for a local source
};
static_assert(sizeof(dbPadRumble_s) == 0xE0);

// meMotor_s: one motor of a playing effect.
struct meMotor_s {
  float power;         // +0x00 the timeline's power now
  float waveDistance;  // +0x04 how far the wave has spread
  float oscAngle;      // +0x08 radians
  float oscMod;        // +0x0C half the oscillation's range
  float oscBase;       // +0x10 its middle
};
static_assert(sizeof(meMotor_s) == 0x14);

// meRumbleUnit_s: a playing effect, a block of the rumble workspace's unit list.
struct meRumbleUnit_s {
  meMotor_s motors[kRumbleMotors];  // +0x00
  Ptr<const dbPadRumble_s> settings;  // +0x28 the open asset; null for a free unit
  float timePassed;                 // +0x2C
  ml::mlVec wp;                     // +0x30 where it plays
  float scale;                      // +0x3C 0..1
  uint32_t padToApplyRumbleTo;      // +0x40 a port, or 4 and over for all of them
};

// meController_s: what the effects add up to on one port.
struct meController_s {
  ml::mlVec wp;               // +0x00 the listener's position for distance falloff
  uint32_t active;            // +0x0C
  float power[2];             // +0x10 the loudest effect on each motor this frame
  float powerBass;            // +0x18 what the motors are given
  float powerTreble;          // +0x1C
  XINPUT_VIBRATION feedback;  // +0x20
};
static_assert(sizeof(meController_s) == 0x24);

// The rumble workspace (0x82C4E5A0 on the guest).
struct padHardwareRumbleWorkspace_s {
  uint32_t enabled;                           // +0x00
  Ptr<ds::dsList_s> units;                    // +0x04 meRumbleUnit_s, or null
  meController_s controllers[kHardwarePads];  // +0x08
  uint32_t pause;                             // +0x98
};

inline constexpr uint32_t kRumbleUnitsMax = 16;

// padInfoType_e
enum : uint32_t {
  kInfoTypeNull = 0,
  kInfoTypeGeneric = 1,
  kInfoTypeNetSync = 2,
  kInfoTypePlayer = 3,
  kInfoTypeReadAll = 4,
};

struct padInfo_s;

// A pad info's function table entries.
using padInfoFunc = void (*)(padInfo_s* info);
using padInfoGetFunc = uint32_t (*)(const padInfo_s* info);
using padInfoSetFunc = void (*)(padInfo_s* info, uint32_t value);
using padInfoWhoFunc = int32_t (*)(padInfo_s* info, uint32_t buttons);
using padInfoCallbackFunc = void (*)(padInfo_s* info, void* data);

// padInfo_s: a source of input game code reads through its function table, one of padInfoType_e. Infos chain through
// listNode.
struct padInfo_s {
  ds::dsLinkedListNode_s listNode;            // +0x000
  uint32_t type;                              // +0x008 padInfoType_e
  uint32_t properties;                        // +0x00C bit 0: in use
  uint32_t padType;                           // +0x010 padManagerPad_e, the manager stack it goes on
  padHistory_s history;                       // +0x014
  uint32_t player;                            // +0x0F0 the port, -1 for none
  uint32_t block;                             // +0x0F4 ports a read all info leaves out
  Fn<padInfoFunc> release;                    // +0x0F8
  Fn<padInfoFunc> reset;                      // +0x0FC
  Fn<padInfoFunc> update;                     // +0x100
  Fn<padInfoGetFunc> getPlayer;               // +0x104
  Fn<padInfoSetFunc> setPlayer;               // +0x108
  Fn<padInfoSetFunc> setBlock;                // +0x10C
  Fn<padInfoGetFunc> isControllerPresent;     // +0x110
  Fn<padInfoWhoFunc> whoReleasedButton;       // +0x114 the port, or -1
  Fn<padInfoWhoFunc> whoPressedButton;        // +0x118
  Fn<padInfoWhoFunc> whoHeldButton;           // +0x11C
  Fn<padInfoWhoFunc> whoHasThisButtonActive;  // +0x120
  Fn<padInfoCallbackFunc> updateCallback;     // +0x124 or null
  Ptr<void> updateCallbackPtr;                // +0x128
  uint32_t pendingStickSet;                   // +0x12C a player info's main stick is replaced once (name proposed)
  ml::mlVec2 pendingStick;                    // +0x130 (name proposed)
};

// padManagerUnit_s: one pushed info of a manager stack.
struct padManagerUnit_s {
  Ptr<padInfo_s> pad;        // +0x00
  char name[128];            // +0x04
  uint32_t active;           // +0x84 the top of the stack
  uint32_t lastTickUpdated;  // +0x88
};

// padManager_s: a stack of pushed infos; only the top one reads input (0x83DBCC90 on the guest, one per
// padManagerPad_e).
struct padManager_s {
  Ptr<ds::dsList_s> list;  // +0x00 padManagerUnit_s
  int32_t size;            // +0x04 units on the stack
  uint32_t lock;           // +0x08 the top info is reset rather than updated
  uint32_t endOfScene;     // +0x0C
};

inline constexpr int kManagerCount = 3;

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/pad/pad_types.h).
static_assert(sizeof(padHardwareXTL_s) == 0x1C && sizeof(meRumbleUnit_s) == 0x44 && sizeof(padHardwareRumbleWorkspace_s) == 0x9C);
static_assert(sizeof(padInfo_s) == 0x138 && sizeof(padManagerUnit_s) == 0x8C && sizeof(padManager_s) == 0x10);
#endif

}  // namespace detip::native::pad
