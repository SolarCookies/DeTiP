#pragma once

// ui_zoomicon, native: the ui's zooming icon (stage 1 game/ui/ui_zoomicon.cpp) as the save serialises it.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

// A zooming icon (24 bytes on the guest): its mode, its texture, its full scale, and its zoom's duration and timer.
struct uiZoomIcon_s {
  int32_t mode;          // +0x00
  Ptr<void> texture;     // +0x04 saved as a pointer number
  ml::mlV2_s fullScale;  // +0x08
  float zoomDuration;    // +0x10
  float zoomTimer;       // +0x14
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiZoomIcon_s) == 24);
#endif

int32_t uiZoomIcon_Serialise(serialise::serialiseStream_s* stream, uiZoomIcon_s* icon);

}  // namespace detip::native::ui
