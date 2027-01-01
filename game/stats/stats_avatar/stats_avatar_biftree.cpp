// stats_avatar_biftree, native: a tree's spec aid and the chance tables of its drops.

#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

// stage 1 not verified yet
// statsAvatarBifTreeRollChance(table, low, high, key, index) (name proposed): a binary search of the table of
// (key, chance) rows for key from index between low and high, then a roll: 1 when the random float falls below the
// key's chance. A key that is not in the table never ends the search (the original's loop has no way out).
int32_t statsAvatarBifTreeRollChance(const statsAvatarBifTreeChance_s* table, int32_t low, int32_t high, int32_t key, int32_t index) {
  for (;;) {
    const int32_t entry = table[index].fightValueComparison;
    if (key < entry) {
      high = index;
      index -= (index - low) >> 1;
    } else if (key > entry) {
      low = index;
      index += (high - index + 1) >> 1;
    } else {
      break;
    }
  }
  const float chance = table[index].injureProbability;
  const float random = RandomUnit();
  return random < chance ? 1 : 0;
}
DETIP_NATIVE(sub_8254B9E0, statsAvatarBifTreeRollChance);

// statsAvatarBifTreeGetSpecAid(stats, aid): the tree's spec aid.
void statsAvatarBifTreeGetSpecAid(const statsAvatarBifTree_s* stats, uint8_t* aid) {
  CopyAid(aid, stats->specAid);
}
DETIP_NATIVE(sub_8254BAE8, statsAvatarBifTreeGetSpecAid);

}  // namespace detip::native::stats
