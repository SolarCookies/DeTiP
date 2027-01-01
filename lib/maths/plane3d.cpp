// plane3d, native: planes as (a, b, c, d) with a x + b y + c z = d. The source map also puts an XDK title server
// helper here (82B150C8).

#include <cstring>

#include "core/native.h"
#include "lib/maths/maths.h"

#pragma clang fp contract(off)

namespace detip::native::maths {

// plane3dDistanceToPoint(plane, point): the signed distance of point from plane, the normal's dot product less d.
float plane3dDistanceToPoint(const ml::mlVec4* plane, const ml::mlVec* point) {
  const float dot = plane->x * point->x + plane->y * point->y + plane->z * point->z;
  return dot - plane->w;
}
DETIP_NATIVE(sub_82B15178, plane3dDistanceToPoint);

// titleServerCopyInfo(source, dest): the XDK's copy of an enumerated title server record into the caller's structure:
// the address, six words, two more, then the description of its own length, terminated, and the byte at +0x130
// cleared. Not plane maths: the source map is wrong.
void titleServerCopyInfo(const titleServerRecord_s* source, titleServerInfo_s* dest) {
  dest->address = source->address;
  for (int i = 0; i < 6; ++i) {
    dest->words[i] = source->words[i];
  }
  dest->word1C = source->word28;
  dest->word20 = source->word2C;
  std::memcpy(dest->description, source->description, source->descriptionLength);
  dest->description[source->descriptionLength] = 0;
  dest->byte130 = 0;
}
DETIP_NATIVE(sub_82B150C8, titleServerCopyInfo);

}  // namespace detip::native::maths
