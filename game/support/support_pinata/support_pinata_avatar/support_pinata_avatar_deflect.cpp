// support_pinata_avatar_deflect, native: the deflection mask of an avatar, repaired from its solid volumes.

#include <cstdint>

#include "core/native.h"
#include "game/db/db.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kVolumeSolid = 0x4;  // the surface mask of a solid volume

}  // namespace

// supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar): an avatar without a deflection mask whose volume
// units include a solid one gets the solid mask (4). Nonzero when the mask was set. The units are walked by the size
// byte each keeps, up to the count at the head of the list; a zero size ends the walk.
uint32_t supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar::avatarInst_s* avatar) {
  if (avatar->_deflect.surfaceMask != 0) {
    return 0;
  }
  const db::dbModel_s* model = avatar->_model.model.get();
  if (model == nullptr) {
    return 0;
  }
  const db::dbModelVolumeList_s* list = db::dbModelGetVolumeList(model);
  if (list == nullptr) {
    return 0;
  }
  const int32_t count = db::dbModelVolumeListGetCount(list);
  const avatar::avatarVolumeUnit_s* unit = reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::dbModelVolumeListGetFirst(list));
  uint32_t flags = 0;
  for (int32_t i = 0; i < count && unit != nullptr; ++i) {
    flags |= unit->surfaceMask;
    unit = NextVolumeUnit(unit);
  }
  if ((flags & kVolumeSolid) == 0) {
    return 0;
  }
  avatar->_deflect.surfaceMask = kVolumeSolid;
  return 1;
}
DETIP_NATIVE(sub_82560890, supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols);

}  // namespace detip::native::support
