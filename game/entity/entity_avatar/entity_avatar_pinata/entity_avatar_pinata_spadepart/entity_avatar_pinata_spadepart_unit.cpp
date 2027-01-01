// entity_avatar_pinata_spadepart_unit, native: a part unit of the spade (head, handle or extra): the avatar made for it
// from its stats, attached to the spade's locator 17 or to the spade itself, its removal and its save.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart_pending.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

// The part's model switch the stats may turn on, and the spade's locator a part hangs on.
constexpr uint32_t kSwitchPart = 17;
constexpr uint32_t kLocatorPart = 17;

// A part's stats record (its unit's data), null for no unit.
const stats::statsAvatarSpadePart_s* PartStats(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarSpadePart_s>(unit->common.get()) : nullptr;
}

}  // namespace

// entityAvatarPinataSpadePartUnitKill(unit): the unit's avatar taken out of its scene (unless it is already on its way
// out, in the scene's delete list) and the unit cleared.
void entityAvatarPinataSpadePartUnitKill(entityAvatarPinataSpadePartUnit_s* unit) {
  avatarInst_s* avatar = unit->avatar;
  if (avatar != nullptr && avatar->deleteListNode.prevPtr.get() == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  unit->level = 0;
  unit->avatar = nullptr;
  unit->locator = nullptr;
  unit->attachToLocator = 0;
}
DETIP_NATIVE(sub_8236E018, entityAvatarPinataSpadePartUnitKill);

// entityAvatarPinataSpadePartUnitSetPart(unit, spade, tag): for a usable tag, the part's avatar made in the spade's
// scene with its level from the stats (its part switch on when the stats say), and attached to the spade's locator 17
// or, without one in the stats, to the spade's basis.
void entityAvatarPinataSpadePartUnitSetPart(entityAvatarPinataSpadePartUnit_s* unit, avatarInst_s* spade, int32_t tag) {
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  stats::statsManagerUnit_s* statsUnit = stats::meLoadStats(tag);
  const stats::statsAvatarSpadePart_s* stats = PartStats(statsUnit);
  unit->level = stats->level;
  avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneral(spade->scene, nullptr, nullptr, 1.0f, tag, 0.0f, 0u);
  unit->avatar = avatar;
  if (stats->type == 1) {
    avatar::avatarModelSetSwitchState(avatar, kSwitchPart, 1u);
  }
  const int32_t toLocator = stats->attachToLocator;
  unit->attachToLocator = toLocator;
  if (toLocator != 0) {
    const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(spade, kLocatorPart);
    avatarInst_s* part = unit->avatar;
    unit->locator = locator;
    if (avatar::meAllocAttachStructure(part) != nullptr) {
      avatar::avatarAttach_s* attach = part->_attach;
      attach->wantedMode = avatar::kAttachModeParentLocator;
      attach->wantedParent = spade;
      attach->flags = 0;
      attach->data.parentLocator = locator;
    }
  } else {
    avatarInst_s* part = unit->avatar;
    if (avatar::meAllocAttachStructure(part) != nullptr) {
      avatar::avatarAttach_s* attach = part->_attach;
      attach->wantedMode = avatar::kAttachModeParentBasis;
      attach->wantedParent = spade;
      attach->flags = avatar::kAttachFlagKeepScale;
    }
  }
  --statsUnit->refCount;  // statsManagerClose, inlined
}
DETIP_NATIVE(sub_8236E088, entityAvatarPinataSpadePartUnitSetPart);

// entityAvatarPinataSpadePartUnit_Serialise(stream, unit): a spade part unit (16 bytes on the guest): avatar, level,
// attachToLocator, locator.
int32_t entityAvatarPinataSpadePartUnit_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataSpadePartUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataSpadePartUnit_s)));
  RWPointer(stream, &unit->avatar, "avatar");
  RWInt(stream, &unit->level, "level");
  RWBool(stream, &unit->attachToLocator, "attachToLocator");
  RWPointer(stream, &unit->locator, "locator");
  return 1;
}
DETIP_NATIVE(sub_8236E1C0, entityAvatarPinataSpadePartUnit_Serialise);

}  // namespace detip::native::entity
