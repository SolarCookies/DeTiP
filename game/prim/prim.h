#pragma once

// prim, native: the primitive shapes moved by a matrix, compared, and pushing a sphere out of them, and the shadow
// buffer's texture space transform that shares their file, and the shapes' _Serialise functions. prim_support.h has
// the shapes' structure type ids.

#include <cstdint>

#include "game/prim/prim_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::prim {

using ml::mlMtx44;

void primTriTransform(PrimTri_s* tri, const mlMtx44* mtx);
bool primTriPushOutSphere(const PrimTri_s* tri, mlVec* position, float radius);

bool primUnionIsEquiv(const PrimUnion_u* a, const PrimUnion_u* b);
void primUnionTransform(PrimUnion_u* shape, const mlMtx44* mtx);
bool primUnionPushOutSphere(const PrimUnion_u* shape, mlVec* position, float radius);

void render_rendermanagerGlobalStateGetShadowbufferUVTransformMtx(const void* state, mlMtx44* out);

int32_t PrimUnit_Serialise(serialise::serialiseStream_s* stream, PrimUnit_s* unit);
int32_t PrimAABox_Serialise(serialise::serialiseStream_s* stream, PrimAABox_s* box);
int32_t PrimCylinder_Serialise(serialise::serialiseStream_s* stream, PrimCylinder_s* cylinder);
int32_t PrimOrientedBox_Serialise(serialise::serialiseStream_s* stream, PrimOrientedBox_s* box);
int32_t PrimSphere_Serialise(serialise::serialiseStream_s* stream, PrimSphere_s* sphere);
int32_t PrimTri_Serialise(serialise::serialiseStream_s* stream, PrimTri_s* tri);
int32_t PrimUnion_Serialise(serialise::serialiseStream_s* stream, PrimUnion_u* shape);

}  // namespace detip::native::prim
