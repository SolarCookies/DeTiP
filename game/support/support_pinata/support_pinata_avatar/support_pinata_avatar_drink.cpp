// support_pinata_avatar_drink, native: the drink sources an avatar offers the animals (one scene food source per drink
// locator of its model): made, removed, switched off, and the closest one found.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kFarAway = std::bit_cast<float>(0x47C34F80u);  // 99999.0, 0x821616C4

constexpr uint16_t kLocatorDrink = 283;
constexpr uint32_t kFoodSourceDrink = 9;

// The drink list's blocks (a food source each) and the blocks it grows by.
using DrinkSlot = Ptr<scene::scenePinataFoodSource_s>;
constexpr int32_t kDrinkListGrowth = 2;

// A food source counts for the closest search when it is set and enabled.
bool IsActive(const scene::scenePinataFoodSource_s* source) {
  return source != nullptr && (source->flags & scene::kFoodSourceEnabled) != 0;
}

DrinkSlot* SlotAt(uint8_t* entry) {
  return reinterpret_cast<DrinkSlot*>(entry);
}

}  // namespace

// supportPinataAvatarDrinkGenerateDrinkSources(avatar): a food source of type 9 inserted at every drink locator of the
// avatar's model (at the position the current level of detail's pose gives it), each kept in the juice's drink source
// list, which is made on the first one (with room for 2) and grown as dsListInsert does.
void supportPinataAvatarDrinkGenerateDrinkSources(avatar::avatarInst_s* avatar) {
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  ml::mlVec pos;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  Ptr<ds::dsList_s> list = juice->drinkSourceList;
  for (;;) {
    const db::dbLocator_s* locators = avatar->_model.locators.get();
    if (locators == nullptr || db::dbLocatorGetNextUnitWithId(locators, &unit, kLocatorDrink) == 0) {
      break;
    }
    if (list == nullptr) {
      list = ds::dsListAllocX(sizeof(DrinkSlot), kDrinkListGrowth);
    }
    DrinkSlot* slot = static_cast<DrinkSlot*>(ds::dsListInsert(&list));
    // The model's pose in the active scene's pose buffer (glModelGetPose, inlined by the original).
    db::dbLocatorGetPosition(unit.get(), &avatar->_mtx.basis, ModelPose(avatar), &pos);
    scene::scenePinataFoodSourceWorkspace_s* sources = scene::scenePinataGetFoodSources(app::appSceneGetPinata(avatar->scene.get()));
    *slot = scene::scenePinataFoodSourceInsert(sources, avatar, avatar, &pos, kFoodSourceDrink, 1);
  }
  if (list != nullptr) {
    juice->drinkSourceList = list;
  }
}
DETIP_NATIVE(sub_82560928, supportPinataAvatarDrinkGenerateDrinkSources);

// supportPinataAvatarDrinkRemoveDrinkSources(avatar): every drink source removed from the scene and the list freed.
// The juice keeps the freed list's address.
void supportPinataAvatarDrinkRemoveDrinkSources(avatar::avatarInst_s* avatar) {
  ds::dsList_s* list = JuiceOf(avatar)->drinkSourceList.get();
  if (list == nullptr) {
    return;
  }
  uint8_t* end = list->top.get();
  for (uint8_t* entry = list->base.get(); entry < end; entry += sizeof(DrinkSlot)) {
    DrinkSlot* slot = SlotAt(entry);
    if (*slot != nullptr) {
      scene::scenePinataFoodSourceRemove(slot->get());
      *slot = nullptr;
    }
  }
  gl::glMemFree(list);
}
DETIP_NATIVE(sub_82560AD0, supportPinataAvatarDrinkRemoveDrinkSources);

// supportPinataAvatarDrinkDisableDrinkSources(avatar): every enabled drink source switched off, in its flags and in the
// scene's partition.
void supportPinataAvatarDrinkDisableDrinkSources(avatar::avatarInst_s* avatar) {
  ds::dsList_s* list = JuiceOf(avatar)->drinkSourceList.get();
  if (list == nullptr) {
    return;
  }
  uint8_t* end = list->top.get();
  for (uint8_t* entry = list->base.get(); entry < end; entry += sizeof(DrinkSlot)) {
    scene::scenePinataFoodSource_s* source = SlotAt(entry)->get();
    if (!IsActive(source)) {
      continue;
    }
    app::appScene_s* scene = source->manager->scene.get();
    source->flags &= ~scene::kFoodSourceEnabled;
    scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartition(scene), &source->partition, &source->partition.occupiedMin, &source->partition.occupiedMax);
  }
}
DETIP_NATIVE(sub_82560B38, supportPinataAvatarDrinkDisableDrinkSources);

// supportPinataAvatarDrinkGetClosestDrinkSourceFromAvatar(avatar, owner): the owner's enabled drink source closest to
// the avatar (nearer than 99999 squared units), null when there is none.
scene::scenePinataFoodSource_s* supportPinataAvatarDrinkGetClosestDrinkSourceFromAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* owner) {
  scene::scenePinataFoodSource_s* best = nullptr;
  float bestDistance = kFarAway;
  ds::dsList_s* list = JuiceOf(owner)->drinkSourceList.get();
  if (list == nullptr) {
    return nullptr;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  // The original walks the list four at a time while it can, then one at a time; the order is the list's either way.
  uint8_t* end = list->top.get();
  for (uint8_t* entry = list->base.get(); entry < end; entry += sizeof(DrinkSlot)) {
    scene::scenePinataFoodSource_s* source = SlotAt(entry)->get();
    if (!IsActive(source)) {
      continue;
    }
    const ml::mlVec& at = source->partition.cylinder.base;
    const float distance = DistanceSq(at, pos);
    if (distance < bestDistance) {
      bestDistance = distance;
      best = source;
    }
  }
  return best;
}
DETIP_NATIVE(sub_82560BD8, supportPinataAvatarDrinkGetClosestDrinkSourceFromAvatar);

}  // namespace detip::native::support
