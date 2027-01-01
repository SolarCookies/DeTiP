// stats_avatar_bifplant, native: a plant's spec aid and the seeds a weed drops.

#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::stats {

// statsAvatarBifPlantGetSpecAid(stats, aid): the plant's spec aid.
void statsAvatarBifPlantGetSpecAid(const statsAvatarBifPlant_s* stats, uint8_t* aid) {
  CopyAid(aid, stats->specAid);
}
DETIP_NATIVE(sub_8254B838, statsAvatarBifPlantGetSpecAid);

// stage 1 not verified yet
// statsAvatarBifPlantWeedGetNumSeed(stats, weed): a random count of seeds from the weed's mature range (its old range
// when weed is set), both ends included: the low end plus the range's size times a random float, toward zero.
int32_t statsAvatarBifPlantWeedGetNumSeed(const statsAvatarBifPlant_s* stats, uint32_t weed) {
  const float random = RandomUnit();
  const int32_t low = weed != 0 ? stats->weed.oldMin : stats->weed.matureMin;
  const int32_t high = weed != 0 ? stats->weed.oldMax : stats->weed.matureMax;
  const int32_t size = static_cast<int32_t>(static_cast<uint32_t>(high) + 1u - static_cast<uint32_t>(low));
  const float span = static_cast<float>(size);
  const float first = static_cast<float>(low);
  return ml::fpu::ConvertToInt32TowardZero(first + span * random);
}
DETIP_NATIVE(sub_8254B888, statsAvatarBifPlantWeedGetNumSeed);

}  // namespace detip::native::stats
