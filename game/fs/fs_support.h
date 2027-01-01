#pragma once

// fs, native: what the file system's files share: the error report every function inlines and the numbers they test.

#include <cstdint>

#include "game/fs/fs_pending.h"

namespace detip::native::fs {

// The errors fsErrorTrapEx lets through without a report: none, ERROR_IO_INCOMPLETE, ERROR_IO_PENDING and
// ERROR_CONTINUE.
inline bool IsQuietError(int32_t error) {
  return error == 0 || error == 996 || error == 997 || error == 1246;
}

// fsErrorTrapEx as every caller inlines it: the error reported unless it is a quiet one. The report itself
// (fsErrorReportEx) is the platform's log.
inline void TrapError(const char* function, const char* file, int32_t error) {
  if (!IsQuietError(error)) {
    platform::LogFileError(function, file, error);
  }
}

inline constexpr uint32_t kGenericRead = 0x80000000u;
inline constexpr uint32_t kGenericWrite = 0x40000000u;
inline constexpr uint32_t kOpenExisting = 3;
inline constexpr int32_t kErrorIoIncomplete = 996;
inline constexpr int32_t kErrorIoPending = 997;
inline constexpr int32_t kErrorContinue = 1246;
inline constexpr uint32_t kFileAttributeDirectory = 0x10;
inline constexpr uint32_t kInvalidAttributes = 0xFFFFFFFFu;
inline constexpr uint32_t kPathSize = 260;

}  // namespace detip::native::fs
