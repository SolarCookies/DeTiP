#pragma once

// hit, native (stage 2): HitResult_s, one hit of a collision query (stage 1 has it in
// stage 1 game/diggablesurface/diggablesurface_hits.h), on host types.
//
// Same fields and order as the guest struct, little endian; its size is the guest's in 32 bit pointer mode (checked
// below). A list of hits is a ds::dsList_s of these.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/prim/prim_types.h"
#include "ml/ml_types.h"

namespace detip::native::hit {

using ml::mlVec;

struct HitResult_s {
  mlVec point;
  mlVec normal;
  uint8_t surfaceType;  // SurfaceType_e
  uint8_t unknown_19[3];
  uint32_t surfaceMask;  // SurfaceMask_e
  uint16_t surfaceFlags;
  uint16_t label;
  int32_t partId;
  prim::PrimUnion_u primitive;  // the shape the hit was on, when primitive.head.valid is set
  Ptr<const void> ref;  // the record the hit was on (a primitive array's or a volume's); written, never read
  uint8_t isValid;
  uint8_t triggerId;
  uint8_t unknown_56[2];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(HitResult_s) == 0x58 && offsetof(HitResult_s, ref) == 0x50);
#endif

}  // namespace detip::native::hit
