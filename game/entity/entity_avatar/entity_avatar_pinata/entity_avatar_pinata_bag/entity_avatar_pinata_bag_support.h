#pragma once

// entity_avatar_pinata_bag_support, native: what the bag's files share: its display, its owner, the marked avatars'
// tints, a tag's stats opened and closed, and its anims.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_pending.h"
#include "game/obj/obj_message.h"
#include "game/stats/stats.h"

namespace detip::native::entity::bag {

using avatar::avatarInst_s;

// The bag kinds and tags the files test.
inline constexpr int32_t kKindFertiliser = 14;
inline constexpr int32_t kTagNone = 1;

// The bag's BagDisplay object (its handle through the UI system's handle manager). Null when the handle has no scene
// (the original never meets that case and would read through it; the native callers pass over a missing display).
inline ui::uiBagDisplay_s* Display(avatarInst_s* inst) {
  ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  return BagDisplay_GetObjectFromHandle(ui::uiXuiHandleManagerGetObj(manager, BagOf(inst)->display));
}

using obj::IsLocal;

inline const obj::objInst_s* CursorObj(const cursor::cursorInst_s* cursor) {
  return reinterpret_cast<const obj::objInst_s*>(cursor);
}

// Whether the bag's owner is this box's.
inline bool OwnerIsLocal(avatarInst_s* inst) {
  return IsLocal(CursorObj(BagOf(inst)->owner));
}

// The cursor marker's tints taken off every marked avatar, and the marked list emptied.
inline void ClearMarkers(avatarInst_s* inst) {
  ds::dsList2_s& markers = BagOf(inst)->markers;
  const auto* end = reinterpret_cast<const Ptr<avatarInst_s>*>(markers.top.get());
  for (auto* entry = reinterpret_cast<const Ptr<avatarInst_s>*>(markers.base.get()); entry < end; ++entry) {
    avatarInst_s* avatar = *entry;
    model::modelInst_s* model = avatar->_model.draw;
    if (model != nullptr) {
      model::modelInstClearPavingLight(model);
    }
  }
  uint8_t* base = markers.base;
  markers.listSize = 0;
  markers.top = base;
}

// A tag's stats: its unit opened, its record (of the tag's kind, StatsData<Kind>), and the unit let go again (the
// unit's use count back down).
template <typename Kind = stats::statsCommon_s>
inline const Kind* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? stats::StatsAs<Kind>(unit->common.get()) : nullptr;
}

inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

using avatar::PlayAnim;

// The word a guest address stood in, for the native definitions that still type a pointer parameter as a word.
// Consolidation retypes them; until then the pointer is passed as the guest passed it.
inline uint32_t AddressWord(const void* pointer) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

}  // namespace detip::native::entity::bag
