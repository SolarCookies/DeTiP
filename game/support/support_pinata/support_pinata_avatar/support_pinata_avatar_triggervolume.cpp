// support_pinata_avatar_triggervolume, native: whether an avatar's trigger volumes are clear of other avatars (of the
// given tags, or of any kind).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kVolumeTrigger = 0x20;  // the surface mask bit of a trigger volume
constexpr uint32_t kHitMaskAvatars = 4;

}  // namespace

// supportPinataAvatarTriggerVolumeIsEmpty(avatar, tags): 1 when no avatar is in any of the avatar's trigger volumes
// (with a tag group list, none with one of its tags), 0 otherwise or when the avatar has no volumes. The avatar itself
// and the scene's diggable surface are left out of the tests.
uint32_t supportPinataAvatarTriggerVolumeIsEmpty(avatar::avatarInst_s* avatar, const ds::dsList2_s* tags) {
  uint32_t empty = 1;
  scene::sceneObjHitWorkspace_s* hits = nullptr;
  avatar::avatarInst_s* surface = scene::sceneMainGetDiggableSurfaceAvatar(avatar->scene);
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return 0;
  }
  const avatar::avatarVolumeUnit_s* unit = FirstVolumeUnit(model);
  if (unit == nullptr) {
    return 0;
  }
  while (empty != 0) {
    if ((unit->surfaceMask & kVolumeTrigger) != 0) {
      if (hits == nullptr) {
        hits = LockHits(avatar);
        IgnoreInHits(hits, avatar);
        IgnoreInHits(hits, surface);
      }
      ml::mlVec centre;
      const float radius = SphereTransform(unit, &avatar->_mtx.basis, avatar::avatarModelGetPose(avatar), &centre);
      const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, &centre, radius, kHitMaskAvatars);
      if (count > 0) {
        if (tags == nullptr) {
          empty = 0;
        } else {
          const auto* top = reinterpret_cast<const supportPinataTagGroupEntry_s*>(tags->top.get());
          for (const auto* entry = reinterpret_cast<const supportPinataTagGroupEntry_s*>(tags->base.get()); entry < top && empty != 0; ++entry) {
            const int32_t tag = entry->value;
            for (int32_t i = 0; i < count && empty != 0; ++i) {
              if (hits->contacts[i].avatar->_pinata.tag == tag) {
                empty = 0;
              }
            }
          }
        }
      }
    }
    unit = NextVolumeUnit(unit);
    if (unit == nullptr) {
      break;
    }
  }
  if (hits != nullptr) {
    scene::sceneObjHitUnlock(hits);
  }
  return empty;
}
DETIP_NATIVE(sub_8256EFA8, supportPinataAvatarTriggerVolumeIsEmpty);

}  // namespace detip::native::support
