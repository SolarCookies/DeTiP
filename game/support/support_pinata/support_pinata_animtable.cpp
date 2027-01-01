// support_pinata_animtable, native: the anim tables of the pinata tags, shared per class: a reference taken (the class
// group set up from its anim table asset on first use, the tag's instance built on its first reference) and given back.
//
// Left out: the recompilation's mid function hook stage 1 runs after the instance count's store (PlacingBuilding_hook,
// a tool of the old game's, not the original's behaviour).

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr uint32_t kNameBufferSize = 2048;  // the shared static buffer the asset name is printed in
constexpr const char* kHelperName = "aid_animtable_pinata_actor_helper";  // 0x8213D718
constexpr const char* kClassFormat = "aid_animtable_pinata_%s_%s";        // 0x8213D73C
constexpr const char* kUnknownName = "Unknown";                           // 0x8213F5FC
constexpr int32_t kClassHelper = 30;

// The anim table class groups (0x83D1B9D0): one per pinata class, the class none's last.
supportPinataAnimTableClassGroup_s g_groups[kNoneClass + 1] = {};

supportPinataAnimTableClassGroup_s* Group(int32_t tagClass) {
  return &g_groups[tagClass];
}

// The class group set up on first use: the class's anim table asset (aid_animtable_pinata_<type>_<class>, or the
// helpers' own) opened when it exists, and a list of one empty slot per tag of the class made.
void SetUpGroup(supportPinataAnimTableClassGroup_s* group, int32_t tagClass) {
  char* buffer = gl::glStringGetStaticBuffer();
  buffer[0] = 0;
  if (tagClass == kClassHelper) {
    libcmt::sprintf_s(buffer, kNameBufferSize, kHelperName);
  } else {
    const char* name = tagClass == kNoneClass ? kUnknownName : supportPinataTagClassName(tagClass);
    const char* type = supportPinataTagClassifyGetClassObjType(tagClass);
    libcmt::sprintf_s(buffer, kNameBufferSize, kClassFormat, type, name);
  }
  char aidName[entity::kAidTextSize];
  uint8_t aid[kAidBytes];
  asset::assetIdPrintf(aidName, buffer);
  asset::statsCommonGetStatsAidFromTag(aidName, aid);
  if (asset::assetDbExists(aid) == 0) {
    aidName[0] = 0;
  }
  const bool isAid = actor::IsAid(aidName);
  group->setUp = 0;
  group->tagClass = tagClass;
  if (isAid) {
    group->asset = static_cast<const anim::animTableAsset_s*>(asset::assetManOpen(aidName));
    uint32_t slots = ClassSlotCount(group->tagClass);
    group->instances = ds::dsListAllocX(sizeof(Ptr<supportPinataAnimTableClassInstance_s>), static_cast<int32_t>(slots));
    while (slots != 0) {
      ds::dsListInsertAndClear(&group->instances);
      --slots;
    }
  }
  group->used = 0;
  group->setUp = 1;
}

}  // namespace

// The class group of a pinata class (native only, unmarked: the guest's groups are a static block at 0x83D1B9D0).
supportPinataAnimTableClassGroup_s* supportPinataAnimTableGetClassGroup(int32_t tagClass) {
  return Group(tagClass);
}

// supportPinataAnimTableGetReference(tag): a reference to the tag's anim table (its instance's use count raised): the
// table, or null when the class has no anim table asset or the tag no table.
anim::animTable_s* supportPinataAnimTableGetReference(int32_t tag) {
  const int32_t tagClass = supportPinataTagClassify(tag);
  supportPinataAnimTableClassGroup_s* group = Group(tagClass);
  if (group->setUp == 0) {
    SetUpGroup(group, tagClass);
  }
  const anim::animTableAsset_s* asset = group->asset;
  if (asset == nullptr) {
    return nullptr;
  }
  if (_supportPinataAnimTableClassGroupDoesClassInstanceExist(group, tag) == 0) {
    auto* instance = static_cast<supportPinataAnimTableClassInstance_s*>(gl::glMemAlloc(sizeof(supportPinataAnimTableClassInstance_s)));
    instance->table = meBuildTable(tag, asset);
    instance->uses = 0;
    const Ptr<supportPinataAnimTableClassInstance_s> slot = instance;
    meSetInstanceSlot(group->instances, ClassSlotOf(tag), &slot);
    ++group->used;
  }
  supportPinataAnimTableClassInstance_s* instance = _supportPinataAnimTableClassGroupGetClassInstance(group, tag);
  ++instance->uses;
  if (group->used == 0) {
    return nullptr;
  }
  const supportPinataAnimTableClassInstance_s* slot = supportPinataAnimTableClassGroupSlot(group, ClassSlotOf(tag));
  if (slot == nullptr || slot->table == nullptr) {
    return nullptr;
  }
  return instance->table;
}
DETIP_NATIVE(sub_8255E2E8, supportPinataAnimTableGetReference);

// supportPinataAnimTableDiscardReference(tag): a reference given back; the tag's instance goes with its last
// reference and the class group with its last instance.
void supportPinataAnimTableDiscardReference(int32_t tag) {
  supportPinataAnimTableClassGroup_s* group = Group(supportPinataTagClassify(tag));
  if (group->setUp == 0) {
    return;
  }
  if (_supportPinataAnimTableClassGroupDoesClassInstanceExist(group, tag) != 0) {
    supportPinataAnimTableClassInstance_s* instance = _supportPinataAnimTableClassGroupGetClassInstance(group, tag);
    const uint32_t uses = instance->uses - 1;
    instance->uses = uses;
    if (uses == 0) {
      meRemoveInstanceAtIndex(group, ClassSlotOf(tag));
    }
  }
  if (group->used == 0) {
    _supportPinataAnimTableClassGroupCleanUp(group);
  }
}
DETIP_NATIVE(sub_8255E5A8, supportPinataAnimTableDiscardReference);

}  // namespace detip::native::support
