#pragma once

// prim, the primitive shapes, native (stage 2): the structs of stage 1 game/prim/prim_types.h on host types.
//
// Spheres, boxes, cylinders and triangles with a small common header, and a union of them. Same names, fields and
// order as the guest structs, little endian, so every size is the guest's (checked below).

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::prim {

using ml::mlRot_s;
using ml::mlVec;

// PrimUnit_s.type: which shape a PrimUnion_u holds.
enum : uint8_t {
  kPrimTypeTri = 0,
  kPrimTypeSphere = 1,
  kPrimTypeAABox = 2,
  kPrimTypeOrientedBox = 3,
  kPrimTypeCylinder = 4,
};

// PrimUnit_s: the header of every shape.
struct PrimUnit_s {
  uint8_t type;  // kPrimType...
  uint8_t size;
  uint8_t valid;
  uint8_t unknown_03;
};

struct PrimAABox_s {
  PrimUnit_s head;
  mlVec min;
  mlVec max;
};

struct PrimCylinder_s {
  PrimUnit_s head;
  mlVec base;
  mlVec axis;
  float radius;
};

struct PrimOrientedBox_s {
  PrimUnit_s head;
  mlVec centre;
  mlVec halfLengths;
  mlRot_s pyr;
};

struct PrimSphere_s {
  PrimUnit_s head;
  mlVec centre;
  float radius;
};

struct PrimTri_s {
  PrimUnit_s head;
  mlVec corner[3];
};

// PrimUnion_u: any of the shapes, by head.type.
union PrimUnion_u {
  PrimUnit_s head;
  PrimTri_s tri;
  PrimSphere_s sphere;
  PrimAABox_s aaBox;
  PrimOrientedBox_s orientedBox;
  PrimCylinder_s cylinder;
};

static_assert(sizeof(PrimUnit_s) == 0x4 && sizeof(PrimAABox_s) == 0x1C && sizeof(PrimCylinder_s) == 0x20 && sizeof(PrimOrientedBox_s) == 0x28);
static_assert(sizeof(PrimSphere_s) == 0x14 && sizeof(PrimTri_s) == 0x28 && sizeof(PrimUnion_u) == 0x28);

}  // namespace detip::native::prim
