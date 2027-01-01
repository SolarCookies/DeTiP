#pragma once

// fs error (from the IDB), native (stage 2): the retail error report (retail 0x82212240, which the IDB names
// rex_fsErrorTrapEx and stage 1 game/fs/fs_error.cpp calls fsErrorReportEx; never decompiled there, converted straight
// from the IDB).

#include <cstdint>

namespace detip::native::fs {

void fsErrorReportEx(const char* function, const char* file, int32_t error);

}  // namespace detip::native::fs
