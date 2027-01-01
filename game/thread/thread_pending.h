#pragma once

// thread, native: what the thread module calls that has no native version yet.

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen kept up while the threads start.
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video
