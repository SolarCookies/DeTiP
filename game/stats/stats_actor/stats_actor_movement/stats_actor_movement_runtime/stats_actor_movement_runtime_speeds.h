#pragma once

// stats_actor_movement_runtime_speeds, native: the five getters stage 1 calls statsActorMovementGetAnimAid0 to 4
// (names proposed). Each copies the 8 byte aid at +1784, +1792, +1800, +1808 or +1816 of the stats it is given into aid
// and answers whether it is set. Those offsets lie past the actor's common stats, inside an animal's
// (statsActorAnimal_s); the callers pass them to meSendAlert as alert filters and to the UI as the first movement
// animation.

#include <cstdint>

#include "game/stats/stats_types.h"

namespace detip::native::stats {

int32_t statsActorMovementGetAnimAid0(const statsCommon_s* stats, uint8_t* aid);
int32_t statsActorMovementGetAnimAid1(const statsCommon_s* stats, uint8_t* aid);
int32_t statsActorMovementGetAnimAid2(const statsCommon_s* stats, uint8_t* aid);
int32_t statsActorMovementGetAnimAid3(const statsCommon_s* stats, uint8_t* aid);
int32_t statsActorMovementGetAnimAid4(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats
