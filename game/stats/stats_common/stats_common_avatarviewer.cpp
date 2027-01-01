// stats_common_avatarviewer, native: where an object's avatar viewer stats sit, by the class of its tag.

#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

// The stats of a unit, null without a unit or stats.
const statsCommon_s* UnitStats(const statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The stats of tag, loaded for the moment (the reference meLoadStats adds is dropped again). For a tag without stats
// the original drops a reference at guest address 8 and answers the offset alone; here that is null, untouched.
const statsCommon_s* TagStats(int32_t tag) {
  statsManagerUnit_s* unit = meLoadStats(tag);
  if (unit == nullptr) {
    return nullptr;
  }
  unit->refCount -= 1;
  return unit->common.get();
}

}  // namespace

// statsCommonAvatarViewerGetAvatarViewerStats(object, tag): the statsCommonAvatarViewer_s of the object (an actor's
// from its actor stats, other objects' from their avatar stats), or of tag's stats for the classes that keep it there
// (an accessory's after its bonuses, classes 5 and 6 in their avatar stats). Where the original answers the bare offset
// for missing stats, this answers null.
const statsCommonAvatarViewer_s* statsCommonAvatarViewerGetAvatarViewerStats(const avatar::avatarInst_s* object, int32_t tag) {
  switch (support::supportPinataTagClassify(tag)) {
    case 0:
    case 2: {
      const statsCommon_s* stats = UnitStats(avatar::avatarInstGetActorStatsUnit(object));
      return stats != nullptr ? &StatsAs<statsActorCommon_s>(stats)->avatarViewerOverrides : nullptr;
    }
    case 4: {
      const statsCommon_s* stats = TagStats(tag);
      return stats != nullptr ? &StatsAs<statsAvatarAccessory_s>(stats)->avatarViewerOverrides : nullptr;
    }
    case 5:
    case 6: {
      const statsCommon_s* stats = TagStats(tag);
      return stats != nullptr ? &StatsAs<statsAvatarCommon_s>(stats)->avatarViewerOverrides : nullptr;
    }
    default: {
      const statsCommon_s* stats = UnitStats(avatar::avatarInstGetObjectStatsUnit(object));
      return stats != nullptr ? &StatsAs<statsAvatarCommon_s>(stats)->avatarViewerOverrides : nullptr;
    }
  }
}
DETIP_NATIVE(sub_8254BE90, statsCommonAvatarViewerGetAvatarViewerStats);

}  // namespace detip::native::stats
