// app_main_file_load, native: the load file type (stage 1 game/app/app_main/app_main_file/app_main_file_load.cpp): a
// file of a save package opened, its header read and checked, then its data read into a new allocation.

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"

namespace detip::native::app {

using namespace support;

namespace {

// The validation string the loaded header has to carry, compared ignoring case for at most 48 characters.
constexpr const char* kValidation = "Welcome to the world of tomorrow!\n";  // 0x82113360
constexpr uint32_t kValidationLength = 48;

// The open arguments of a load (GENERIC_READ | GENERIC_ALL, FILE_SHARE_READ).
constexpr uint32_t kLoadAccess = 0x90000000;
constexpr uint32_t kLoadShareMode = 1;

// The inlined case insensitive compare of the header's validation string (bit 0x20 of each character ignored): 0 when
// they match, else kErrorBadValidation. The compare ends at the first terminator both share, so it reads no further
// into the validation string than its own.
uint32_t CheckValidation(const char* text) {
  for (uint32_t i = 0; i < kValidationLength; ++i) {
    const uint32_t a = static_cast<uint8_t>(text[i]) & ~0x20u;
    const uint32_t b = static_cast<uint8_t>(kValidation[i]) & ~0x20u;
    if (a != b) {
      return kErrorBadValidation;
    }
    if (a == 0) {
      return 0;
    }
  }
  return 0;
}

}  // namespace

// appMainFileLoadSubUnitTick(subUnit): one step of a load: open, read the header, check its validation string and its
// size, read the data, wait to be closed. A header with a size off by other than 0 or a sector from what was written
// fails the load. Returns the sub unit's mode.
int32_t appMainFileLoadSubUnitTick(appMainFileSubUnit_s* subUnit) {
  if (subUnit->mode != kSubModeNull && subUnit->mode != kSubModeError) {
    fs::fsGameFileInstTick(subUnit->file);
  }
  switch (subUnit->mode) {
    case kSubModeNull:
      meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeOpeningFile);
      break;
    case kSubModeOpeningFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeProcessingHeader);
      }
      break;
    case kSubModeProcessingHeader: {
      if (!TakeFileResult(subUnit)) {
        break;
      }
      const uint32_t result = CheckValidation(subUnit->header.validation);
      subUnit->lastError = static_cast<int32_t>(result);
      if (static_cast<int32_t>(obj::objNetSyncCanSync(result)) < 0) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeError);
        break;
      }
      const int32_t size = static_cast<int32_t>(subUnit->header.size.Get());
      if (subUnit->headerOnly != 0 || size == 0) {
        subUnit->sizeOfData = 0;
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeProcessingComplete);
        break;
      }
      const int32_t written = static_cast<int32_t>(subUnit->header.offset.Get());
      int32_t difference = size - written;
      if (difference < 0) {
        difference = -difference;
      }
      if (difference == 0 || difference == 0x200 || written == 0) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeProcessingFile);
      } else {
        subUnit->lastError = static_cast<int32_t>(kErrorBadSize);
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeError);
      }
      break;
    }
    case kSubModeProcessingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeProcessingComplete);
      }
      break;
    case kSubModeProcessingComplete:
    case kSubModeError:
      if (subUnit->flagForClose != 0) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeClosingFile);
      }
      break;
    case kSubModeClosingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileLoadSubUnitSetMode(subUnit, kSubModeFinished);
      }
      break;
    default:
      break;
  }
  return subUnit->mode;
}
DETIP_NATIVE(sub_821C5398, appMainFileLoadSubUnitTick);

// appMainFileLoadOpenFile(unit, fileName): a new load sub unit of the unit for fileName, its whole data to be read.
// Retail drops the beta's headerOnly and sizeOfData arguments.
appMainFileSubUnit_s* appMainFileLoadOpenFile(appMainFileUnit_s* unit, const char* fileName) {
  appMainFileSubUnit_s* subUnit = nullptr;
  appMainFileSubUnitInit(unit, kFileTypeLoad, &subUnit, 0, 0);
  subUnit->headerOnly = 0;
  subUnit->sizeOfData = 0;
  fs::fsGameFileInstInit(&subUnit->file, &unit->content, fileName);
  return subUnit;
}
DETIP_NATIVE(sub_821C55C0, appMainFileLoadOpenFile);

// meAppMainFileLoadSubUnitSetMode(subUnit, mode): the sub unit to mode and what the mode starts started: the file opened
// for reading, the header read, the data read into a new allocation of sizeOfData (the header's size rounded up to
// whole sectors when none was given), the file closed. Native only: a file that is no save is logged.
void meAppMainFileLoadSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode) {
  if (subUnit->mode == mode) {
    return;
  }
  subUnit->mode = mode;
  switch (mode) {
    case kSubModeOpeningFile:
      fs::meFsGameInstOpenFile(subUnit->file, kLoadAccess, kLoadShareMode, kOpenAlways, kFileFlagOverlapped, 0);
      break;
    case kSubModeProcessingHeader:
      FileRead(subUnit->file, &subUnit->header, kFileHeaderSize, 0);
      break;
    case kSubModeProcessingFile: {
      if (subUnit->sizeOfData == 0) {
        subUnit->sizeOfData = RoundUpToSector(subUnit->header.size.Get());
      }
      void* data = gl::glMemAlloc(subUnit->sizeOfData);
      fs::fsGameFileInst_s* file = subUnit->file;
      subUnit->data = data;
      FileRead(file, data, subUnit->sizeOfData, kFileHeaderSize);
      break;
    }
    case kSubModeClosingFile:
      fs::fsGameFileInstCloseFile(subUnit->file);
      break;
    case kSubModeError:
      platform::LogPreviousSave(subUnit->file->path);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_821C5630, meAppMainFileLoadSubUnitSetMode);

}  // namespace detip::native::app
