#pragma once

// app main digital objects (from the IDB), native (stage 2): appErrorReportDirtyDisk (retail 0x821C4C48, never
// decompiled in stage 1 game/app/app_main/app_main_digitalobjects.cpp, converted straight from the IDB).

#include <cstdint>

namespace detip::native::app {

void appErrorReportDirtyDisk(int32_t error);

}  // namespace detip::native::app
