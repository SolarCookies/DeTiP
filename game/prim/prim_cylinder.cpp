// prim_cylinder, native: cylinders as a base point, an axis and a radius.

#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "core/native.h"

namespace detip::native::prim {

// PrimCylinder_Serialise(stream, cylinder): the header, base, axis and radius. Returns 1.
int32_t PrimCylinder_Serialise(serialise::serialiseStream_s* stream, PrimCylinder_s* cylinder) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimCylinder_s));
  SerialiseHead(stream, &cylinder->head);
  SerialiseVec(stream, &cylinder->base, "base");
  SerialiseVec(stream, &cylinder->axis, "axis");
  RWFloat(stream, &cylinder->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_82254DF8, PrimCylinder_Serialise);

}  // namespace detip::native::prim
