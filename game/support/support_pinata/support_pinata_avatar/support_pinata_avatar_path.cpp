// support_pinata_avatar_path, native: an avatar placed on a path: the diggable surface levelled under its path volumes,
// and whether its guard volumes are clear of other avatars.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kVolumePath = 0x200000;  // the volume units of a path (and the avatar's volume mask bit that it has guard volumes)
constexpr uint32_t kHitStaticFlags = 0x200006;

// The brush that levels the ground: flat (no height or depth), mode 3, smoothed, locked.
constexpr uint32_t kBrushMode = 3;

const avatar::avatarVolumeUnit_s* FirstPathVolume(avatar::avatarInst_s* avatar) {
  return avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumePath, 0, 0xFFFFFFFFu, 1);
}

// A volume unit transformed by the avatar's matrix into the sphere at `sphere`: its radius.
float TransformVolume(avatar::avatarInst_s* avatar, const avatar::avatarVolumeUnit_s* unit, ml::mlVec* sphere) {
  return SphereTransform(unit, &avatar->_mtx.basis, avatar::avatarModelGetPose(avatar), sphere);
}

}  // namespace

// supportPinataAvatarPathLevelDiggableSurface(avatar): the diggable surface under the avatar levelled by a flat brush
// at every one of its path volumes.
void supportPinataAvatarPathLevelDiggableSurface(avatar::avatarInst_s* avatar) {
  diggablesurface::diggablesurfaceInst_s* surface = DiggableSurfaceOfGarden(entity::avatar_support::PinataAvatarOf(avatar)->juice.garden);
  const avatar::avatarVolumeUnit_s* unit = FirstPathVolume(avatar);
  while (unit != nullptr) {
    ml::mlVec sphere;
    const float radius = TransformVolume(avatar, unit, &sphere);
    diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &sphere, radius, 0.0f, 0.0f, kBrushMode, 1, 0, 0, 1, 1);
    unit = NextVolumeMatching(avatar, unit, kVolumePath);
  }
}
DETIP_NATIVE(sub_82565828, supportPinataAvatarPathLevelDiggableSurface);

// supportPinataAvatarPathHandleCanBePlacedMsg(avatar, msg, extra): whether the avatar can be placed where the message
// asks: its targets must be clear and its guard volumes free of all but the avatars to ignore (the message's list, or
// none, and extra). When it cannot, the message is marked refused (refused 1, placeable and first cleared). 1 when it
// can.
uint32_t supportPinataAvatarPathHandleCanBePlacedMsg(avatar::avatarInst_s* avatar, obj::objMsg_s* msg, avatar::avatarInst_s* extra) {
  auto* placed = reinterpret_cast<supportPinataAvatarCanBePlacedMsg_s*>(msg);
  uint32_t result = 1;
  const Ptr<ds::dsHandleUnit_s>* group = pinataavatar::pinataavatarInstGetTargetGroup(avatar);
  if (*group != nullptr) {
    const supportPinataTargetHandle_s targets = *group;
    if (supportPinataTargetCheckTargetsAreClear(avatar->scene, &targets) == 0) {
      result = 0;
    }
  }
  ds::dsList2_s ignore;
  if (placed->ignore != nullptr) {
    ds::dsList2Clone(placed->ignore, &ignore, 1);
  } else {
    ds::dsList2ConstructX(&ignore, sizeof(Ptr<avatar::avatarInst_s>), 1, 0);
  }
  const Ptr<avatar::avatarInst_s> extraSlot = extra;
  ds::dsList2InsertAndSetBlock(&ignore, &extraSlot);
  const uint32_t clear = supportPinataAvatarPathAreGuardVolumesClear(avatar, placed->blockers, &ignore);
  ds::dsList2Destruct(&ignore);
  if (clear == 0) {
    result = 0;
  } else if (result != 0) {
    return result;
  }
  placed->placeable = 0;
  placed->first = 0;
  placed->refused = 1;
  return result;
}
DETIP_NATIVE(sub_82565928, supportPinataAvatarPathHandleCanBePlacedMsg);

// supportPinataAvatarPathAreGuardVolumesClear(avatar, blockers, ignore): 1 when no avatar but the ignored ones (ignore, a
// list of avatars, and the avatar itself) is in the avatar's guard volumes; avatars in state 0 and house blocks that
// may be ignored do not count. Each blocker found is added to the blockers list; without that list the first blocker
// ends the search. An avatar without guard volumes is always clear.
uint32_t supportPinataAvatarPathAreGuardVolumesClear(avatar::avatarInst_s* avatar, ds::dsList2_s* blockers, const ds::dsList2_s* ignore) {
  if ((avatar->_volume.allUnitsMask & kVolumePath) == 0) {
    return 1;
  }
  uint32_t result = 1;
  uint32_t stop = 0;
  scene::sceneObjHitWorkspace_s* hits = LockHits(avatar);
  IgnoreInHits(hits, avatar);
  if (ignore != nullptr) {
    const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(ignore->top.get());
    for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(ignore->base.get()); entry < end; ++entry) {
      IgnoreInHits(hits, *entry);
    }
  }
  const avatar::avatarVolumeUnit_s* unit = FirstPathVolume(avatar);
  while (unit != nullptr && stop == 0) {
    ml::mlVec sphere;
    const float radius = TransformVolume(avatar, unit, &sphere);
    const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, &sphere, radius, kHitStaticFlags);
    for (int32_t i = 0; i < count; ++i) {
      const Ptr<avatar::avatarInst_s> found = hits->contacts[i].avatar;
      if (found->_pinata.tagClass == 0 || supportPinataHouseBlockCanIgnoreAvatarWhenBeingPlaced(found) != 0) {
        continue;
      }
      result = 0;
      if (blockers == nullptr) {
        stop = 1;
        break;
      }
      ds::dsList2InsertAndSetBlock(blockers, &found);
    }
    unit = NextVolumeMatching(avatar, unit, kVolumePath);
  }
  scene::sceneObjHitUnlock(hits);
  return result;
}
DETIP_NATIVE(sub_825659F8, supportPinataAvatarPathAreGuardVolumesClear);

}  // namespace detip::native::support
