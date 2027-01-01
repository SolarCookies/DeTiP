// entity_avatar_pinata_bifplant_bifpartmanager, native: the plant's bif parts: the collaboration of its part specs that
// the plant's growth stages and pieces are built from.

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"

namespace detip::native::entity {

namespace {

constexpr char kAnimName[] = "aid_anim_pinata_avatar_bifplant";  // 0x8212C574

}  // namespace

// entityAvatarPinataBifPlantBifPartManagerCreateBifComponents(inst, owner): the plant's part collaboration built from
// its stats' bif spec, with its factory (whose stream is owner) and its cleared growth stage groups; without an owner
// the plant takes the factory's count of parts in existence.
void entityAvatarPinataBifPlantBifPartManagerCreateBifComponents(avatar::avatarInst_s* inst, serialise::serialiseStream_s* owner) {
  plant::CreateBifComponents(inst, BifPlantOf(inst), owner, bifplant::Stats(inst)->specAid, kAnimName);
}
DETIP_NATIVE(sub_82307DD0, entityAvatarPinataBifPlantBifPartManagerCreateBifComponents);

}  // namespace detip::native::entity
