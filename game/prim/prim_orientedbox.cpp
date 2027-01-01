// prim_orientedbox, native: boxes with a centre, half lengths and a rotation.

#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "core/native.h"

namespace detip::native::prim {

// PrimOrientedBox_Serialise(stream, box): the header, centre, half lengths and rotation. The rotation is saved as an
// mlVec (its p, y and r as x, y and z), as the original does. Returns 1.
int32_t PrimOrientedBox_Serialise(serialise::serialiseStream_s* stream, PrimOrientedBox_s* box) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PrimOrientedBox_s));
  SerialiseHead(stream, &box->head);
  SerialiseVec(stream, &box->centre, "centre");
  SerialiseVec(stream, &box->halfLengths, "halfLengths");
  static_assert(sizeof(mlRot_s) == sizeof(mlVec));
  SerialiseVec(stream, reinterpret_cast<mlVec*>(&box->pyr), "pyr");
  return 1;
}
DETIP_NATIVE(sub_82254FD8, PrimOrientedBox_Serialise);

}  // namespace detip::native::prim
