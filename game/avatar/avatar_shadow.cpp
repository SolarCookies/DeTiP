// avatar_shadow, native: the kind of shadow an avatar casts.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

// avatarShadow_Serialise(stream, shadow): avatarShadow_s, its type (4 bytes).
int32_t avatarShadow_Serialise(serialiseStream_s* stream, avatarShadow_s* shadow) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarShadow_s));
  serialise::RWInt(stream, &shadow->type, "type");
  return 1;
}
DETIP_NATIVE(sub_821EC9C8, avatarShadow_Serialise);

}  // namespace detip::native::avatar
