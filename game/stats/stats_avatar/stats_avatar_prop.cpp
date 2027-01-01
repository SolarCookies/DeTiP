// stats_avatar_prop, native: a prop's particle emitters.

#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

// stage 1 not verified yet
// statsAvatarPropGetEmitterAid(stats, kind, aid): the emitter aid of a propMode_e (1 the first, 2 and 5 the second)
// (the perimeter stone's appearing and moving emitters) when the prop can be repositioned and that one is set; else
// aid is cleared and the answer is 0.
int32_t statsAvatarPropGetEmitterAid(const statsAvatarProp_s* stats, int32_t kind, uint8_t* aid) {
  const uint8_t* emitter = nullptr;
  if (kind == 1) {
    emitter = stats->perimeterStone.appearingEmitterAid;
  } else if (kind == 2 || kind == 5) {
    emitter = stats->perimeterStone.movingEmitterAid;
  }
  if (emitter != nullptr && stats->_whenOn.canBeRepositioned != 0 && AidIsSet(emitter)) {
    CopyAid(aid, emitter);
    return 1;
  }
  ClearAid(aid);
  return 0;
}
DETIP_NATIVE(sub_8254BC18, statsAvatarPropGetEmitterAid);

}  // namespace detip::native::stats
