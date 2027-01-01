// scene_flags, native: the scene's flags word and its serialiser.

#include "game/scene/scene_misc.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

// sceneFlagsWorkspace_Serialise(stream, toBeSerialised): the flags word; the stream's success is left as it is. Always 1.
int32_t sceneFlagsWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneFlagsWorkspace_s* toBeSerialised) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneFlagsWorkspace_s));
  serialise::RWIntLeaveSuccess(stream, &toBeSerialised->flags, "flags");
  return 1;
}
DETIP_NATIVE(sub_8225F048, sceneFlagsWorkspace_Serialise);

}  // namespace detip::native::scene
