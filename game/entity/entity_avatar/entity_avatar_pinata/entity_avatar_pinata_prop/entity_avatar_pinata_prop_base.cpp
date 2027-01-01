// entity_avatar_pinata_prop_base, native: a garden prop's base: the avatar it stands on (by its base and standing
// locators), found, attached to and followed.

#include <cstdint>

#include "core/native.h"
#include "game/cheats/cheats_garden.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr uint32_t kLocatorBase = 32;    // the locator a prop sits on its base by
constexpr uint32_t kLocatorStands = 4;   // the locator a prop stands on its base by
constexpr int32_t kTagClassBase = 27;    // the pinata class the bases share
constexpr float kBaseSearch = 50.0f;     // 0x820E74D0 +28: the distance a base is looked for in
constexpr scene::scenePinataSearchFlags_s kSearchBases = {0, 0, 0};  // 0x820DA08C

// The avatar on top of a prop's base: the last of those standing on it, or the base itself.
avatarInst_s* TopOfBase(avatarInst_s* base) {
  const ds::dsList2_s& stack = PropOf(base)->avatarStack;
  if (stack.top.get() != stack.base.get()) {
    return *reinterpret_cast<const Ptr<avatarInst_s>*>(stack.top.get() - stack.blockSize);
  }
  return base;
}

// The world position of an avatar's locator: its matrix copied to `mtx` and its drawn model's pose, if any.
void LocatorPosition(avatarInst_s* avatar, const db::dbLocatorUnit_s* locator, ml::mlMtx44* mtx, ml::mlVec* out) {
  if (&avatar->_mtx.basis != mtx) {
    *mtx = avatar->_mtx.basis;
  }
  model::modelInst_s* model = avatar->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  db::dbLocatorGetPosition(locator, mtx, pose, out);
}

// Whether an avatar can be a base: it has a base locator and a juice whose word at +28 (the native juice's owner) is 0.
bool IsValidBase(avatarInst_s* avatar) {
  if (entityAvatarPinataProp_meGetFirstLocatorUnit(avatar, kLocatorBase) == nullptr) {
    return false;
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  return juice != nullptr && juice->owner == 0;
}

}  // namespace

// entityAvatarPinataPropSetBase(prop, base, attach): a new base (null for none) if it can be one (it has a base locator
// and stands on the floor), attached to at once when asked. Returns 0 for a base it cannot have, else 1.
uint32_t entityAvatarPinataPropSetBase(avatarInst_s* prop, avatarInst_s* base, int32_t attach) {
  if (base != nullptr && !IsValidBase(base)) {
    return 0;
  }
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (base != part->baseAvatar.get()) {
    part->baseAvatar = base;
    part->baseAvatarChanged = 1;
  }
  if (attach != 0) {
    entityAvatarPinataProp_meAttachToBase(prop);
  }
  return 1;
}
DETIP_NATIVE(sub_82356C78, entityAvatarPinataPropSetBase);

// meSearchIsAvatarValidBase(context, avatar): whether an avatar can be a prop's base: it has a base locator and stands
// on the floor.
int32_t meSearchIsAvatarValidBase([[maybe_unused]] void* context, avatarInst_s* avatar) {
  return IsValidBase(avatar) ? 1 : 0;
}
DETIP_NATIVE(sub_82359978, meSearchIsAvatarValidBase);

// entityAvatarPinataProp_meGetFirstLocatorUnit(avatar, id): the first locator of the avatar's model with the id, null
// for none.
const db::dbLocatorUnit_s* entityAvatarPinataProp_meGetFirstLocatorUnit(avatarInst_s* avatar, uint32_t id) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return nullptr;
  }
  const db::dbLocator_s* locators = model->runtime->locators;
  if (locators == nullptr) {
    return nullptr;
  }
  const db::dbLocatorUnit_s* unit = db::LocatorUnits(locators);
  const db::dbLocatorUnit_s* end = unit + locators->numLocators;
  for (; unit < end; ++unit) {
    if (unit->id == (id & 0xFFFFu)) {
      return unit;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_823599E0, entityAvatarPinataProp_meGetFirstLocatorUnit);

// entityAvatarPinataProp_meGetMovePosRot(prop, pos, outPos, rot, outRot, keep): a prop on a base (unless `keep`) moves
// with the avatar on top of it: outPos is its position moved by the gap between the top's base locator (32) and its
// own standing locator (4). Returns 1, or 0 without a base or either locator.
uint32_t entityAvatarPinataProp_meGetMovePosRot(avatarInst_s* prop, [[maybe_unused]] const ml::mlVec* pos, ml::mlVec* outPos, [[maybe_unused]] const ml::mlRot_s* rot, [[maybe_unused]] ml::mlRot_s* outRot, uint32_t keep) {
  avatarInst_s* base = PropOf(prop)->baseAvatar;
  if (base == nullptr || keep != 0) {
    return 0;
  }
  avatarInst_s* top = TopOfBase(base);
  if (top == nullptr) {
    return 0;
  }
  const db::dbLocatorUnit_s* topLocator = entityAvatarPinataProp_meGetFirstLocatorUnit(top, kLocatorBase);
  const db::dbLocatorUnit_s* ownLocator = entityAvatarPinataProp_meGetFirstLocatorUnit(prop, kLocatorStands);
  if (topLocator == nullptr || ownLocator == nullptr) {
    return 0;
  }
  ml::mlVec topPos;
  ml::mlVec ownPos;
  ml::mlVec here;
  ml::mlMtx44 mtx;
  LocatorPosition(top, topLocator, &mtx, &topPos);
  LocatorPosition(prop, ownLocator, &mtx, &ownPos);
  avatar::avatarPosGet(prop, &here);
  *outPos = topPos - ownPos + here;
  return 1;
}
DETIP_NATIVE(sub_82359A40, entityAvatarPinataProp_meGetMovePosRot);

// entityAvatarPinataProp_meAttachToBase(prop): a prop without a base looks for one (a valid base of class 27 within
// 50); then it is attached by its standing locator (4) to the base locator (32) of the avatar on top of the base, put
// in the scene's attachments, added to the base's stack and given the base.
void entityAvatarPinataProp_meAttachToBase(avatarInst_s* prop) {
  cheats::cheatsTotemPolePropAttached(prop);  // native only: the cheat All Totems (game/cheats)
  avatarInst_s* base = PropOf(prop)->baseAvatar;
  if (base == nullptr) {
    const int32_t tagClass = kTagClassBase;
    float distance = 0.0f;
    base = scene::meFindClose(prop->scene, prop, nullptr, 0u, scene::meMatchPinataClass, &tagClass, &kSearchBases, 0u, kBaseSearch, &distance, 1u, meSearchIsAvatarValidBase, prop, nullptr);
    if (base == nullptr) {
      return;
    }
  }
  avatarInst_s* top = TopOfBase(base);
  if (top == nullptr) {
    return;
  }
  const db::dbLocatorUnit_s* baseLocator = entityAvatarPinataProp_meGetFirstLocatorUnit(top, kLocatorBase);
  const db::dbLocatorUnit_s* ownLocator = entityAvatarPinataProp_meGetFirstLocatorUnit(prop, kLocatorStands);
  if (baseLocator == nullptr || ownLocator == nullptr) {
    return;
  }
  // The original passes a fifth argument (0), which the native definition does not take.
  avatar::avatarAttachSetWantedAvatarLocatorToParentLocator(prop, top, ownLocator, baseLocator);
  avatar::avatarAttachSceneInsert(prop);
  *static_cast<Ptr<avatarInst_s>*>(ds::dsList2Insert(&PropOf(base)->avatarStack)) = prop;
  entityAvatarPinataPropSetBase(prop, base, 0);
}
DETIP_NATIVE(sub_82359848, entityAvatarPinataProp_meAttachToBase);

ds::dsList2_s* entityAvatarPinataTotemPoleGetHeads(avatar::avatarInst_s* pole) {
  return &PropOf(pole)->avatarStack;
}

}  // namespace detip::native::entity
