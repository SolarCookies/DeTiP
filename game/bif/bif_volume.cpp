// bif_volume, native: a plant's volume flag saved (stage 1 game/bif/bif_volume.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

// bifVolume_Serialise(stream, volume): the volume (4 bytes): hasUpdatedExtents. Always 1.
int32_t bifVolume_Serialise(serialise::serialiseStream_s* stream, uint32_t* volume) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*volume)));
  serialise::RWBool(stream, volume, "hasUpdatedExtents");
  return 1;
}
DETIP_NATIVE(sub_822BE578, bifVolume_Serialise);

}  // namespace detip::native::bif
