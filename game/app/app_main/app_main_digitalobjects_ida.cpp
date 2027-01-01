// app_main_digitalobjects_ida, native: the dirty disc report, the game's last screen. Retail 0x821C4C48, never
// decompiled in stage 1 game/app/app_main/app_main_digitalobjects.cpp, so converted straight from the IDB.

#include "game/app/app_main/app_main_digitalobjects_ida.h"

#include <cstdint>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_types.h"
#include "game/os/os_pending.h"

namespace detip::native::app {

namespace {

// The seconds since start up by the performance counter, divided in double and rounded to float.
float SecondsSinceStartup() {
  const uint64_t elapsed = platform::QueryPerformanceCounter() - platform::StartupPerformanceCounter();
  return static_cast<float>(static_cast<double>(elapsed) / static_cast<double>(platform::PerformanceFrequency()));
}

}  // namespace

// appErrorReportDirtyDisk(error): unless the report is switched off, the error kept and the dirty disc message drawn
// twice, then drawn again every retrace for ever (a busy wait between the draws): the game goes no further. The
// original hands the message (the word at 0x82BF19D8) to meDrawMessage, whose native version prints its own text.
void appErrorReportDirtyDisk(int32_t error) {
  appMainStatics_s* statics = appMainGetStatics();
  if (statics->dirtyDiskIgnored != 0) {
    return;
  }
  statics->dirtyDiskError = error;
  meDrawMessage();
  meDrawMessage();
  for (;;) {
    const float retrace = gl::glTickerGetRetraceSecs();
    const float until = SecondsSinceStartup() + retrace;
    while (SecondsSinceStartup() < until) {
    }
    meDrawMessage();
  }
}
DETIP_NATIVE(sub_821C4C48, appErrorReportDirtyDisk);

}  // namespace detip::native::app
