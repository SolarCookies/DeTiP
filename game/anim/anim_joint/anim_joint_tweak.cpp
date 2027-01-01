// anim_joint_tweak, native: a scale or rotation tweak applied to one joint through the controller's joint map.

#include "game/anim/anim.h"
#include "game/ds/ds_list.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

// The block of entry index removed from one of the joint map's lists.
void RemoveEntry(ds::dsList_s* list, uint32_t index) {
  ds::dsListRemoveBlock(list, list->blockSize * index + list->base);
}

}  // namespace

// animJointTweakRelease(tweak): a mapped tweak's joint taken out of the joint map's three lists (indices, callbacks,
// userdata). A joint index list whose base lies past its top counts as holding the joint at index 0, as in the original.
// Stage 1 not verified yet.
void animJointTweakRelease(animJointTweak_s* tweak) {
  if ((tweak->maskTransform & 1) == 0) {
    return;
  }
  animJointMap_s* map = tweak->jointMap;
  const uint16_t joint = static_cast<uint16_t>(tweak->idJoint);
  const ds::dsList_s* indices = map->indices;
  if (indices == nullptr) {
    return;
  }
  uint32_t index = 0;
  const uint8_t* entry = indices->base;
  const uint8_t* top = indices->top;
  while (entry < top && *reinterpret_cast<const uint16_t*>(entry) != joint) {
    entry += 2;
    ++index;
  }
  if (entry == top) {
    return;
  }
  RemoveEntry(map->indices, index);
  RemoveEntry(map->callbacks, index);
  RemoveEntry(map->userdata, index);
}
DETIP_NATIVE(sub_821C0DA0, animJointTweakRelease);

}  // namespace detip::native::anim
