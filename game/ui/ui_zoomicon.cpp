// ui_zoomicon, native: the ui's zooming icon (stage 1 game/ui/ui_zoomicon.cpp): its fields as the save holds them.

#include "game/ui/ui_zoomicon.h"

#include <cstdint>

#include "core/native.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_zoomicon_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNodeV2 = 1012;  // an mlV2 structure's node type

}  // namespace

// uiZoomIcon_Serialise(stream, icon): the icon's mode, texture, full scale (a registered mlV2), zoom duration and zoom
// timer read or written. Returns 1.
int32_t uiZoomIcon_Serialise(serialise::serialiseStream_s* stream, uiZoomIcon_s* icon) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(uiZoomIcon_s));
  serialise::RWInt(stream, &icon->mode, "mode");
  serialise::RWPointer(stream, &icon->texture, "texture");
  serialise::RWStructure(stream, &icon->fullScale, "fullScale", kNodeV2, 1, ml::mlV2_Serialise);
  serialise::RWFloat(stream, &icon->zoomDuration, "zoomDuration");
  serialise::RWFloat(stream, &icon->zoomTimer, "zoomTimer");
  return 1;
}
DETIP_NATIVE(sub_8229AD90, uiZoomIcon_Serialise);

}  // namespace detip::native::ui
