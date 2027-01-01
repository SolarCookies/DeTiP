// bif_lifespan, native: a part's age: how long it has grown, and the timers of the stages after it (old age, dieing,
// dead, on an excluded surface).
//
// Not here: the lifespan's net sync packers
// (bif_lifespan/), which pack guest network bits.

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// A stage timer counted down by the owner's tick when it is not zero as a word.
void CountDownTimer(const bifLifespan_s* lifespan, float* timer) {
  if (!WordIsSet(*timer)) {
    return;
  }
  *timer = CountDown(*timer, TickTime(lifespan->owner));
}

}  // namespace

// bifLifespanTick(lifespan): the clock of the current mode moved on by the owner's tick: the growth time counts up,
// the stage timers count down (old age and dieing not while the cheat that stops ageing is on).
void bifLifespanTick(bifLifespan_s* lifespan) {
  switch (static_cast<uint32_t>(lifespan->mode) - 1u) {
    case 0:
      lifespan->growthTime += TickTime(lifespan->owner);
      return;
    case 1:
      if ((lifespan->cheatFlags & kNeverAges) == 0) {
        CountDownTimer(lifespan, &lifespan->timeUntilOldAge);
      }
      return;
    case 2:
      if ((lifespan->cheatFlags & kNeverAges) == 0) {
        CountDownTimer(lifespan, &lifespan->timeUntilDieing);
      }
      return;
    case 3:
      CountDownTimer(lifespan, &lifespan->timeUntilDead);
      return;
    case 4:
      CountDownTimer(lifespan, &lifespan->excludedSurfaceTime);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822B29E0, bifLifespanTick);

// bifLifespanSetMode(lifespan, mode): a new mode. Leaving the excluded surface resets its timer; becoming mature sets
// the time until old age from how well the part grew (the spec's mature time scaled by up to two, by how much faster
// than standard it grew than the best possible, nothing when it grew slower than standard); becoming old or dieing
// ends the timer of the stage before.
void bifLifespanSetMode(bifLifespan_s* lifespan, int32_t mode) {
  if (lifespan->mode == mode) {
    return;
  }
  if (lifespan->mode == kLifespanExcludedSurface) {
    lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
  }
  lifespan->mode = mode;
  if (mode == kLifespanMature) {
    const float standard = lifespan->standardGrowthTime;
    const float fraction = (standard - lifespan->growthTime) / (standard - lifespan->bestPossibleGrowthTime);
    if (!(fraction < 0.0f) && fraction < 1.0f) {
      const float mature = lifespan->spec->oldAgeTime;
      lifespan->timeUntilOldAge = mature + mature * fraction;
      return;
    }
    if (fraction < 1.0f) {
      return;
    }
    lifespan->timeUntilOldAge = lifespan->spec->oldAgeTime * 2.0f;
  } else if (mode == kLifespanOld) {
    lifespan->timeUntilOldAge = 0.0f;
  } else if (mode == kLifespanDieing) {
    lifespan->timeUntilDieing = 0.0f;
  }
}
DETIP_NATIVE(sub_822B2B28, bifLifespanSetMode);

// bifLifespan_Serialise(stream, lifespan): the lifespan (52 bytes): its eight timers, mode and prevMode (their results
// not kept) and cheatFlags. Always 1.
int32_t bifLifespan_Serialise(serialise::serialiseStream_s* stream, bifLifespan_s* lifespan) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifLifespan_s)));
  RWFloat(stream, &lifespan->growthTime, "growthTime");
  RWFloat(stream, &lifespan->bestPossibleGrowthTime, "bestPossibleGrowthTime");
  RWFloat(stream, &lifespan->standardGrowthTime, "standardGrowthTime");
  RWFloat(stream, &lifespan->timeUntilOldAge, "timeUntilOldAge");
  RWFloat(stream, &lifespan->timeUntilDieing, "timeUntilDieing");
  RWFloat(stream, &lifespan->timeUntilDead, "timeUntilDead");
  RWFloat(stream, &lifespan->excludedSurfaceTime, "excludedSurfaceTime");
  RWFloat(stream, &lifespan->deadTimerDuration, "deadTimerDuration");
  RWIntLeaveSuccess(stream, &lifespan->mode, "mode");
  RWIntLeaveSuccess(stream, &lifespan->prevMode, "prevMode");
  RWInt(stream, &lifespan->cheatFlags, "cheatFlags");
  return 1;
}
DETIP_NATIVE(sub_822B2BF8, bifLifespan_Serialise);

}  // namespace detip::native::bif
