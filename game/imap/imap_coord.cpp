// imap_coord, native: a cell's coordinates, and how they are saved.

#include "game/imap/imap.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::imap {

// imapCoord_Serialise(stream, coord): the column and the row.
int32_t imapCoord_Serialise(serialise::serialiseStream_s* stream, imapCoord_s* coord) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapCoord_s));
  RWInt(stream, &coord->x, "x");
  RWInt(stream, &coord->z, "z");
  return 1;
}
DETIP_NATIVE(sub_824F25E0, imapCoord_Serialise);

}  // namespace detip::native::imap
