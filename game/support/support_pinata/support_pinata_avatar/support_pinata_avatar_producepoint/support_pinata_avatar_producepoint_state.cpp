// support_pinata_avatar_producepoint_state, native: a produce point saved to and restored from its state block (the
// producer's timers and counts, and the game id of the item on each locator), the items found again by their ids.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/scene/scene_misc.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr uint32_t kTagClassAttachedByLocator = 17;
constexpr uint32_t kLocatorAttach = 1;

// The inlined 6 byte game id copy, skipped when both are the same.
void CopyGameId(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  if (dst != src) {
    *dst = *src;
  }
}

}  // namespace

// supportPinataAvatarProducePointStateDump(state, point): the point's producer id, timers and counts saved, and the game
// id of the item on each locator, marked for saving, with its slot.
void supportPinataAvatarProducePointStateDump(supportPinataAvatarProducePointState_s* state, const supportPinataAvatarProducePoint_s* point) {
  CopyGameId(&state->gameId, &point->avatar->objectInstance._id.complete);
  state->delayDuration = point->delayDuration;
  state->delayTimer = point->delayTimer;
  state->activeCount = point->activeCount;
  state->pausedRefCount = point->pausedRefCount;
  state->selfProduce = point->selfProduce;
  state->tag = point->tag;
  if (point->locatorCount <= 0) {
    return;
  }
  supportPinataAvatarProducePointStateItem_s* entry = state->items;
  const supportPinataAvatarProducePt_s* pt = point->points;
  int32_t i = 0;
  do {
    const avatar::avatarInst_s* item = pt->avatar;
    if (item != nullptr) {
      CopyGameId(&entry->id, &item->objectInstance._id.complete);
      game::gameIdCompleteMarkForSave(&entry->id);
      entry->slot = static_cast<uint8_t>(i);
    }
    ++i;
    ++pt;
    ++entry;
  } while (i < point->locatorCount);
}
DETIP_NATIVE(sub_82566C30, supportPinataAvatarProducePointStateDump);

// supportPinataAvatarProducePointStateRestore(point, state): the timers and counts restored and each saved item put back
// in its slot; an item not in the scene yet gets a patch up task that hands it to the point when it arrives.
void supportPinataAvatarProducePointStateRestore(supportPinataAvatarProducePoint_s* point, const supportPinataAvatarProducePointState_s* state) {
  point->delayDuration = state->delayDuration;
  point->delayTimer = state->delayTimer;
  point->activeCount = state->activeCount;
  point->pausedRefCount = state->pausedRefCount;
  point->selfProduce = state->selfProduce;
  point->tag = state->tag;
  if (state->activeCount <= 0) {
    return;
  }
  supportPinataAvatarProducePt_s* points = point->points;
  // The entry index is a byte: it wraps after 255.
  uint32_t i = 0;
  do {
    const supportPinataAvatarProducePointStateItem_s* entry = &state->items[i];
    const uint32_t slot = entry->slot;
    app::appScene_s* scene = app::appSceneGetActiveScene();
    avatar::avatarInst_s* item = scene::sceneSearchFindAvatarFromCompleteId(scene, &entry->id);
    if (item != nullptr) {
      supportPinataAvatarProducePointPutItemInEmptySlot(point, item, slot);
    } else {
      points[slot].task = game::gameIdPatchupAddTask(&entry->id, &points[slot].avatar, &supportPinataAvatarProducePointStatePatchUpProdPointCallback, point);
    }
    i = (i + 1) & 0xFFu;
  } while (static_cast<int32_t>(i) < state->activeCount);
}
DETIP_NATIVE(sub_82566D60, supportPinataAvatarProducePointStateRestore);

// supportPinataAvatarProducePointStatePatchUpProdPointCallback(item, result, point): a restored item that turned up told
// its point is its parent, and attached to the producer when the point attaches its items: by its first locator for an
// avatar of tag class 17, else by its position. Retail quirk: it always uses the first slot's locator.
void supportPinataAvatarProducePointStatePatchUpProdPointCallback(avatar::avatarInst_s* item, [[maybe_unused]] const obj::gameIdComplete_s* result, void* point) {
  auto* produce = static_cast<supportPinataAvatarProducePoint_s*>(point);
  supportPinataMsg_Send_SetParentalProducePoint(item, produce);
  if (produce->useAvatarAttach == 0) {
    return;
  }
  if (item->_pinata.tagClass == kTagClassAttachedByLocator) {
    const db::dbLocatorUnit_s* parentLocator = produce->points[0].locator;
    const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(item, kLocatorAttach);
    avatar::avatarAttachSetWantedAvatarLocatorToParentLocator(item, produce->avatar, locator, parentLocator);
    return;
  }
  avatar::avatarInst_s* parent = produce->avatar;
  const db::dbLocatorUnit_s* parentLocator = produce->points[0].locator;
  if (parent == nullptr || avatar::meAllocAttachStructure(item) == nullptr) {
    return;
  }
  avatar::avatarAttach_s* attach = item->_attach;
  attach->wantedMode = avatar::kAttachModeParentLocator;
  attach->wantedParent = parent;
  attach->flags = 0;
  attach->data.parentLocator = parentLocator;
}
DETIP_NATIVE(sub_82566E40, supportPinataAvatarProducePointStatePatchUpProdPointCallback);

}  // namespace detip::native::support
