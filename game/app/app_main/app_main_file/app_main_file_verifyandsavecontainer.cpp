// app_main_file_verifyandsavecontainer, native: the verify and save container file type (stage 1
// game/app/app_main/app_main_file/app_main_file_verifyandsavecontainer.cpp): a verify and save whose data is the units
// of a memory container, written one unit (rounded up to whole sectors) at a time.

#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"
#include "game/fs/fs.h"

namespace detip::native::app {

using namespace support;

namespace {

// The open arguments of a verify and save (GENERIC_READ | GENERIC_WRITE | GENERIC_ALL, FILE_SHARE_READ, overlapped and
// no buffering).
constexpr uint32_t kVerifyAccess = 0xD0000000;
constexpr uint32_t kVerifyShareMode = 1;
constexpr uint32_t kVerifyFlags = 0x60000000;

// The bytes in use of a container unit.
uint32_t UnitBytes(const ds::dsMemoryContainerUnit_s* unit) {
  return static_cast<uint32_t>(unit->top.get() - unit->base.get());
}

// The first unit of a container, null without one.
ds::dsMemoryContainerUnit_s* FirstUnit(ds::dsMemoryContainer_s* container) {
  return container != nullptr ? &container->firstUnit : nullptr;
}

}  // namespace

// appMainFileVerifyAndSaveContainerSubUnitTick(subUnit): one step of a container save: open, read back the header of a
// file that has one and compare it with ours, write our header, then write unit after unit of the container until none
// is left, wait to be closed. A header of another save fails it. Returns the sub unit's mode.
int32_t appMainFileVerifyAndSaveContainerSubUnitTick(appMainFileSubUnit_s* subUnit) {
  if (subUnit->mode != kSubModeNull && subUnit->mode != kSubModeError) {
    fs::fsGameFileInstTick(subUnit->file);
  }
  switch (subUnit->mode) {
    case kSubModeNull:
      meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeOpeningFile);
      break;
    case kSubModeOpeningFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, static_cast<int32_t>(subUnit->file->size) > 0 ? kSubModeProcessingHeader : kSubModeProcessingHeader2);
      }
      break;
    case kSubModeProcessingHeader:
      if (!TakeFileResult(subUnit)) {
        break;
      }
      if (appMainFileHeaderAreEqual(&subUnit->header, &subUnit->header2, 1) != 0) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeProcessingHeader2);
      } else {
        subUnit->lastError = static_cast<int32_t>(kErrorHeadersDiffer);
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeError);
      }
      break;
    case kSubModeProcessingHeader2:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeProcessingFile);
      }
      break;
    case kSubModeProcessingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeCheckToSeeIfComplete);
      }
      break;
    case kSubModeCheckToSeeIfComplete:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeContainerNextUnit);
      }
      break;
    case kSubModeContainerNextUnit:
      meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, meAppMainFileVerifyAndSaveContainerUpdateDataToWrite(subUnit) != 0 ? kSubModeProcessingFile : kSubModeProcessingComplete);
      break;
    case kSubModeProcessingComplete:
    case kSubModeError:
      if (subUnit->flagForClose != 0) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeClosingFile);
      }
      break;
    case kSubModeClosingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeFinished);
      }
      break;
    default:
      break;
  }
  return subUnit->mode;
}
DETIP_NATIVE(sub_821C6060, appMainFileVerifyAndSaveContainerSubUnitTick);

// appMainFileVerifyAndSaveContainerOpenFile(unit, name, header, container, append, stampsContent): a new container save
// sub unit of the unit for name, its header copied from header when given, writing container. Retail ignores append
// (the sub unit's stays 0).
appMainFileSubUnit_s* appMainFileVerifyAndSaveContainerOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, ds::dsMemoryContainer_s* container, uint32_t unused, uint32_t flags) {
  appMainFileSubUnit_s* subUnit = nullptr;
  appMainFileSubUnitInit(unit, kFileTypeVerifyAndSaveContainer, &subUnit, static_cast<int32_t>(flags), 0);
  if (header != nullptr && header != &subUnit->header) {
    std::memcpy(&subUnit->header, header, kFileHeaderSize);
  }
  subUnit->container = container;
  subUnit->append = 0;
  fs::fsGameFileInstInit(&subUnit->file, &unit->content, name);
  return subUnit;
}
DETIP_NATIVE(sub_821C6248, appMainFileVerifyAndSaveContainerOpenFile);

// meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, mode): the sub unit to mode and what the mode starts
// started. Leaving the header read takes an appending file's offset from our header; leaving the header write picks the
// first unit to write. Then: the file opened with room for the container, the old header read into header2, our header
// written (its size the container's rounded data plus the offset), the current unit written at the offset, the file
// closed. A start that fails at once puts the sub unit in error, by going through all of it again. Native only: a file
// that is not whole in the end is an error too.
void meAppMainFileVerifyAndSaveContainerSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode) {
  if (subUnit->mode == mode) {
    return;
  }
  for (;;) {
    if (subUnit->mode == kSubModeProcessingHeader) {
      if (subUnit->append != 0) {
        subUnit->fileOffset = subUnit->header.size.Get();
      }
    } else if (subUnit->mode == kSubModeProcessingHeader2) {
      meAppMainFileVerifyAndSaveContainerUpdateDataToWrite(subUnit);
    }
    subUnit->mode = mode;
    bool failed = false;
    switch (mode) {
      case kSubModeOpeningFile: {
        // dsMemoryContainerGetSize, inlined: the bytes in use of every unit of the container.
        uint32_t size = 0;
        for (ds::dsMemoryContainerUnit_s* unit = FirstUnit(subUnit->container); unit != nullptr; unit = ds::UnitOfNode(unit->node.nextPtr)) {
          size += UnitBytes(unit);
        }
        failed = fs::meFsGameInstOpenFile(subUnit->file, kVerifyAccess, kVerifyShareMode, kOpenAlways, kVerifyFlags, size) == 0;
        break;
      }
      case kSubModeProcessingHeader:
        failed = !FileRead(subUnit->file, &subUnit->header2, kFileHeaderSize, 0);
        break;
      case kSubModeProcessingHeader2:
      case kSubModeCheckToSeeIfComplete: {
        const uint32_t offset = subUnit->fileOffset;
        const uint32_t size = meAppMainFileVerifyAndSaveContainerGetDataSize(subUnit);
        subUnit->header.offset.Set(offset);
        subUnit->header.size.Set(size + offset);
        failed = !FileWrite(subUnit->file, &subUnit->header, kFileHeaderSize, 0);
        break;
      }
      case kSubModeProcessingFile:
        // The original passes a trailing 1 (overlapped), which an offset other than -1 is to the native write.
        if (fs::meFsGameInstWriteFile(subUnit->file, subUnit->data, subUnit->sizeOfData, static_cast<int32_t>(subUnit->fileOffset + kFileHeaderSize)) == 0) {
          meAppMainFileVerifyAndSaveContainerSubUnitSetMode(subUnit, kSubModeError);
        }
        subUnit->fileOffset += subUnit->sizeOfData;
        break;
      case kSubModeProcessingComplete:
        failed = !appMainFileSubUnitCompleteFile(subUnit);
        break;
      case kSubModeClosingFile:
        failed = fs::fsGameFileInstCloseFile(subUnit->file) == 0;
        break;
      default:
        break;
    }
    if (!failed || subUnit->mode == kSubModeError) {
      return;
    }
    mode = kSubModeError;
  }
}
DETIP_NATIVE(sub_821C62E0, meAppMainFileVerifyAndSaveContainerSubUnitSetMode);

// meAppMainFileVerifyAndSaveContainerUpdateDataToWrite(subUnit): the next unit of the container to write (the first one
// at the start) becomes the data, its size rounded up to whole sectors. Nonzero while there was one.
int32_t meAppMainFileVerifyAndSaveContainerUpdateDataToWrite(appMainFileSubUnit_s* subUnit) {
  ds::dsMemoryContainerUnit_s* current = subUnit->containerUnit;
  ds::dsMemoryContainerUnit_s* next = current != nullptr ? ds::UnitOfNode(current->node.nextPtr) : FirstUnit(subUnit->container);
  subUnit->containerUnit = next;
  if (next == nullptr) {
    return 0;
  }
  const uint32_t size = UnitBytes(next);
  subUnit->data = next->base.get();
  subUnit->sizeOfData = size;
  subUnit->sizeOfData = RoundUpToSector(size);
  return 1;
}
DETIP_NATIVE(sub_821C6540, meAppMainFileVerifyAndSaveContainerUpdateDataToWrite);

// meAppMainFileVerifyAndSaveContainerGetDataSize(subUnit) (name proposed; retail only, placed by its neighbours): the
// bytes the container's units take when each is rounded up to whole sectors, as they are written.
uint32_t meAppMainFileVerifyAndSaveContainerGetDataSize(const appMainFileSubUnit_s* subUnit) {
  uint32_t size = 0;
  for (const ds::dsMemoryContainerUnit_s* unit = FirstUnit(subUnit->container); unit != nullptr; unit = ds::UnitOfNode(unit->node.nextPtr)) {
    size += RoundUpToSector(UnitBytes(unit));
  }
  return size;
}
DETIP_NATIVE(sub_821C65D0, meAppMainFileVerifyAndSaveContainerGetDataSize);

}  // namespace detip::native::app
