// avatar_fx, native: an avatar's screen effect state: its blur and how it went.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

// avatarFx_Serialise(stream, fx): avatarFx_s (8 bytes): the blur timer and whether an explosion removed the avatar.
int32_t avatarFx_Serialise(serialiseStream_s* stream, avatarFx_s* fx) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarFx_s));
  serialise::RWFloat(stream, &fx->blurTimer, "blurTimer");
  serialise::RWBool(stream, &fx->didExplosionLeadToItsRemoval, "didExplosionLeadToItsRemoval");
  return 1;
}
DETIP_NATIVE(sub_821E3990, avatarFx_Serialise);

}  // namespace detip::native::avatar
