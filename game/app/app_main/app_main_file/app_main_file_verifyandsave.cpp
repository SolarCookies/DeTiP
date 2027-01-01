// app_main_file_verifyandsave, native: the verify and save file type (stage 1
// game/app/app_main/app_main_file/app_main_file_verifyandsave.cpp): a save that first reads back the header already in
// the file and refuses to overwrite another save's, then writes its header and its data in chunks of at most a
// megabyte.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::app {

using namespace support;

namespace {

// The open arguments of a verify and save (GENERIC_READ | GENERIC_WRITE | GENERIC_ALL, FILE_SHARE_READ, overlapped and
// no buffering).
constexpr uint32_t kVerifyAccess = 0xD0000000;
constexpr uint32_t kVerifyShareMode = 1;
constexpr uint32_t kVerifyFlags = 0x60000000;

// The most one write of the data takes.
constexpr uint32_t kMaxChunk = 0x100000;

}  // namespace

// appMainFileVerifyAndSaveSubUnitTick(subUnit): one step of a verify and save: open, read back the header of a file that
// has one and compare it with ours, write our header, write the data chunk by chunk (each after the unit's flush), wait
// to be closed. A header of another save fails it. Returns the sub unit's mode.
int32_t appMainFileVerifyAndSaveSubUnitTick(appMainFileSubUnit_s* subUnit) {
  if (subUnit->mode != kSubModeNull && subUnit->mode != kSubModeError) {
    fs::fsGameFileInstTick(subUnit->file);
  }
  switch (subUnit->mode) {
    case kSubModeNull:
      meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeOpeningFile);
      break;
    case kSubModeOpeningFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, static_cast<int32_t>(subUnit->file->size) > 0 ? kSubModeProcessingHeader : kSubModeProcessingHeader2);
      }
      break;
    case kSubModeProcessingHeader:
      if (!TakeFileResult(subUnit)) {
        break;
      }
      if (subUnit->header2.size.Get() != 0 && appMainFileHeaderAreEqual(&subUnit->header, &subUnit->header2, 1) == 0) {
        subUnit->lastError = static_cast<int32_t>(kErrorHeadersDiffer);
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeError);
      } else {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeProcessingHeader2);
      }
      break;
    case kSubModeProcessingHeader2:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeProcessingFile);
      }
      break;
    case kSubModeProcessingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeCheckToSeeIfComplete);
      }
      break;
    case kSubModeCheckToSeeIfComplete:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeWaitingForFlush);
      }
      break;
    case kSubModeWaitingForFlush:
      if (subUnit->unit->mode == kUnitModeFlushingFolder) {
        break;
      }
      meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, subUnit->bytesWritten == subUnit->sizeOfData ? kSubModeProcessingComplete : kSubModeProcessingFile);
      break;
    case kSubModeProcessingComplete:
    case kSubModeError:
      if (subUnit->flagForClose != 0) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeClosingFile);
      }
      break;
    case kSubModeClosingFile:
      if (TakeFileResult(subUnit)) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeFinished);
      }
      break;
    default:
      break;
  }
  return subUnit->mode;
}
DETIP_NATIVE(sub_821C5B38, appMainFileVerifyAndSaveSubUnitTick);

// appMainFileVerifyAndSaveOpenFile(unit, name, header, data, size, stampsContent, keepCallerData): a new verify and save
// sub unit of the unit for name, its header copied from header when given, writing a copy of data (or data itself with
// keepCallerData) from the end of the header on.
appMainFileSubUnit_s* appMainFileVerifyAndSaveOpenFile(appMainFileUnit_s* unit, const char* name, const void* header, const void* data, uint32_t size, uint32_t flags, uint32_t fromSaveMemory) {
  appMainFileSubUnit_s* subUnit = nullptr;
  appMainFileSubUnitInit(unit, kFileTypeVerifyAndSave, &subUnit, static_cast<int32_t>(flags), static_cast<int32_t>(fromSaveMemory));
  if (header != nullptr && header != &subUnit->header) {
    std::memcpy(&subUnit->header, header, kFileHeaderSize);
  }
  subUnit->sizeOfData = RoundUpToSector(size);
  if (subUnit->ownsData != 0) {
    void* copy = gl::glMemAlloc(subUnit->sizeOfData);
    subUnit->data = copy;
    if (size != 0 && copy != data) {
      std::memcpy(copy, data, size);
    }
  } else {
    subUnit->data = const_cast<void*>(data);
  }
  fs::fsGameFileInstInit(&subUnit->file, &unit->content, name);
  subUnit->fileOffset = kFileHeaderSize;
  subUnit->writeCursor = static_cast<uint8_t*>(subUnit->data.get());
  subUnit->bytesWritten = 0;
  return subUnit;
}
DETIP_NATIVE(sub_821C5D40, appMainFileVerifyAndSaveOpenFile);

// meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, mode): the sub unit to mode and what the mode starts started: the
// file opened with room for the data, the old header read into header2, our header written (its size the data's, its
// offset what is written so far, both times), the next chunk written, the unit asked to flush, the file closed. A start
// that fails at once puts the sub unit in error. Native only: a file that is not whole in the end is an error too.
void meAppMainFileVerifyAndSaveSubUnitSetMode(appMainFileSubUnit_s* subUnit, int32_t mode) {
  if (subUnit->mode == mode) {
    return;
  }
  subUnit->mode = mode;
  bool failed = false;
  switch (mode) {
    case kSubModeOpeningFile:
      failed = fs::meFsGameInstOpenFile(subUnit->file, kVerifyAccess, kVerifyShareMode, kOpenAlways, kVerifyFlags, subUnit->sizeOfData) == 0;
      break;
    case kSubModeProcessingHeader:
      failed = !FileRead(subUnit->file, &subUnit->header2, kFileHeaderSize, 0);
      break;
    case kSubModeProcessingHeader2:
    case kSubModeCheckToSeeIfComplete:
      subUnit->header.size.Set(subUnit->sizeOfData);
      subUnit->header.offset.Set(subUnit->bytesWritten);
      failed = !FileWrite(subUnit->file, &subUnit->header, kFileHeaderSize, 0);
      break;
    case kSubModeProcessingFile: {
      uint32_t chunk = subUnit->sizeOfData - subUnit->bytesWritten;
      chunk = std::min(chunk, kMaxChunk);
      // The original passes a trailing 1 (overlapped), which an offset other than -1 is to the native write.
      if (fs::meFsGameInstWriteFile(subUnit->file, subUnit->writeCursor, chunk, static_cast<int32_t>(subUnit->fileOffset)) == 0) {
        meAppMainFileVerifyAndSaveSubUnitSetMode(subUnit, kSubModeError);
      }
      subUnit->fileOffset += chunk;
      subUnit->writeCursor += chunk;
      subUnit->bytesWritten += chunk;
      break;
    }
    case kSubModeWaitingForFlush:
      subUnit->unit->requiresFlush = 1;
      break;
    case kSubModeProcessingComplete:
      failed = !appMainFileSubUnitCompleteFile(subUnit);
      break;
    case kSubModeClosingFile:
      fs::fsGameFileInstCloseFile(subUnit->file);
      break;
    default:
      break;
  }
  // The original sets the error mode by looping back into itself; the error mode starts nothing.
  if (failed && subUnit->mode != kSubModeError) {
    subUnit->mode = kSubModeError;
  }
}
DETIP_NATIVE(sub_821C5E68, meAppMainFileVerifyAndSaveSubUnitSetMode);

}  // namespace detip::native::app
