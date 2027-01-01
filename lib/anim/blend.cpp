// blend, native: blending animation states, each a pass through to the skeleton blends of the skeletons they pose.

#include "lib/anim/anim.h"

#include "lib/skeleton/skeleton.h"
#include "core/native.h"

namespace detip::native::anim {

using skeleton::skeletonMoveData;

// animBlend(first, firstMove, second, secondMove, blendValue, result, resultMove): skeletonBlend of the three states'
// skeletons. Every caller passes a float blend value.
void animBlend(const animState* first, const skeletonMoveData* firstMove, const animState* second, const skeletonMoveData* secondMove, float blendValue, const animState* result, skeletonMoveData* resultMove) {
  skeleton::skeletonBlend(first->skeleton, firstMove, second->skeleton, secondMove, blendValue, result->skeleton, resultMove);
}
DETIP_NATIVE(sub_82927C88, animBlend);

// animBlendConcat(first, firstMove, second, secondMove, blendValue, result, resultMove): skeletonBlendConcat of the
// three states' skeletons.
void animBlendConcat(const animState* first, const skeletonMoveData* firstMove, const animState* second, const skeletonMoveData* secondMove, float blendValue, const animState* result, skeletonMoveData* resultMove) {
  skeleton::skeletonBlendConcat(first->skeleton, firstMove, second->skeleton, secondMove, blendValue, result->skeleton, resultMove);
}
DETIP_NATIVE(sub_82927C98, animBlendConcat);

// animBlendOverlayAnimated(anim, overlay, result, blendValue): skeletonBlendOverlayAnimated of the three states'
// skeletons.
void animBlendOverlayAnimated(const animState* anim, const animState* overlay, const animState* result, float blendValue) {
  skeleton::skeletonBlendOverlayAnimated(anim->skeleton, overlay->skeleton, result->skeleton, blendValue);
}
DETIP_NATIVE(sub_82927CA8, animBlendOverlayAnimated);

}  // namespace detip::native::anim
