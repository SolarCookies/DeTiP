// app_main_file_save, native: the save file type (stage 1 game/app/app_main/app_main_file/app_main_file_save.cpp): a
// file of a save package created, a header and a copy of the data written, and the unit's flush waited for.

#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::app {

using namespace support;

namespace {

// The open arguments of a save (GENERIC_WRITE | GENERIC_ALL, FILE_SHARE_WRITE).
constexpr uint32_t kSaveAccess = 0x50000000;
constexpr uint32_t kSaveShareMode = 2;

}  // namespace

// appMainFileSaveSubUnitTick(subUnit): one step of a save: create, write the header, write the data, wait for the unit's
// flush, wait to be closed. Returns the sub unit's mode. A failed save stays in error (nothing closes it here).
int32_t appMainFileSaveSubUnitTick(appMainFileSubUnit_s* subUnit) {
  if (subUnit->mode != kSubModeNull && subUnit->mode != kSubModeError) {
    fs::fsGameFileInstTick(subUnit->file);
  }
  switch (subUnit->mode) {
    case kSubModeNull:
      meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeOpeningFile);
      break;
    case kSubModeOpeningFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeProcessingHeader);
      }
      break;
    case kSubModeProcessingHeader:
      if (TakeFileResult(subUnit)) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeProcessingFile);
      }
      break;
    case kSubModeProcessingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeWaitingForFlush);
      }
      break;
    case kSubModeWaitingForFlush:
      if (subUnit->unit->mode != kUnitModeFlushingFolder) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeProcessingComplete);
      }
      break;
    case kSubModeProcessingComplete:
      if (subUnit->flagForClose != 0) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeClosingFile);
      }
      break;
    case kSubModeClosingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileSaveSubUnitSetMode(subUnit, kSubModeFinished);
      }
      break;
    default:
      break;
  }
  return subUnit->mode;
}
DETIP_NATIVE(sub_821C57C8, appMainFileSaveSubUnitTick);

// appMainFileSaveAddFile(unit, name, header, data, size, stampsContent): a new save sub unit of the unit for name with a
// copy of data (its allocation rounded up to whole sectors). Retail ignores header (the callers' third argument): the
// sub unit keeps its fresh one, given the size.
appMainFileSubUnit_s* appMainFileSaveAddFile(appMainFileUnit_s* unit, const char* name, uint32_t a, const void* data, uint32_t size, uint32_t flags) {
  appMainFileSubUnit_s* subUnit = nullptr;
  appMainFileSubUnitInit(unit, kFileTypeSave, &subUnit, static_cast<int32_t>(flags), 0);
  subUnit->header.size.Set(size);
  subUnit->header.offset.Set(size);
  const uint32_t allocated = RoundUpToSector(size);
  subUnit->sizeOfData = allocated;
  void* copy = gl::glMemAlloc(allocated);
  subUnit->data = copy;
  if (size != 0 && copy != data) {
    std::memcpy(copy, data, size);
  }
  fs::fsGameFileInstInit(&subUnit->file, &unit->content, name);
  return subUnit;
}
DETIP_NATIVE(sub_821C5900, appMainFileSaveAddFile);

// meAppMainFileSaveSubUnitSetMode(subUnit, mode): the sub unit to mode and what the mode starts started: the file created
// with room for the header and the data, the header written (its size and offset the data's), the data written, the
// unit asked to flush, the file closed. Native only: a file that is not whole in the end is an error, not a save.
void meAppMainFileSaveSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode) {
  if (subUnit->mode == mode) {
    return;
  }
  subUnit->mode = mode;
  switch (mode) {
    case kSubModeOpeningFile:
      fs::meFsGameInstOpenFile(subUnit->file, kSaveAccess, kSaveShareMode, kOpenAlways, kFileFlagOverlapped, subUnit->sizeOfData + kFileHeaderSize);
      break;
    case kSubModeProcessingHeader: {
      const uint32_t size = subUnit->sizeOfData;
      subUnit->header.size.Set(size);
      subUnit->header.offset.Set(size);
      FileWrite(subUnit->file, &subUnit->header, kFileHeaderSize, 0);
      break;
    }
    case kSubModeProcessingFile: {
      fs::fsGameFileInst_s* file = subUnit->file;
      const uint32_t size = subUnit->sizeOfData;
      const void* data = subUnit->data;
      FileWrite(file, data, size, kFileHeaderSize);
      break;
    }
    case kSubModeWaitingForFlush:
      subUnit->unit->requiresFlush = 1;
      break;
    case kSubModeProcessingComplete:
      if (!appMainFileSubUnitCompleteFile(subUnit)) {
        subUnit->mode = kSubModeError;
      }
      break;
    case kSubModeClosingFile:
      fs::fsGameFileInstCloseFile(subUnit->file);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_821C59D0, meAppMainFileSaveSubUnitSetMode);

}  // namespace detip::native::app
