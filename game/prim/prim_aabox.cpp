// prim_aabox, native: axis aligned boxes.

#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "core/native.h"

namespace detip::native::prim {

// PrimAABox_Serialise(stream, box): the header, min and max. Returns 1.
int32_t PrimAABox_Serialise(serialise::serialiseStream_s* stream, PrimAABox_s* box) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimAABox_s));
  SerialiseHead(stream, &box->head);
  SerialiseVec(stream, &box->min, "min");
  SerialiseVec(stream, &box->max, "max");
  return 1;
}
DETIP_NATIVE(sub_82254C70, PrimAABox_Serialise);

}  // namespace detip::native::prim
