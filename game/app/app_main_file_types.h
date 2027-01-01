#pragma once

// app_main_file, native (stage 2): the structures of the save file system (stage 1
// game/app/app_main/app_main_file_types.h): the workspace, a file unit per content package and a sub unit per file in
// it, and the header every save file starts with. Names follow the beta PDB; fields whose meaning is not in the beta
// are marked proposed.
//
// Same field order as the guest, little endian, every guest address a Ptr and every callback an Fn, so in 32 bit
// pointer mode the sizes and offsets are the guest's (checked at the end). The file header is the exception: it is
// written to and read from the save files as it is, so it keeps the guest's bytes, numbers big endian.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_game/fs_game_types.h"

namespace detip::native::game {

struct gameNotifyNode_s;  // a registered notification callback (stage 1 game/game, gameNotifyInst_s)

}  // namespace detip::native::game

namespace detip::native::app {

// The modes of the workspace (appMainFileMode_e, as in the beta).
inline constexpr int32_t kFileModeNull = 10;
inline constexpr int32_t kFileModeInactive = 11;
inline constexpr int32_t kFileModeActive = 13;

// The modes of a file unit (appMainFileUnitMode_e). Retail adds Deleting before Finished, so the last two moved up.
inline constexpr int32_t kUnitModeNull = 20;
inline constexpr int32_t kUnitModeCheckingFolder = 21;
inline constexpr int32_t kUnitModeOpeningFolder = 22;
inline constexpr int32_t kUnitModeProcessingThumbnail = 23;
inline constexpr int32_t kUnitModeProcessingFiles = 24;
inline constexpr int32_t kUnitModeFlushingFolder = 25;
inline constexpr int32_t kUnitModeClosingFolder = 26;
inline constexpr int32_t kUnitModeDeleting = 27;  // proposed: the content delete runs
inline constexpr int32_t kUnitModeFinished = 28;
inline constexpr int32_t kUnitModeError = 29;

// The modes of a sub unit (appMainFileSubUnitMode_e). Retail adds two before ProcessingComplete; the save types use
// 36 to wait for their unit's flush (proposed WaitingForFlush), 37 is the container's choice of its next unit.
inline constexpr int32_t kSubModeNull = 30;
inline constexpr int32_t kSubModeOpeningFile = 31;
inline constexpr int32_t kSubModeProcessingHeader = 32;
inline constexpr int32_t kSubModeProcessingHeader2 = 33;
inline constexpr int32_t kSubModeProcessingFile = 34;
inline constexpr int32_t kSubModeCheckToSeeIfComplete = 35;
inline constexpr int32_t kSubModeWaitingForFlush = 36;    // proposed
inline constexpr int32_t kSubModeContainerNextUnit = 37;  // proposed
inline constexpr int32_t kSubModeProcessingComplete = 38;
inline constexpr int32_t kSubModeClosingFile = 39;
inline constexpr int32_t kSubModeFinished = 40;
inline constexpr int32_t kSubModeError = 41;

// The sub unit types (appMainFileType_e), the index into the function table.
inline constexpr uint32_t kFileTypeLoad = 0;
inline constexpr uint32_t kFileTypeSave = 1;
inline constexpr uint32_t kFileTypeVerifyAndSave = 2;
inline constexpr uint32_t kFileTypeVerifyAndSaveContainer = 3;
inline constexpr uint32_t kFileTypeCount = 4;

// The bytes a file header takes on disk: the data starts this far into the file (the beta's header was 0x1C).
inline constexpr uint32_t kFileHeaderSize = 0x200;

// A 32 bit number as a save file holds it: big endian, whatever the host.
struct appMainFileWord_s {
  uint8_t bytes[4];

  uint32_t Get() const {
    return (static_cast<uint32_t>(bytes[0]) << 24) | (static_cast<uint32_t>(bytes[1]) << 16) | (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
  }

  void Set(uint32_t value) {
    bytes[0] = static_cast<uint8_t>(value >> 24);
    bytes[1] = static_cast<uint8_t>(value >> 16);
    bytes[2] = static_cast<uint8_t>(value >> 8);
    bytes[3] = static_cast<uint8_t>(value);
  }
};

// appMainFileHeader_s: what starts every save file, 0x200 bytes in retail (appMainFileSetupHeader writes it; the load
// and verify ticks read it back), as the file holds it.
struct appMainFileHeader_s {
  char buildInfo[0x80];               // +0x000 "Build ... <BR>", the build that wrote the file
  char validation[0x30];              // +0x080 "Welcome to the world of tomorrow!\n"
  appMainFileWord_s size;             // +0x0B0 bytes of data after the header
  appMainFileWord_s offset;           // +0x0B4 proposed: bytes of it already written (the container's append offset)
  uint8_t nonce[8];                   // +0x0B8 liveNetworkNonce_s, random per header
  appMainFileWord_s creationTime[2];  // +0x0C0 FILETIME to the minute, its low word then its high word
  appMainFileWord_s version;          // +0x0C8 0xB1FE
  uint8_t unknown_0CC[0x134];         // +0x0CC
};

static_assert(sizeof(appMainFileHeader_s) == kFileHeaderSize && offsetof(appMainFileHeader_s, size) == 0xB0 && offsetof(appMainFileHeader_s, version) == 0xC8);

inline constexpr uint32_t kFileHeaderVersion = 45566;

struct appMainFileUnit_s;

// What a unit calls when it is released, with the data it was given (proposed: the beta has no such field).
using appMainFileUnitReleaseFunc = void (*)(appMainFileUnit_s* unit, void* data);

// appMainFileUnit_s: one content package being worked on, 0x414 bytes in retail (the allocation of
// appMainFileUnitInit; the beta's was 0x33C). The guest's content instance is 0x3AC bytes; the native fs names its
// first 0x394, and the two times past them are kept here, in place.
struct appMainFileUnit_s {
  ds::dsLinkedListNode_s node;                    // +0x000 in the workspace's sentinel list
  fs::fsGameContentInst_s content;                // +0x008
  platform::FileTime_s contentCreationTime;       // +0x39C the content's +0x394; proposed: taken from a stamping header
  uint8_t unknown_3A4[8];                         // +0x3A4
  platform::FileTime_s contentModifiedTime;       // +0x3AC the content's +0x3A4; proposed, likewise
  uint32_t creationFlags;                         // +0x3B4 0 for a unit that deletes its package
  int32_t mode;                                   // +0x3B8 appMainFileUnitMode_e
  ds::dsLinkedListNode_s fileSentinel;            // +0x3BC the sub units
  int32_t flagForClose;                           // +0x3C4
  uint32_t cacheSize;                             // +0x3C8
  uint32_t maxFileSize;                           // +0x3CC
  int32_t deviceRemoved;                          // +0x3D0 proposed: set by meStorageDevicesChanged before the release
  uint32_t counter;                               // +0x3D4 users of the unit
  platform::AsyncResult_s overlapped;             // +0x3D8 internalLow first
  int32_t lastError;                              // +0x3F4
  int32_t hadError;                               // +0x3F8
  int32_t requiresFlush;                          // +0x3FC
  Ptr<void> saveThumbnailContentData;             // +0x400
  uint32_t saveThumbnailContentDataSize;          // +0x404
  int32_t stamped;                                // +0x408 proposed: a stamping sub unit set the content's times
  Fn<appMainFileUnitReleaseFunc> releaseCallback; // +0x40C proposed
  Ptr<void> releaseCallbackData;                  // +0x410
};

// appMainFileSubUnit_s: one file of a unit being read or written, 0x454 bytes in retail (the allocation of
// appMainFileSubUnitInit; the beta's was 0x78).
struct appMainFileSubUnit_s {
  ds::dsLinkedListNode_s node;                      // +0x000 in the unit's fileSentinel list
  Ptr<appMainFileUnit_s> unit;                      // +0x008
  int32_t mode;                                     // +0x00C appMainFileSubUnitMode_e
  uint32_t type;                                    // +0x010 appMainFileType_e
  Ptr<fs::fsGameFileInst_s> file;                   // +0x014
  Ptr<void> data;                                   // +0x018
  appMainFileHeader_s header;                       // +0x01C
  appMainFileHeader_s header2;                      // +0x21C the header read back from the file
  uint32_t sizeOfData;                              // +0x41C rounded up to 0x200 bytes
  Ptr<ds::dsMemoryContainer_s> container;           // +0x420
  Ptr<ds::dsMemoryContainerUnit_s> containerUnit;   // +0x424 the container's unit being written
  int32_t append;                                   // +0x428
  int32_t headerOnly;                               // +0x42C
  int32_t flagForClose;                             // +0x430
  uint8_t unknown_434[4];                           // +0x434
  int32_t ownsData;                                 // +0x438 proposed: data is the sub unit's own allocation
  int32_t lastError;                                // +0x43C
  int32_t hadError;                                 // +0x440
  int32_t stampsContent;                            // +0x444 proposed: gives its header's time to the unit's content
  uint32_t fileOffset;                              // +0x448 proposed: where the next write goes
  Ptr<uint8_t> writeCursor;                         // +0x44C proposed: the data still to write
  uint32_t bytesWritten;                            // +0x450 proposed
};

// appMainFileReservedDevice_s: a storage device the game holds on to (as in the beta). The same as
// scene_pinata_saving_pending.h's.
struct appMainFileReservedDevice_s {
  uint32_t deviceId;
  int32_t set;
};

inline constexpr int kReservedDeviceCount = 8;  // retail: 8, the beta had 4

// appMainFileWorkspace_s: the save file system's state (the guest's at 0x82BF6130).
struct appMainFileWorkspace_s {
  int32_t enableSaving;                                               // +0x00 1 from the start (the guest's .data)
  int32_t initialised;                                                // +0x04
  int32_t mode;                                                       // +0x08 appMainFileMode_e
  ds::dsLinkedListNode_s sentinel;                                    // +0x0C the file units
  int32_t lastError;                                                  // +0x14
  Ptr<game::gameNotifyNode_s> notifyStorageChange;                    // +0x18
  appMainFileReservedDevice_s reservedDevices[kReservedDeviceCount];  // +0x1C
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/app/app_main/app_main_file_types.h).
static_assert(offsetof(appMainFileUnit_s, contentCreationTime) == 0x39C && offsetof(appMainFileUnit_s, creationFlags) == 0x3B4 && offsetof(appMainFileUnit_s, overlapped) == 0x3D8);
static_assert(offsetof(appMainFileUnit_s, releaseCallback) == 0x40C && sizeof(appMainFileUnit_s) == 0x414);
static_assert(offsetof(appMainFileSubUnit_s, header) == 0x1C && offsetof(appMainFileSubUnit_s, sizeOfData) == 0x41C && offsetof(appMainFileSubUnit_s, flagForClose) == 0x430);
static_assert(offsetof(appMainFileSubUnit_s, fileOffset) == 0x448 && sizeof(appMainFileSubUnit_s) == 0x454);
static_assert(sizeof(appMainFileReservedDevice_s) == 0x8 && sizeof(appMainFileWorkspace_s) == 0x5C);
#endif

}  // namespace detip::native::app
