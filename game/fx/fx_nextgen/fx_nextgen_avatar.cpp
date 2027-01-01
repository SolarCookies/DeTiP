// fx_nextgen_avatar, native: where on an avatar its particle emitters sit: the model's volumes (by a mask of volume
// types) and its locators.

#include <algorithm>

#include "game/db/db.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

using avatar::avatarVolumeUnit_s;

constexpr uint16_t kNoJoint = 0xFFFF;

// slw: a 32 bit shift left by the low 6 bits of the amount, 0 from 32 on.
uint32_t ShiftLeftWord(uint32_t value, uint32_t amount) {
  return (amount & 0x20) != 0 ? 0u : value << (amount & 31);
}

// Whether a volume is usable and of a type in mask. Natively a walk that stepped off the list (past an entry of size
// 0) matches nothing; the original reads guest address 0 there.
bool Matches(const avatarVolumeUnit_s* volume, uint32_t mask) {
  if (volume == nullptr) {
    return false;
  }
  const int32_t type = avatar::avatarVolumeUnitGetType(volume);
  if ((ShiftLeftWord(1, static_cast<uint32_t>(type)) & mask) == 0) {
    return false;
  }
  if (avatar::avatarVolumeUnitGetJoint(volume) == kNoJoint) {
    return false;
  }
  return avatar::avatarVolumeUnitGetUnusable(volume) == 0;
}

// The next volume entry, each its own size; null after an entry of size 0.
const avatarVolumeUnit_s* Step(const avatarVolumeUnit_s* volume) {
  if (volume == nullptr) {
    return nullptr;
  }
  const uint8_t size = avatar::avatarVolumeUnitGetSize(volume);
  return size != 0 ? reinterpret_cast<const avatarVolumeUnit_s*>(reinterpret_cast<const uint8_t*>(volume) + size) : nullptr;
}

// The pose of the avatar's model, null without a model.
anim::animPose_s* PoseOf(const avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar::avatarInstGetModel(avatar);
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// fxNextGenAvatar_meGetNextVolume(avatar, mask, previous): the next volume of a type in mask after previous (from the
// start without one), wrapping round to search the volumes before it; null for none or an empty mask. Natively an
// avatar without a model asset has no volumes; the original reads its count from guest address 0.
const avatarVolumeUnit_s* fxNextGenAvatar_meGetNextVolume(const avatar::avatarInst_s* avatar, uint32_t mask, const avatarVolumeUnit_s* previous) {
  if (mask == 0) {
    return nullptr;
  }
  const db::dbModel_s* model = avatar::avatarInstGetDbModel(avatar);
  const db::dbModelVolumeList_s* list = model != nullptr ? db::dbModelGetVolumeList(model) : nullptr;
  if (list == nullptr) {
    return nullptr;
  }
  const avatarVolumeUnit_s* first = reinterpret_cast<const avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(list));
  const int32_t count = db::dbModelVolumeListGetCount(list);
  const avatarVolumeUnit_s* volume = first;
  int32_t index = 0;
  if (previous != nullptr) {
    if (count > 0) {
      while (volume != previous) {
        volume = Step(volume);
        ++index;
        if (!(index < count)) {
          break;
        }
      }
    }
    volume = Step(volume);
    ++index;
  }
  for (; index < count; ++index) {
    if (Matches(volume, mask)) {
      return volume;
    }
    volume = Step(volume);
  }
  volume = first;
  const int32_t searched = std::min(count, index);
  for (int32_t i = 0; i < searched; ++i) {
    if (Matches(volume, mask)) {
      return volume;
    }
    volume = Step(volume);
  }
  return nullptr;
}
DETIP_NATIVE(sub_82219630, fxNextGenAvatar_meGetNextVolume);

// fxNextGenAvatarGetVolume(avatar, radius, position, mask, iterator): the next volume of the mask after *iterator,
// placed on the posed avatar: its centre and radius, 1. Without one, the avatar's position with radius 1 and the
// iterator reset, 0.
int32_t fxNextGenAvatarGetVolume(avatar::avatarInst_s* avatar, float* radius, ml::mlVec* position, uint32_t mask, Ptr<const avatarVolumeUnit_s>* iterator) {
  const avatarVolumeUnit_s* volume = fxNextGenAvatar_meGetNextVolume(avatar, mask, *iterator);
  if (volume == nullptr) {
    avatar::avatarPosGet(avatar, position);
    *iterator = nullptr;
    *radius = 1.0f;
    return 0;
  }
  *iterator = volume;
  anim::animPose_s* pose = PoseOf(avatar);
  ml::mlVec centre;
  const float transformed = avatar::avatarVolumeUnitSphereTransform(volume, avatar::avatarInstGetMtx(avatar), pose, &centre);
  *position = centre;
  *radius = transformed;
  return 1;
}
DETIP_NATIVE(sub_82219788, fxNextGenAvatarGetVolume);

// fxNextGenAvatarGetLocator(avatar, position, rotation, id, iterator): the next locator with the id after *iterator
// (or the first), placed on the posed avatar: its position and rotation, 1; 0 without one.
int32_t fxNextGenAvatarGetLocator(avatar::avatarInst_s* avatar, ml::mlVec* position, ml::mlRot_s* rotation, uint32_t id, Ptr<const db::dbLocatorUnit_s>* iterator) {
  const db::dbLocatorUnit_s* locator = nullptr;
  db::dbLocator_s* locators = avatar::avatarInstGetLocators(avatar);
  if (iterator != nullptr && *iterator != nullptr && locators != nullptr && db::dbLocatorGetNextUnitWithId(locators, iterator, id) != 0) {
    locator = *iterator;
  } else {
    locator = avatar::avatarModelLocatorGetFirst(avatar, id);
  }
  if (locator == nullptr) {
    return 0;
  }
  const ml::mlMtx44* basis = avatar::avatarInstGetMtx(avatar);
  db::dbLocatorGetPosition(locator, basis, PoseOf(avatar), position);
  anim::animPose_s* pose = PoseOf(avatar);
  ml::mlMtx44 mtx;
  db::dbLocatorGetMtx(locator, basis, pose, &mtx);
  ml::mlMtxBasisGetRot(&mtx, rotation);
  if (iterator != nullptr) {
    *iterator = locator;
  }
  return 1;
}
DETIP_NATIVE(sub_82219840, fxNextGenAvatarGetLocator);

}  // namespace detip::native::fx
