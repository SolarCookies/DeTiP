// stats_avatar_seed, native: how long a seed stands and takes to plant, each varied by up to a tenth.

#include <bit>

#include "game/stats/stats.h"
#include "game/stats/stats_support.h"
#include "core/native.h"

namespace detip::native::stats {

namespace {

constexpr float kVariation = std::bit_cast<float>(0x3DCCCCD0u);  // 0.1f, a hair over (821616B8)

// time times (1 + random * 0.1).
float Varied(float time) {
  const float random = RandomUnit();
  return (random * kVariation + 1.0f) * time;
}

}  // namespace

// statsAvatarSeedGetStandTime(stats): the stand time, varied.
float statsAvatarSeedGetStandTime(const statsAvatarSeed_s* stats) {
  return Varied(stats->timers.stand);
}
DETIP_NATIVE(sub_8254BD70, statsAvatarSeedGetStandTime);

// statsAvatarSeedGetPlantTime(stats): the plant time, varied.
float statsAvatarSeedGetPlantTime(const statsAvatarSeed_s* stats) {
  return Varied(stats->timers.plant);
}
DETIP_NATIVE(sub_8254BE00, statsAvatarSeedGetPlantTime);

}  // namespace detip::native::stats
