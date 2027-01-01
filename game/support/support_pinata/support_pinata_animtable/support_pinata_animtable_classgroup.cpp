// support_pinata_animtable_classgroup, native: a pinata class's group of anim table instances, one slot per tag of the
// class: looking a tag's instance up, removing one, and letting the whole group go.
//
// Left out: the recompilation's mid function hook stage 1 runs on the original's 4 byte clear path
// (NotPlacingBuilding_hook, a tool of the old game's, not the original's behaviour).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

// _supportPinataAnimTableClassGroupCleanUp(group): every class instance still in the group removed, its list freed and
// its anim table asset closed; the group left empty for class 46 (none).
void _supportPinataAnimTableClassGroupCleanUp(supportPinataAnimTableClassGroup_s* group) {
  if (group->asset != nullptr) {
    if (group->used != 0) {
      const uint32_t count = ClassSlotCount(group->tagClass);
      for (uint32_t i = 0; i < count; ++i) {
        if (supportPinataAnimTableClassGroupSlot(group, i) != nullptr) {
          meRemoveInstanceAtIndex(group, i);
        }
      }
    }
    gl::glMemFree(group->instances);
    group->instances = nullptr;
    asset::assetManCloseUnitX(asset::meFindUnitByData(group->asset));
    group->asset = nullptr;
  }
  group->setUp = 0;
  group->tagClass = kNoneClass;
}
DETIP_NATIVE(sub_8255DC18, _supportPinataAnimTableClassGroupCleanUp);

// _supportPinataAnimTableClassGroupDoesClassInstanceExist(group, tag): nonzero when the group has the tag's instance.
uint32_t _supportPinataAnimTableClassGroupDoesClassInstanceExist(const supportPinataAnimTableClassGroup_s* group, int32_t tag) {
  if (group->used == 0) {
    return 0;
  }
  return supportPinataAnimTableClassGroupSlot(group, ClassSlotOf(tag)) != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_8255DD08, _supportPinataAnimTableClassGroupDoesClassInstanceExist);

// _supportPinataAnimTableClassGroupGetClassInstance(group, tag): the tag's class instance in the group.
supportPinataAnimTableClassInstance_s* _supportPinataAnimTableClassGroupGetClassInstance(const supportPinataAnimTableClassGroup_s* group, int32_t tag) {
  return supportPinataAnimTableClassGroupSlot(group, ClassSlotOf(tag));
}
DETIP_NATIVE(sub_8255DDA0, _supportPinataAnimTableClassGroupGetClassInstance);

// meRemoveInstanceAtIndex(group, index): the class instance in a slot freed with its table (the table's entries and
// aliases first), the slot cleared and the group's count of instances lowered.
void meRemoveInstanceAtIndex(supportPinataAnimTableClassGroup_s* group, uint32_t index) {
  const uint32_t slot = index & 0xFFFFu;
  supportPinataAnimTableClassInstance_s* instance = supportPinataAnimTableClassGroupSlot(group, slot);
  anim::animTable_s* table = instance->table;
  if (table != nullptr) {
    if (table->entries != nullptr) {
      gl::glMemFree(table->entries);
    }
    if (table->aliases != nullptr) {
      gl::glMemFree(table->aliases);
    }
    gl::glMemFree(table);
  }
  gl::glMemFree(instance);
  ds::dsList_s* list = group->instances;
  const uint32_t stride = list->blockSize;
  std::memset(list->base.get() + stride * slot, 0, stride);
  --group->used;
}
DETIP_NATIVE(sub_8255DE10, meRemoveInstanceAtIndex);

}  // namespace detip::native::support
