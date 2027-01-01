// fs_error, native: reporting file system errors.

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"

namespace detip::native::fs {

// fsErrorTrapEx(function, file, error): error reported through the platform's log unless it is none, an IO still
// pending or ERROR_CONTINUE. Returns error.
int32_t fsErrorTrapEx(const char* function, const char* file, int32_t error) {
  TrapError(function, file, error);
  return error;
}
DETIP_NATIVE(sub_822122C8, fsErrorTrapEx);

}  // namespace detip::native::fs
