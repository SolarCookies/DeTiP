// avatar_marker, native: the ids an avatar's map marker is known by.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

// avatarMarker_Serialise(stream, marker): avatarMarker_s (4 bytes): its two short ids.
int32_t avatarMarker_Serialise(serialiseStream_s* stream, avatarMarker_s* marker) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarMarker_s));
  serialise::RWShort(stream, &marker->uniqueId, "uniqueId");
  serialise::RWShort(stream, &marker->childId, "childId");
  return 1;
}
DETIP_NATIVE(sub_821E6CF0, avatarMarker_Serialise);

}  // namespace detip::native::avatar
