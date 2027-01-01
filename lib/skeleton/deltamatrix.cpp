// deltamatrix, native: the per joint delta matrices a skeleton can write besides its world matrices.

#include "lib/skeleton/skeleton.h"

#include "core/native.h"

namespace detip::native::skeleton {

// skeletonGetDeltaMatrixPtr(skel, joint, out): *out is joint's delta matrix.
// Stage 1 not verified yet.
void skeletonGetDeltaMatrixPtr(const skeleton* skel, uint32_t joint, ml::mlMtx44** out) {
  *out = skel->deltaMatrixBuffer + joint;
}
DETIP_NATIVE(sub_82935700, skeletonGetDeltaMatrixPtr);

// skeletonHasDeltaMatrixBuffer(skel): 1 when the skeleton has a delta matrix buffer.
uint32_t skeletonHasDeltaMatrixBuffer(const skeleton* skel) {
  return skel->deltaMatrixBuffer != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_82935718, skeletonHasDeltaMatrixBuffer);

}  // namespace detip::native::skeleton
