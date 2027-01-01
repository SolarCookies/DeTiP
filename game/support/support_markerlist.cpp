// support_markerlist, native: the scene's marker list executed: a copy of it walked once per marker type, in the order
// of the type table, each marker of the type handed to its type's handler.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/marker/marker_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"

namespace detip::native::support {

namespace {

// The marker types in the order they are executed (0x82122D28, 46 half words), the port's own last.
constexpr uint16_t kTypeOrder[] = {
    7, 12, 4, 1, 2, 3, 5, 6, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
    24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, marker::kMarkerTypeModAvatar,
};

}  // namespace

// supportMarkerListExecute(scene): the scene's marker list copied (glMemAlloc of its size) and run type by type; the
// loading screen is updated after each type. Retail quirk: a failed allocation still walks the copy, which natively
// stops the program at the null copy.
void supportMarkerListExecute(app::appScene_s* scene) {
  const marker::markerList_s* list = app::appSceneGetMarkerList(scene);
  if (list == nullptr) {
    return;
  }
  auto* copy = static_cast<marker::markerList_s*>(gl::glMemAlloc(list->size));
  if (copy != nullptr) {
    const uint32_t size = list->size;
    if (size != 0 && copy != list) {
      std::memcpy(copy, list, size);
    }
  }
  for (const uint16_t type : kTypeOrder) {
    for (marker::marker_Common_Structure_s* item = marker::markerListGetFirst(copy); item != nullptr;) {
      if (item->markerId == type) {
        app::appSceneKeepGardenTicking(scene);
        const marker::markerExecuteFunc handler = marker::markerTypeGetExecuteHandler(item->markerId);
        if (handler != nullptr) {
          handler(item, scene);
        }
      }
      const uint32_t end = copy->size;
      marker::marker_Common_Structure_s* const next = marker::markerNextRecord(item);
      if (static_cast<uint32_t>(reinterpret_cast<uint8_t*>(next) - reinterpret_cast<uint8_t*>(copy)) >= end) {
        break;
      }
      item = next;
    }
    video::videoMainUpdateUILoadingScreen();
  }
  gl::glMemFree(copy);
}
DETIP_NATIVE(sub_8228CAA8, supportMarkerListExecute);

}  // namespace detip::native::support
