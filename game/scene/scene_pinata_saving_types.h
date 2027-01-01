#pragma once

// scene, native: the pinata game's saving (scene_pinata_saving.cpp): its workspace with three save units, each with two
// save slots, and the auto save settings. Names are proposed where the beta PDB has none (it has no saving types);
// offsets are the retail ones stage 1 and the other modules that reach into the workspace use, checked in 32 bit
// pointer mode.
//
// A unit is one save content: 0 the garden, 1 the profile, 2 the just for fun garden (support's save slots, in the
// same order). Its slots take turns: the one in use is being written while the next one is given data. A slot holds
// either data of its own (the profile's, from the slot's builder) or the save memory the save and load manager wrote
// a garden save into, and passes those bytes to the save file layer as they are, so the save's format is the
// manager's and the builder's.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/fs/fs_pending.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appMainFileUnit_s;            // a save content package being worked on (stage 1 game/app/app_main)
struct appMainFileSubUnit_s;         // one file of a unit being read or written
struct appMainFileReservedDevice_s;  // a storage device the game holds on to

}  // namespace detip::native::app

namespace detip::native::fs {

struct fsGameEnumInst_s;  // an enumerator of the content on a device (game/fs)

}  // namespace detip::native::fs

namespace detip::native::scene {

// A save slot's modes (meScenePiantaSavingSetCurrentUnitMode): idle, its file opened (read or written), done, and a
// short wait after the device was full.
inline constexpr int32_t kSavingSlotIdle = 0;
inline constexpr int32_t kSavingSlotOpen = 1;
inline constexpr int32_t kSavingSlotDone = 2;
inline constexpr int32_t kSavingSlotWait = 3;

// scenePinataSavingSlot_s: one save slot of a unit (24 bytes).
struct scenePinataSavingSlot_s {
  int32_t mode;                               // +0x00 kSavingSlot*
  int32_t waiting;                            // +0x04 raised when it starts its wait
  float wait;                                 // +0x08 seconds left of the wait
  Ptr<void> data;                             // +0x0C data of its own (glMemAlloc), written as one file
  uint32_t dataSize;                          // +0x10
  Ptr<ds::dsMemoryContainer_s> saveMemory;    // +0x14 the save and load manager's save memory, written from its units
};

// The save units of the workspace and the slots of a unit.
inline constexpr int kSavingUnits = 3;
inline constexpr int kSavingSlots = 2;
inline constexpr uint32_t kSavingUnitGarden = 0;
inline constexpr uint32_t kSavingUnitProfile = 1;
inline constexpr uint32_t kSavingUnitJustForFun = 2;

// The bytes of a save's file header (appMainFileHeader_s) a unit keeps a copy of.
inline constexpr uint32_t kSavingHeaderSize = 512;

// scenePinataSavingUnit_s: one save unit (968 bytes): its content, the file header its saves start with, its file unit
// and the file being written, and what the auto save asked for.
struct scenePinataSavingUnit_s {
  uint32_t index;                                       // +0x000 kSavingUnit*, the support save slot it uses
  scenePinataSavingSlot_s slots[kSavingSlots];          // +0x004
  int32_t nextSlotIndex;                                // +0x034 which slot nextSlot is
  Ptr<scenePinataSavingSlot_s> slot;                    // +0x038 the slot being run
  Ptr<scenePinataSavingSlot_s> nextSlot;                // +0x03C the slot the next save goes to
  uint8_t unknown_040[28];                              // +0x040
  Ptr<fs::fsGameEnumInst_s> enumeration;                // +0x05C released when a slot is done
  uint8_t unknown_060[12];                              // +0x060
  Ptr<void> buffer;                                     // +0x06C freed when a slot is done
  int32_t hasContent;                                   // +0x070 content and header are set
  platform::ContentData_s content;                      // +0x074 the save content (XCONTENT_DATA)
  uint8_t header[kSavingHeaderSize];                    // +0x1A8 appMainFileHeader_s, the bytes as given
  Ptr<app::appMainFileUnit_s> fileUnit;                 // +0x3A8 the content's package, made by scenePinataSavingAutoSaveSet
  Ptr<app::appMainFileSubUnit_s> subUnit;               // +0x3AC the file the slot is writing
  int32_t saveBlocked;                                  // +0x3B0 a save may not be made (the save and load manager tests it)
  int32_t autoSave;                                     // +0x3B4 an auto save is asked for
  uint32_t autoSaveFlags;                               // +0x3B8 its flags (bit 0 from the timer)
  uint32_t autoSaveForce;                               // +0x3BC passed on as supportPinataSaveGameAutoSaveToDefaultSpot's force
  uint32_t fileFlags;                                   // +0x3C0 the support save slot's file flags
  Ptr<app::appMainFileReservedDevice_s> reservedDevice; // +0x3C4 the drive the auto save holds on to
};

// The timers of the workspace, by index of scenePinataSavingWorkspace_s::timers, and its six flags.
inline constexpr int kSavingTimers = 5;
inline constexpr int kSavingTimerAutoSaveA = 0;   // marks autoSaveADone when it runs out
inline constexpr int kSavingTimerAutoSaveB = 1;   // marks autoSaveBDone when it runs out
inline constexpr int kSavingTimerNearDelay = 2;   // the wait before the cursor near test (meScenePinataSavingCheckCursorIdle)
inline constexpr int kSavingTimerStillDelay = 3;  // the wait before the cursor still test (meScenePinataSavingCursorIdle)
inline constexpr int kSavingTimerAutoSave = 4;    // the wait before an auto save

// The start of the saving: the content files' thumbnails opened, then waited for, then running.
inline constexpr uint32_t kSavingStateOpenFiles = 0;
inline constexpr uint32_t kSavingStateWaitFiles = 1;
inline constexpr uint32_t kSavingStateRunning = 2;

// scenePinataSavingWorkspace_s: the saving (the guest's 0x83DBEDA0, 2996 bytes).
struct scenePinataSavingWorkspace_s {
  int32_t ready;                       // +0x000 set once scenePinataSavingInit ran
  int32_t profileRequest;              // +0x004 a profile save is asked for
  int32_t saveBusy;                    // +0x008 other modules hold the save off while it is set
  int32_t unknown_00C;                 // +0x00C cleared by the init
  int32_t gardenRequest;               // +0x010 a garden save to memory is asked for
  uint32_t state;                      // +0x014 kSavingState*
  float timers[kSavingTimers];         // +0x018 kSavingTimer*, from the settings
  float nearTime;                      // +0x02C the time the cursor has to stay near its spot
  float stillTime;                     // +0x030 the time the cursor has to keep still
  ml::mlVec stillPosition;             // +0x034 where the cursor was last seen by the still test
  int32_t autoSaveADone;               // +0x040
  int32_t autoSaveBDone;               // +0x044
  int32_t nearStarted;                 // +0x048 nearTime was set from the settings
  int32_t stillStarted;                // +0x04C stillTime was set from the settings
  int32_t forceAutoSaveA;              // +0x050 an auto save now, whatever else
  int32_t forceAutoSaveB;              // +0x054 likewise
  scenePinataSavingUnit_s units[kSavingUnits];  // +0x058
  int32_t savingIcon;                  // +0xBB0 the saving scene's ui handle, -1 for none
};

// scenePinataSavingSettings_s: the auto save's settings (the guest's constant 0x82BA6D30, 56 bytes).
struct scenePinataSavingSettings_s {
  float slotWait;                      // +0x00 a slot's wait after the device was full
  float timers[kSavingTimers];         // +0x04 what the workspace's timers start from
  uint8_t unknown_18[16];              // +0x18
  uint32_t unknown_28;                 // +0x28
  float nearDistanceSq;                // +0x2C how far (squared) the cursor may wander from its spot
  float nearTime;                      // +0x30 the time it has to stay near it
  float stillTime;                     // +0x34 the time it has to keep still
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(scenePinataSavingSlot_s) == 24 && offsetof(scenePinataSavingSlot_s, data) == 12 && offsetof(scenePinataSavingSlot_s, saveMemory) == 20);
static_assert(sizeof(scenePinataSavingUnit_s) == 968 && offsetof(scenePinataSavingUnit_s, nextSlotIndex) == 52 && offsetof(scenePinataSavingUnit_s, nextSlot) == 60);
static_assert(offsetof(scenePinataSavingUnit_s, enumeration) == 92 && offsetof(scenePinataSavingUnit_s, buffer) == 108 && offsetof(scenePinataSavingUnit_s, content) == 116);
static_assert(offsetof(scenePinataSavingUnit_s, header) == 424 && offsetof(scenePinataSavingUnit_s, fileUnit) == 936 && offsetof(scenePinataSavingUnit_s, saveBlocked) == 944);
static_assert(offsetof(scenePinataSavingUnit_s, autoSaveForce) == 956 && offsetof(scenePinataSavingUnit_s, reservedDevice) == 964);
static_assert(offsetof(scenePinataSavingWorkspace_s, timers) == 24 && offsetof(scenePinataSavingWorkspace_s, stillPosition) == 52 && offsetof(scenePinataSavingWorkspace_s, autoSaveADone) == 64);
static_assert(offsetof(scenePinataSavingWorkspace_s, units) == 88 && offsetof(scenePinataSavingWorkspace_s, savingIcon) == 2992 && sizeof(scenePinataSavingWorkspace_s) == 2996);
#endif
static_assert(sizeof(platform::ContentData_s) == 308);
static_assert(sizeof(scenePinataSavingSettings_s) == 56 && offsetof(scenePinataSavingSettings_s, nearDistanceSq) == 44 && offsetof(scenePinataSavingSettings_s, stillTime) == 52);

}  // namespace detip::native::scene
