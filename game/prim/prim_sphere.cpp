// prim_sphere, native: spheres as a centre and a radius.

#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "core/native.h"

namespace detip::native::prim {

// PrimSphere_Serialise(stream, sphere): the header, centre and radius. Returns 1.
int32_t PrimSphere_Serialise(serialise::serialiseStream_s* stream, PrimSphere_s* sphere) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimSphere_s));
  SerialiseHead(stream, &sphere->head);
  SerialiseVec(stream, &sphere->centre, "centre");
  RWFloat(stream, &sphere->radius, "radius");
  return 1;
}
DETIP_NATIVE(sub_822551D0, PrimSphere_Serialise);

}  // namespace detip::native::prim
