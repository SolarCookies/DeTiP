// entity_avatar_pinata_spade_target, native: what the spade aims at: its target and its position, the hidden item
// nearest that position, and the search for an avatar near it.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The partition's lists the search walks, and the iteration slots it has.
constexpr uint32_t kPartitionListAvatars = 1;
constexpr uint32_t kPartitionSlots = 3;

// What the search for an avatar near the target position hands its callback: the spade, the marker's reach and
// whether one was found.
struct SpadeTargetSearch_s {
  avatarInst_s* spade;
  float radius;
  int32_t found;
};

}  // namespace

// entityAvatarPinataSpadeSetTarget(spade, target, pos): a new target (none while preparing on the ground, modes 22 to
// 27) and its position; in the modes that act on a target (4, 5, 7, 13 to 15) the hit is prepared on it and, unless an
// action is being prepared, the context switched to it; in the others the preparation is dropped. Returns whether the
// target changed.
uint32_t entityAvatarPinataSpadeSetTarget(avatarInst_s* spade, avatarInst_s* target, const ml::mlVec* pos) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const int32_t mode = part->mode;
  if (mode >= kSpadeModePondPrep && mode <= kSpadeModeFillPrepEnd && target != nullptr) {
    return 0;
  }
  if (part->target.get() == target) {
    return 0;
  }
  part->target = target;
  entityAvatarPinataSpadeSetTargetPosEx(spade, pos, 1u);
  switch (static_cast<uint32_t>(part->mode)) {
    case 4: case 5: case 7: case 13: case 14: case 15:
      part->hitPrep.target = part->target;
      if (part->preppingForAction == 0) {
        entityAvatarPinataSpade_meDoNewTargetContextSwitch(spade, target, pos);
      }
      return 1;
    default:
      part->preppingForAction = 0;
      return 1;
  }
}
DETIP_NATIVE(sub_8236BEC8, entityAvatarPinataSpadeSetTarget);

// entityAvatarPinataSpadeSetTargetPosEx(spade, pos, force): a new target position (when it moved, or forced): outside
// mode 28 the nearest of the garden's hidden items within the dig radius is found (its nearness and position kept, and
// given to the extra part); in the area mode the blade shows the area's ground (the cursor's look following a change)
// and the area abilities are checked. Then an avatar near is searched for and the abilities set.
void entityAvatarPinataSpadeSetTargetPosEx(avatarInst_s* spade, const ml::mlVec* pos, uint32_t force) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  ml::mlVec* targetPos = &part->targetPos;
  if (ml::mlNetVecIsNear(pos, targetPos, spade->scene) != 0 && force == 0) {
    return;
  }
  *targetPos = *pos;
  garden::gardenMain_s* garden = Garden(spade);
  if (garden != nullptr && part->mode != kSpadeModeErect) {
    garden::gardenHiddenItems_s* hidden = garden::gardenMainGetHiddenItems(garden);
    const garden::gardenHiddenItemsItem_s* items = garden::gardenHiddenItemsGetItems(hidden);
    ml::mlVec* itemPos = &part->hiddenItem.pos;
    float nearness = 0.0f;
    if (items != nullptr) {
      const float radius = garden::gardenHiddenItemsGetDigRadius(hidden);
      float distance = 0.0f;
      // garden_access.h's gardenHiddenItems_s is the garden's gardenHiddenItemsWorkspace_s under another name.
      const int32_t index = garden::meGetNearestHiddenItemIndex(reinterpret_cast<const garden::gardenHiddenItemsWorkspace_s*>(hidden), pos, radius, &distance);
      if (index != -1) {
        const ml::mlVec* item = garden::gardenHiddenItemsItemGetPos(items, index);
        nearness = 1.0f - distance / radius;
        *itemPos = *item;
      } else {
        *itemPos = {};
      }
    }
    avatarInst_s* extra = part->parts.extra.avatar;
    part->hiddenItem.nearness = nearness;
    if (extra != nullptr) {
      entityAvatarPinataSpadePartInst_s* extraPart = SpadePartOf(extra);
      extraPart->hiddenItemNearness = nearness;
      extraPart->hiddenItemPos = *itemPos;
    }
  }
  if (part->mode == kSpadeModeArea && part->parentCursor.get() != nullptr) {
    uint32_t measured = 0;
    const float fill = BladeFill(cursor::cursorAreaGetSize(cursor::cursorInstGetArea(part->parentCursor), targetPos, &measured));
    if (entityAvatarPinataSpadeUpdateBlade(spade, fill, 0u) != 0) {
      SetCursorAppearance(part->parentCursor);
    }
    entityAvatarPinataSpadeUpdateAbilities(spade, 0u);
  }
  entityAvatarPinataSpadeFindTarget(spade);
  entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 0u);
}
DETIP_NATIVE(sub_8236BB68, entityAvatarPinataSpadeSetTargetPosEx);

// entityAvatarPinataSpadeFindTarget(spade) (name proposed): with a cursor, in the area mode or without a target, the
// scene's partition searched around the target position (the reach of the marker's active token) for an avatar the
// spade could reach, in one of the partition's three iteration slots (the first free, else the first); nearbyAvatar
// says whether one was found.
void entityAvatarPinataSpadeFindTarget(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  app::appScene_s* scene = spade->scene;
  if (scene == nullptr || part->parentCursor.get() == nullptr || (part->mode != kSpadeModeArea && part->target.get() != nullptr)) {
    part->nearbyAvatar = 0;
    return;
  }
  scene::scenePartitionCubeWorkspace_s* partition = &scene->partition;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < kPartitionSlots; ++i) {
    if (partition->_common.isLocked[i] == 0) {
      partition->_common.isLocked[i] = 1;
      slot = i;
      break;
    }
  }
  SpadeTargetSearch_s search{};
  search.spade = spade;
  search.found = 0;
  const avatarInst_s* token = cursor::cursorMarkerGetActiveToken(cursor::cursorInstGetMarker(part->parentCursor));
  const float radius = entity::CursorAvatarOf(token)->size.current;
  search.radius = radius;
  const ml::mlVec* pos = &part->targetPos;
  ml::mlIntVec_s first;
  ml::mlIntVec_s second;
  scene::scenePartition_meCalculateCubeMinMax(partition, pos, pos, radius, &first, &second);
  scene::scenePartition_meCommonIterator(partition, &first, &second, kPartitionListAvatars, entityAvatarPinataSpadeConsiderTarget, slot, &search);
  partition->_common.isLocked[slot] = 0;
  part->nearbyAvatar = search.found;
}
DETIP_NATIVE(sub_8236CE40, entityAvatarPinataSpadeFindTarget);

// entityAvatarPinataSpadeConsiderTarget(entry, search) (name proposed): the partition iterator's callback: an avatar
// whose interact radius (plus half the search's reach) takes in the spade's target position, and that is none of the
// cursor marker's avatars, the spade, its parts or of class 3, is found. Returns 1 to go on searching.
int32_t entityAvatarPinataSpadeConsiderTarget(scene::scenePartitionInst_s* entry, void* context) {
  auto* search = static_cast<SpadeTargetSearch_s*>(context);
  avatarInst_s* avatar = static_cast<avatarInst_s*>(entry->object.get());
  ml::mlVec pos;
  float radius = 0.0f;
  if (support::supportPinataAvatarGetInteractPosAndRadius(avatar, &pos, &radius, 0u) != 0) {
    avatarInst_s* spade = search->spade;
    const entityAvatarPinataSpadeInst_s* part = Spade(spade);
    const float reach = search->radius * 0.5f + radius;
    const float distance = DistanceXZ(pos, part->targetPos);
    if (distance < reach) {
      cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(part->parentCursor);
      const bool excluded = avatar == marker->tokens[1] || avatar == marker->tokens[0] || avatar == spade || avatar == part->parts.head.avatar.get() || avatar == part->parts.handle.avatar.get() || avatar == part->parts.extra.avatar.get() || avatar->_pinata.tagClass == 3u;
      if (!excluded) {
        search->found = 1;
      }
    }
  }
  return search->found == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8236CF48, entityAvatarPinataSpadeConsiderTarget);

}  // namespace detip::native::entity
