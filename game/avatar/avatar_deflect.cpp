// avatar_deflect, native: how avatars push each other off: the surfaces they deflect on, their priority and the avatars
// they pass through.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

namespace {

// A model volume with this surface makes the avatar deflect.
constexpr uint32_t kSurfaceMaskDeflect = 0x4;

// The blocks an ignore list grows by.
constexpr int32_t kIgnoreListGrowth = 8;

// An ignore list's entry: an avatar.
using IgnoreEntry = Ptr<avatarInst_s>;

// The ignore list of an avatar, allocated the first time, given one more entry.
void AppendIgnore(avatarInst_s* inst, avatarInst_s* other) {
  Ptr<ds::dsList_s>* list = &inst->_deflect.ignoreList;
  if (*list == nullptr) {
    *list = ds::dsListAllocX(static_cast<int32_t>(sizeof(IgnoreEntry)), kIgnoreListGrowth);
  }
  IgnoreEntry* entry = static_cast<IgnoreEntry*>(ds::dsListInsert(list));
  *entry = other;
}

}  // namespace

// avatarDeflectConstruct(inst, fromStream): a new avatar deflects with priority 50 and, when one of its model's volumes
// has the deflect surface, on that surface. An avatar of another box ignores hits.
void avatarDeflectConstruct(avatarInst_s* inst, int32_t fromStream) {
  if (fromStream == 0) {
    inst->_deflect.priority = kDeflectPriorityDefault;
    inst->_deflect.ignoreList = nullptr;
    const db::dbModel_s* model = inst->_model.model;
    const db::dbModelVolumeList_s* volumes = model != nullptr ? db::dbModelGetVolumeList(model) : nullptr;
    if (volumes != nullptr) {
      const int32_t count = static_cast<int32_t>(volumes->count);
      const avatarVolumeUnit_s* volume = reinterpret_cast<const avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(volumes));
      uint32_t surfaces = 0;
      for (int32_t seen = 0; seen < count && volume != nullptr; ++seen) {
        const uint32_t step = volume->size;
        surfaces |= volume->surfaceMask;
        volume = step != 0 ? reinterpret_cast<const avatarVolumeUnit_s*>(reinterpret_cast<const uint8_t*>(volume) + step) : nullptr;
      }
      if ((surfaces & kSurfaceMaskDeflect) != 0) {
        inst->_deflect.surfaceMask = kSurfaceMaskDeflect;
      }
    }
  }
  const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  inst->_deflect.remoteAvatarSoIgnoreHits = local + 1 != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_821E0860, avatarDeflectConstruct);

// avatarDeflectAddIgnoreAvatar(inst, other): the two avatars pass through each other.
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other) {
  AppendIgnore(inst, other);
  AppendIgnore(other, inst);
}
DETIP_NATIVE(sub_821E0938, avatarDeflectAddIgnoreAvatar);

// avatarDeflectRemoveIgnoreAvatar(inst, other): the two avatars deflect off each other again.
void avatarDeflectRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other) {
  if (meRemoveIgnoreAvatar(inst, other) != 0) {
    meRemoveIgnoreAvatar(other, inst);
  }
}
DETIP_NATIVE(sub_821E09B0, avatarDeflectRemoveIgnoreAvatar);

// meRemoveIgnoreAvatar(inst, other): other taken off the avatar's ignore list; 1 when it was on it.
int32_t meRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other) {
  ds::dsList_s* list = inst->_deflect.ignoreList;
  if (list == nullptr) {
    return 0;
  }
  uint8_t* top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(IgnoreEntry)) {
    if (reinterpret_cast<IgnoreEntry*>(entry)->get() == other) {
      ds::dsListRemoveBlockQuick(list, entry);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821E0A00, meRemoveIgnoreAvatar);

// avatarDeflect_Serialise(stream, deflect): the masks (their results not kept), the priority and the ignore list of
// avatar pointers. Always 1.
int32_t avatarDeflect_Serialise(serialiseStream_s* stream, avatarDeflect_s* deflect) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarDeflect_s)));
  serialise::RWIntLeaveSuccess(stream, &deflect->surfaceMask, "surfaceMask");
  serialise::RWIntLeaveSuccess(stream, &deflect->backupSurfaceMask, "backupSurfaceMask");
  serialise::RWInt(stream, &deflect->priority, "priority");
  for (uint8_t* item = ds::dsListSerialiseInitX(stream, &deflect->ignoreList, static_cast<int32_t>(sizeof(IgnoreEntry)), "ignoreList", 0); item != nullptr; item = ds::dsListSerialiseLoopX(stream, deflect->ignoreList, item)) {
    serialise::RWPointer(stream, reinterpret_cast<IgnoreEntry*>(item), "avatarPtr");
  }
  return 1;
}
DETIP_NATIVE(sub_821E0A70, avatarDeflect_Serialise);

}  // namespace detip::native::avatar
