#pragma once

// hit, native: hit results pushed out along their normals and moved by a matrix, and a list of them a sphere is pushed
// out of, and their serialiser.

#include "game/ds/ds_types.h"
#include "game/hit/hit_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::hit {

using ml::mlMtx44;

void hitResultPushOutFudge(HitResult_s* hit, mlVec* position);
void hitResultTransform(HitResult_s* hit, const mlMtx44* mtx);
int32_t HitResult_Serialise(serialise::serialiseStream_s* stream, HitResult_s* hit);
void hitResultSetRef(HitResult_s* hit, const void* ref);  // native only: the record the hit was on (inline on the guest)

void hitResultListPushOutStaticSphere(const ds::dsList_s* list, const mlVec* start, float radius, mlVec* out);

}  // namespace detip::native::hit
