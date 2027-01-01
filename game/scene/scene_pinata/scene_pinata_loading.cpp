// scene_pinata_loading, native: the pinata garden's loading screen workspace and its save data. (The loading screen
// itself is not decompiled yet.)

#include <cstdint>

#include "game/scene/scene_pinata.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

// scenePinataLoadingWorkspace_Serialise(stream, workspace): the XUI handle and the mode, neither result kept. Returns 1.
int32_t scenePinataLoadingWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataLoadingWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataLoadingWorkspace_s));
  serialiseStreamRW_XuiHandleX(stream, &workspace->handle, "handle");
  RWIntLeaveSuccess(stream, &workspace->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_82543368, scenePinataLoadingWorkspace_Serialise);

}  // namespace detip::native::scene
