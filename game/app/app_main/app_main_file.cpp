// app_main_file, native: the save file system (stage 1 game/app/app_main/app_main_file.cpp): file units, one per content
// package (a save folder), each with the sub units that read or write its files, ticked every frame until they
// finish; and the reaction to a storage device going.

#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_core_types.h"
#include "platform/platform_log.h"

namespace detip::native::app {

using namespace support;

namespace {

// The debug hooks the file system runs inline, and the ids debugHookCall gets when it becomes active or inactive.
constexpr uint32_t kHookFileInit = 37;
constexpr uint32_t kHookFileTick = 40;
constexpr uint32_t kHookDeviceRemoved = 42;
constexpr uint32_t kHookCallActive = 38;
constexpr uint32_t kHookCallInactive = 39;

// The storage change notification appMainFileInit registers for, in the system listener.
constexpr uint32_t kNotifySystem = 0;
constexpr uint32_t kNotifyStorageDevicesChanged = 11;

// The results fsGameContentInstTick reports when the package is gone.
constexpr uint32_t kErrorContentGone = 0x80141201;
constexpr uint32_t kErrorContentGone2 = 0x8014120B;

// What the device state answers for a device that was removed (ERROR_DEVICE_NOT_CONNECTED).
constexpr uint32_t kDeviceNotConnected = 1167;

// The most ticks a program that ends gives the files being written: a garden takes about fifty.
constexpr uint32_t kMostFinishTicks = 2000;

// appMainFileSetupHeader's text: the build line and its parts, and the validation string.
constexpr uint32_t kBuildInfoSize = 256;
constexpr const char* kBuildInfoFormat = "Build %s.%04d%s%s, type %s at %s by %s on %s<BR>";  // 0x821130E8
constexpr const char* kBuildDate = "04.07.2008";                                           // 0x821130B4
constexpr uint32_t kBuildNumber = 3156;
constexpr const char* kEmptyString = "";                                                   // 0x820A0E08
constexpr const char* kBuildRegion = "RO";                                                 // 0x821130DC
constexpr const char* kBuildType = "Release";                                              // 0x821130E0
constexpr const char* kBuildTime = "04.05.24";                                             // 0x821130C0
constexpr const char* kBuildUser = "njones";                                               // 0x821130CC
constexpr const char* kBuildMachine = "njonesx";                                           // 0x821130D4
constexpr const char* kValidation = "Welcome to the world of tomorrow!\n";                 // 0x82113360

// What each sub unit type ticks with and whether its unit has to flush (MeFuncTable, 0x8210A638).
struct FileFuncTable {
  int32_t (*tick)(appMainFileSubUnit_s* subUnit);
  int32_t requiresFlush;
};

constexpr FileFuncTable kFuncTable[kFileTypeCount] = {
    {appMainFileLoadSubUnitTick, 0},
    {appMainFileSaveSubUnitTick, 1},
    {appMainFileVerifyAndSaveSubUnitTick, 1},
    {appMainFileVerifyAndSaveContainerSubUnitTick, 1},
};

// A header's time as a host file time.
platform::FileTime_s HeaderTime(const appMainFileHeader_s& header) {
  platform::FileTime_s time;
  time.lowDateTime = header.creationTime[0].Get();
  time.highDateTime = header.creationTime[1].Get();
  return time;
}

// The workspace becomes active (debugHookCall 38) unless it is.
void SetActive(appMainFileWorkspace_s* workspace) {
  if (workspace->mode != kFileModeActive) {
    workspace->mode = kFileModeActive;
    debug::debugHookCall(kHookCallActive, nullptr);
  }
}

// The workspace becomes inactive, after debugHookCall 39 when it was active.
void SetInactive(appMainFileWorkspace_s* workspace) {
  if (workspace->mode == kFileModeActive) {
    debug::debugHookCall(kHookCallInactive, nullptr);
  }
  workspace->mode = kFileModeInactive;
}

// A new file unit for the package of driveName and data, at the end of the workspace's list, its content initialised
// (fsGameContentInstInitByData with initFlag). The two unit inits share all of it.
appMainFileUnit_s* NewUnit(uint32_t user, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t maxFileSize, uint32_t initFlag) {
  appMainFileUnit_s* unit = static_cast<appMainFileUnit_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(appMainFileUnit_s))));
  unit->counter = 1;
  unit->flagForClose = 0;
  unit->mode = kUnitModeNull;
  unit->creationFlags = creationFlags;
  unit->lastError = 0;
  unit->hadError = 0;
  unit->requiresFlush = 0;
  unit->deviceRemoved = 0;
  unit->cacheSize = 0;
  unit->maxFileSize = maxFileSize;
  unit->stamped = 0;
  unit->fileSentinel.prevPtr = nullptr;
  unit->fileSentinel.nextPtr = nullptr;
  gl::glMemClear1(&unit->overlapped, 0, static_cast<uint32_t>(sizeof(unit->overlapped)));
  unit->releaseCallback = nullptr;
  unit->releaseCallbackData = nullptr;
  unit->node.prevPtr = nullptr;
  unit->node.nextPtr = nullptr;
  AddToTail(&appMainFileGetWorkspace()->sentinel, &unit->node);
  fs::fsGameContentInstInitByData(&unit->content, user, driveName, data, initFlag);
  return unit;
}

}  // namespace

// appMainFileInit(): the workspace reset (no units, no reserved devices), the init debug hook, and the storage change
// notification registered.
void appMainFileInit() {
  appMainFileWorkspace_s* workspace = appMainFileGetWorkspace();
  workspace->initialised = 1;
  workspace->mode = kFileModeNull;
  workspace->lastError = 0;
  workspace->sentinel.prevPtr = nullptr;
  workspace->sentinel.nextPtr = nullptr;
  for (appMainFileReservedDevice_s& device : workspace->reservedDevices) {
    device.deviceId = 0;
    device.set = 0;
  }
  CallDebugHook(kHookFileInit, nullptr);
  game::gameNotifyCallbackInit(&workspace->notifyStorageChange, kNotifySystem, kNotifyStorageDevicesChanged, meStorageDevicesChanged, nullptr);
}
DETIP_NATIVE(sub_821C6630, appMainFileInit);

// appMainFileTick(noDebugInfo): while active, ticks the first unit that is still busy, releasing it when it finishes and
// moving on to the next; the rest wait their turn. Without units left the workspace becomes inactive. Then the tick
// debug hook. noDebugInfo is unused.
void appMainFileTick(int32_t noDebugInfo) {
  appMainFileWorkspace_s* workspace = appMainFileGetWorkspace();
  if (workspace->mode == kFileModeActive) {
    int32_t busy = 0;
    ds::dsLinkedListNode_s* node = workspace->sentinel.nextPtr;
    while (node != nullptr) {
      appMainFileUnit_s* unit = FileUnitOfNode(node);
      ds::dsLinkedListNode_s* next = unit->node.nextPtr;
      if (busy == 0 && meAppMainFileUnitTick(unit) == kUnitModeFinished) {
        appMainFileUnitRelease(unit);
      } else if (unit->creationFlags != 0) {
        busy += ListLength(&unit->fileSentinel);
      } else {
        busy += 1;
      }
      node = next;
    }
    if (workspace->sentinel.nextPtr == nullptr && workspace->mode != kFileModeInactive) {
      SetInactive(workspace);
    }
  }
  CallDebugHook(kHookFileTick, nullptr);
}
DETIP_NATIVE(sub_821C6710, appMainFileTick);

// appMainFileUnitInit(userIndex, driveName, data, creationFlags, cacheSize, maxFileSize, saveThumbnailContentData,
// saveThumbnailContentDataSize): the unit of the package for the signed in user (userIndex is unused), one more user
// counted when it exists already, else a new one, given a copy of the thumbnail. The workspace becomes active. Retail
// ignores cacheSize (the unit's stays 0).
appMainFileUnit_s* appMainFileUnitInit(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t cacheSize, uint32_t maxFileSize, const void* saveThumbnailContentData, uint32_t saveThumbnailContentDataSize) {
  const uint32_t user = ui::uiSystemGetSignedInUser();
  appMainFileUnit_s* existing = meAppMainFileUnitAlreadyExists(user, driveName, data);
  if (existing != nullptr) {
    ++existing->counter;
    return existing;
  }
  appMainFileUnit_s* unit = NewUnit(user, driveName, data, creationFlags, maxFileSize, 1);
  if (saveThumbnailContentData != nullptr && saveThumbnailContentDataSize != 0) {
    unit->saveThumbnailContentDataSize = saveThumbnailContentDataSize;
    void* copy = gl::glMemAlloc(saveThumbnailContentDataSize);
    const uint32_t size = unit->saveThumbnailContentDataSize;
    unit->saveThumbnailContentData = copy;
    if (size != 0 && copy != saveThumbnailContentData) {
      std::memcpy(copy, saveThumbnailContentData, size);
    }
  } else {
    unit->saveThumbnailContentData = nullptr;
    unit->saveThumbnailContentDataSize = 0;
  }
  SetActive(appMainFileGetWorkspace());
  return unit;
}
DETIP_NATIVE(sub_821C6830, appMainFileUnitInit);

// appMainFileUnitInitDelete(userIndex, driveName, content) (name proposed; retail only, PhotosSlideshow uses it): a new
// unit with no creation flags, which deletes the package once it checked the device, or null when the package has a
// unit already. userIndex is unused, as in appMainFileUnitInit.
appMainFileUnit_s* appMainFileUnitInitDelete(int32_t userIndex, const char* driveName, const platform::ContentData_s* content) {
  const uint32_t user = ui::uiSystemGetSignedInUser();
  if (meAppMainFileUnitAlreadyExists(user, driveName, content) != nullptr) {
    return nullptr;
  }
  appMainFileUnit_s* unit = NewUnit(user, driveName, content, 0, 0, 0);
  unit->saveThumbnailContentData = nullptr;
  unit->saveThumbnailContentDataSize = 0;
  SetActive(appMainFileGetWorkspace());
  return unit;
}
DETIP_NATIVE(sub_821C69D8, appMainFileUnitInitDelete);

// appMainFileUnitRelease(unit): the unit out of the workspace's list, its sub units released, its folder closed when
// open, its thumbnail freed, its release callback run, and the unit freed.
void appMainFileUnitRelease(appMainFileUnit_s* unit) {
  Unlink(&unit->node);
  while (unit->fileSentinel.nextPtr != nullptr) {
    appMainFileSubUnitRelease(FileSubUnitOfNode(unit->fileSentinel.nextPtr));
  }
  if (unit->content.isOpen != 0) {
    fs::meFsGameContentInstCloseFolder(&unit->content, 0);
  }
  unit->content.initialised = 0;
  if (unit->saveThumbnailContentData) {
    gl::glMemFree(unit->saveThumbnailContentData);
    unit->saveThumbnailContentData = nullptr;
    unit->saveThumbnailContentDataSize = 0;
  }
  if (unit->releaseCallback) {
    unit->releaseCallback(unit, unit->releaseCallbackData);
    unit->releaseCallback = nullptr;
    unit->releaseCallbackData = nullptr;
  }
  gl::glMemFree(unit);
}
DETIP_NATIVE(sub_821C6B10, appMainFileUnitRelease);

// appMainFileSubUnitInit(unit, type, subUnitPtr, stampsContent, keepCallerData): a new sub unit of type at the end of
// the unit's files, in *subUnitPtr, with a fresh header and a cleared header2. A stamping sub unit gives its header's
// time to the unit's content at once; one with keepCallerData writes the caller's data instead of a copy. The unit has
// to flush when the type says so.
void appMainFileSubUnitInit(appMainFileUnit_s* unit, uint32_t type, appMainFileSubUnit_s** subUnitPtr, int32_t stampsContent, int32_t keepCallerData) {
  appMainFileSubUnit_s* subUnit = static_cast<appMainFileSubUnit_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(appMainFileSubUnit_s))));
  *subUnitPtr = subUnit;
  subUnit->unit = unit;
  subUnit->type = type;
  subUnit->mode = kSubModeNull;
  subUnit->data = nullptr;
  subUnit->flagForClose = 0;
  subUnit->lastError = 0;
  subUnit->hadError = 0;
  subUnit->sizeOfData = 0;
  subUnit->append = 0;
  subUnit->container = nullptr;
  subUnit->containerUnit = nullptr;
  subUnit->fileOffset = 0;
  subUnit->writeCursor = nullptr;
  subUnit->bytesWritten = 0;
  subUnit->ownsData = keepCallerData == 0 ? 1 : 0;
  subUnit->stampsContent = stampsContent;
  appMainFileSetupHeader(&subUnit->header);
  gl::glMemClear1(&(*subUnitPtr)->header2, 0, kFileHeaderSize);
  subUnit = *subUnitPtr;
  if (subUnit->stampsContent != 0) {
    // The original copies the header's 8 byte time into the content's two times, byte by byte or with XMemCpy.
    appMainFileUnit_s* owner = subUnit->unit;
    const platform::FileTime_s time = HeaderTime(subUnit->header);
    owner->stamped = 1;
    owner->contentCreationTime = time;
    owner->contentModifiedTime = time;
  }
  appMainFileSubUnit_s* added = *subUnitPtr;
  added->node.prevPtr = nullptr;
  added->node.nextPtr = nullptr;
  AddToTail(&unit->fileSentinel, &added->node);
  unit->requiresFlush |= kFuncTable[type].requiresFlush;
}
DETIP_NATIVE(sub_821C6BE8, appMainFileSubUnitInit);

// appMainFileSubUnitRelease(subUnit): the sub unit out of its unit's files, its own data freed (a container's is not its
// own), its unit's stamp cleared when it stamped, its file closed and freed, and the sub unit freed.
void appMainFileSubUnitRelease(appMainFileSubUnit_s* subUnit) {
  Unlink(&subUnit->node);
  if (subUnit->container) {
    subUnit->container = nullptr;
  } else if (subUnit->data && subUnit->ownsData != 0) {
    gl::glMemFree(subUnit->data);
    subUnit->data = nullptr;
  }
  if (subUnit->stampsContent != 0) {
    subUnit->unit->stamped = 0;
  }
  fs::fsGameFileInst_s* file = subUnit->file;
  fs::fsGameFileInstCloseFile(file);
  gl::glMemFree(file);
  gl::glMemFree(subUnit);
}
DETIP_NATIVE(sub_821C6DB8, appMainFileSubUnitRelease);

// appMainFileSubUnitCompleteFile(subUnit): native only: the file of a sub unit that wrote all it had: whole when its last
// header counts every byte of the data as written, as a load asks, and they are all there. It then takes the place of
// the old one once closed; else the old one stays, and the sub unit has its error.
bool appMainFileSubUnitCompleteFile(appMainFileSubUnit_s* subUnit) {
  const uint32_t size = subUnit->header.size.Get();
  if (size == subUnit->header.offset.Get() && fs::fsGameFileInstComplete(subUnit->file, kFileHeaderSize + size) != 0) {
    return true;
  }
  subUnit->lastError = static_cast<int32_t>(kErrorBadSize);
  platform::LogError("saves: {} is not whole: {} of its {} bytes are written", subUnit->file->path, subUnit->header.offset.Get(), size);
  return false;
}

// appMainFileFinishSaves(): native only: the files that are being written written to their end, for a program that is
// about to end. A save the game has not begun with is not one of them.
void appMainFileFinishSaves() {
  const auto isWriting = [] {
    for (ds::dsLinkedListNode_s* unitNode = appMainFileGetWorkspace()->sentinel.nextPtr; unitNode != nullptr; unitNode = unitNode->nextPtr) {
      const appMainFileUnit_s* unit = FileUnitOfNode(unitNode);
      for (ds::dsLinkedListNode_s* node = unit->fileSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
        const appMainFileSubUnit_s* subUnit = FileSubUnitOfNode(node);
        if (subUnit->type != kFileTypeLoad && unit->mode != kUnitModeError && subUnit->mode != kSubModeError && subUnit->mode != kSubModeProcessingComplete) {
          return true;
        }
      }
    }
    return false;
  };
  for (uint32_t ticks = 0; ticks < kMostFinishTicks && isWriting(); ++ticks) {
    appMainFileTick(0);
  }
}

// appMainFileSetupHeader(header): the build line, the validation string, a new nonce, no size, the current time to the
// minute and the header version. The beta's took a size; retail sets it to 0.
void appMainFileSetupHeader(appMainFileHeader_s* header) {
  char* buildInfo = appMainGetStatics()->buildInfoText;
  libcmt::sprintf_s(buildInfo, kBuildInfoSize, kBuildInfoFormat, kBuildDate, kBuildNumber, kEmptyString, kBuildRegion, kBuildType, kBuildTime, kBuildUser, kBuildMachine);
  libcmt::strncpy_s(header->buildInfo, 128, buildInfo, 127);
  libcmt::strncpy_s(header->validation, 48, kValidation, 47);
  xnet::XNetRandom(header->nonce, 8);
  header->size.Set(0);
  header->offset.Set(0);
  platform::SystemTime_s systemTime;
  platform::SystemTimeGet(&systemTime);
  systemTime.milliseconds = 0;
  systemTime.second = 0;
  platform::FileTime_s fileTime;
  platform::SystemTimeToFileTime(&systemTime, &fileTime);
  header->creationTime[0].Set(fileTime.lowDateTime);
  header->creationTime[1].Set(fileTime.highDateTime);
  header->version.Set(kFileHeaderVersion);
}
DETIP_NATIVE(sub_821C6E90, appMainFileSetupHeader);

// appMainFileHeaderAreEqual(firstHeader, secondHeader, ignoreSize): nonzero when both carry the same validation string
// and nonce. Retail ignores ignoreSize and compares the times without using the result.
int32_t appMainFileHeaderAreEqual(const appMainFileHeader_s* firstHeader, const appMainFileHeader_s* secondHeader, int32_t ignoreSize) {
  if (gl::glStringCompare(firstHeader->validation, secondHeader->validation) != 0) {
    return 0;
  }
  const platform::FileTime_s firstTime = HeaderTime(*firstHeader);
  const platform::FileTime_s secondTime = HeaderTime(*secondHeader);
  platform::FileTimeCompare(&firstTime, &secondTime);
  return live::liveNetworkNonceAreEqual(firstHeader->nonce, secondHeader->nonce);
}
DETIP_NATIVE(sub_821C6F78, appMainFileHeaderAreEqual);

// meAppMainFileUnitTick(unit): one step of the unit: check the device, open (or delete) the folder, store the
// thumbnail, tick the sub units until none is left, flush, close. A package that went away puts it in error. Returns
// the unit's mode. With sub units still running a unit that has to flush starts flushing (as the code reads). The
// original calls fsGameContentInstTick with only the content, its result and wait arguments the caller's leftover
// registers; natively they are none and 0 (no wait).
int32_t meAppMainFileUnitTick(appMainFileUnit_s* unit) {
  if (unit->mode != kUnitModeNull && unit->mode != kUnitModeError) {
    const uint32_t error = fs::fsGameContentInstTick(&unit->content, nullptr, 0);
    unit->lastError = static_cast<int32_t>(error);
    if (error == kErrorContentGone || error == kErrorContentGone2) {
      meAppMainUnitSetMode(unit, kUnitModeError);
    }
  }
  switch (unit->mode) {
    case kUnitModeNull:
      meAppMainUnitSetMode(unit, kUnitModeCheckingFolder);
      break;
    case kUnitModeCheckingFolder: {
      if (unit->overlapped.internalLow == kErrorIoPending) {
        break;
      }
      uint32_t result = 0;
      const int32_t error = static_cast<int32_t>(platform::AsyncGetResult(&unit->overlapped, &result, 1));
      unit->lastError = error;
      if (error != 0) {
        meAppMainUnitSetMode(unit, kUnitModeError);
      } else if (unit->creationFlags != 0) {
        meAppMainUnitSetMode(unit, kUnitModeOpeningFolder);
      } else {
        meAppMainUnitSetMode(unit, kUnitModeDeleting);
      }
      break;
    }
    case kUnitModeOpeningFolder:
      if (unit->content.pending != 0) {
        break;
      }
      unit->lastError = static_cast<int32_t>(unit->content.lastResult);
      meAppMainUnitSetMode(unit, unit->saveThumbnailContentData ? kUnitModeProcessingThumbnail : kUnitModeProcessingFiles);
      break;
    case kUnitModeProcessingThumbnail:
    case kUnitModeFlushingFolder:
      if (unit->content.pending != 0) {
        break;
      }
      unit->lastError = static_cast<int32_t>(unit->content.lastResult);
      meAppMainUnitSetMode(unit, kUnitModeProcessingFiles);
      break;
    case kUnitModeProcessingFiles: {
      ds::dsLinkedListNode_s* node = unit->fileSentinel.nextPtr;
      while (node != nullptr) {
        appMainFileSubUnit_s* subUnit = FileSubUnitOfNode(node);
        ds::dsLinkedListNode_s* next = subUnit->node.nextPtr;
        if (kFuncTable[subUnit->type].tick(subUnit) == kSubModeFinished) {
          appMainFileSubUnitRelease(subUnit);
        }
        node = next;
      }
      if (ListLength(&unit->fileSentinel) == 0 && unit->flagForClose != 0) {
        meAppMainUnitSetMode(unit, kUnitModeClosingFolder);
      } else if (unit->requiresFlush != 0) {
        meAppMainUnitSetMode(unit, kUnitModeFlushingFolder);
      }
      break;
    }
    case kUnitModeClosingFolder:
      if (unit->content.pending != 0) {
        break;
      }
      unit->lastError = static_cast<int32_t>(unit->content.lastResult);
      meAppMainUnitSetMode(unit, kUnitModeFinished);
      break;
    case kUnitModeDeleting:
      if (unit->content.pending != 0) {
        break;
      }
      unit->lastError = static_cast<int32_t>(unit->content.lastResult);
      if (unit->flagForClose != 0) {
        meAppMainUnitSetMode(unit, kUnitModeClosingFolder);
      }
      break;
    case kUnitModeError:
      if (unit->flagForClose != 0) {
        meAppMainUnitSetMode(unit, kUnitModeFinished);
      }
      break;
    default:
      break;
  }
  return unit->mode;
}
DETIP_NATIVE(sub_821C6FE0, meAppMainFileUnitTick);

// meAppMainUnitSetMode(unit, mode): the unit to mode, its overlapped cleared, and what the mode starts started. A start
// that fails at once leaves the content's error in the unit and the unit in error (whose start sets hadError). The
// original passes a trailing 1 (overlapped) to the folder calls, which the native fs versions always are.
void meAppMainUnitSetMode(appMainFileUnit_s* unit, int32_t mode) {
  if (unit->mode == mode) {
    return;
  }
  fs::fsGameContentInst_s* content = &unit->content;
  for (;;) {
    unit->mode = mode;
    gl::glMemClear1(&unit->overlapped, 0, static_cast<uint32_t>(sizeof(unit->overlapped)));
    bool failed = false;
    switch (unit->mode) {
      case kUnitModeCheckingFolder:
        unit->lastError = static_cast<int32_t>(platform::SaveDeviceGetState(content->contentData.deviceId, &unit->overlapped));
        return;
      case kUnitModeOpeningFolder:
        failed = fs::meFsGameContentManageFolder(content, unit->creationFlags, unit->cacheSize, unit->maxFileSize) == 0;
        break;
      case kUnitModeProcessingThumbnail:
        failed = fs::meFsGameContentSetThumbnail(content, unit->saveThumbnailContentData, unit->saveThumbnailContentDataSize) == 0;
        break;
      case kUnitModeFlushingFolder:
        unit->requiresFlush = 0;
        failed = fs::meFsGameContentInstFlushFolder(content) == 0;
        break;
      case kUnitModeClosingFolder:
        if (unit->creationFlags == 0) {
          content->isOpen = 0;
          return;
        }
        failed = fs::meFsGameContentInstCloseFolder(content, 1) == 0;
        break;
      case kUnitModeDeleting: {
        // XamContentDelete, with the content's own overlapped (its event closed first).
        const platform::Handle event = content->overlapped.event;
        if (event != 0) {
          platform::HandleClose(event);
        }
        gl::glMemClear1(&content->overlapped, 0, static_cast<uint32_t>(sizeof(content->overlapped)));
        const uint32_t result = platform::SaveContentDelete(content->userIndex, &content->contentData, &content->overlapped);
        content->lastResult = result;
        if (result == 0 || result == kErrorIoPending) {
          if (result != 0) {
            content->pending = 1;
          }
          content->isOpen = 1;
          return;
        }
        failed = true;
        break;
      }
      case kUnitModeError:
        unit->hadError = 1;
        return;
      default:
        return;
    }
    if (!failed) {
      return;
    }
    unit->lastError = static_cast<int32_t>(content->lastResult);
    if (unit->mode == kUnitModeError) {
      return;
    }
    mode = kUnitModeError;
  }
}
DETIP_NATIVE(sub_821C72C8, meAppMainUnitSetMode);

// meAppMainFileUnitAlreadyExists(userIndex, driveName, data): the unit of the same package (user, device, content type
// and drive) that is not about to close, or null.
appMainFileUnit_s* meAppMainFileUnitAlreadyExists(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data) {
  fs::fsGameContentInst_s wanted;
  fs::fsGameContentInstInitByData(&wanted, userIndex, driveName, data, 0);
  for (ds::dsLinkedListNode_s* node = appMainFileGetWorkspace()->sentinel.nextPtr; node != nullptr; node = FileUnitOfNode(node)->node.nextPtr) {
    const appMainFileUnit_s* unit = FileUnitOfNode(node);
    if (wanted.userIndex != unit->content.userIndex || wanted.contentData.deviceId != unit->content.contentData.deviceId || wanted.contentData.contentType != unit->content.contentData.contentType) {
      continue;
    }
    if (gl::glStringCompare(wanted.rootName, unit->content.rootName) != 0) {
      continue;
    }
    if (unit->flagForClose == 0) {
      return FileUnitOfNode(node);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821C7488, meAppMainFileUnitAlreadyExists);

// meStorageDevicesChanged(notification): every unit whose device went is released with its sub units (after the device
// removed debug hook), the workspace becomes inactive without units, and every scene controller hears whether a device
// the game used (a unit's or a reserved one) went.
void meStorageDevicesChanged(const game::gameNotifyData_s* notification) {
  appMainFileWorkspace_s* workspace = appMainFileGetWorkspace();
  uint32_t removed = 0;
  ds::dsLinkedListNode_s* node = workspace->sentinel.nextPtr;
  while (node != nullptr) {
    appMainFileUnit_s* unit = FileUnitOfNode(node);
    ds::dsLinkedListNode_s* next = unit->node.nextPtr;
    if (platform::SaveDeviceGetState(unit->content.contentData.deviceId, nullptr) == kDeviceNotConnected) {
      removed |= 1;
      unit->deviceRemoved = 1;
      CallDebugHook(kHookDeviceRemoved, unit);
      ds::dsLinkedListNode_s* file = unit->fileSentinel.nextPtr;
      while (file != nullptr) {
        ds::dsLinkedListNode_s* nextFile = FileSubUnitOfNode(file)->node.nextPtr;
        appMainFileSubUnitRelease(FileSubUnitOfNode(file));
        file = nextFile;
      }
      unit->counter = 0;
      appMainFileUnitRelease(unit);
    }
    node = next;
  }
  if (ListLength(&workspace->sentinel) == 0 && workspace->mode != kFileModeInactive) {
    SetInactive(workspace);
  }
  for (const appMainFileReservedDevice_s& device : workspace->reservedDevices) {
    if (device.set != 0 && platform::SaveDeviceGetState(device.deviceId, nullptr) == kDeviceNotConnected) {
      removed |= 1;
    }
  }
  appMainStorageDevicesChangedMsg_s msg;
  obj::objMsgInit(&msg.header, kMsgStorageDevicesChanged);
  msg.removed = removed;
  msg.handled = 0;
  appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_821C7540, meStorageDevicesChanged);

}  // namespace detip::native::app
