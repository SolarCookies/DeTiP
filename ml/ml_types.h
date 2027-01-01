#pragma once

// ml, the maths library, native (stage 2): the basic types of stage 1 ml/ml_types.h on host floats.
//
// Same names, fields, order and sizes as the guest types, only little endian, so converting between the two is a field
// by field copy with each float byte swapped. Row major with row vectors, as D3DX: v' = v * M, the translation in row
// 3. Angles are radians unless a name says otherwise.
//
// Every native module that needs a vector, a quaternion or a matrix uses these.

namespace detip::native::ml {

// A point or direction in a plane: x, y. 8 bytes.
struct mlVec2 {
  float x, y;
};

// A position or direction: x, y, z. 12 bytes.
struct mlVec {
  float x, y, z;
};

// Four floats: a homogeneous vector or an RGBA colour.
struct mlVec4 {
  float x, y, z, w;
};

// A rotation quaternion; identity is (0, 0, 0, 1).
struct mlQuat {
  float x, y, z, w;
};

// Pitch, yaw and roll in radians, about the fixed x, y and z axes in that order.
struct mlRot_s {
  float p, y, r;
};

// A 4x4 matrix, row major.
struct mlMtx44 {
  float m[4][4];
};

static_assert(sizeof(mlVec2) == 8 && sizeof(mlVec) == 12 && sizeof(mlVec4) == 16 && sizeof(mlQuat) == 16 && sizeof(mlRot_s) == 12 && sizeof(mlMtx44) == 64);

}  // namespace detip::native::ml
