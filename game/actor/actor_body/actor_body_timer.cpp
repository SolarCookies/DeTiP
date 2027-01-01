// actor_body_timer, native: the save of a body's timers.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// actorBodyTimer_Serialise(stream, timer): a body's timers (16 bytes): timers.
int32_t actorBodyTimer_Serialise(serialise::serialiseStream_s* stream, actorBodyTimer_s* timer) {
  SetSize<actorBodyTimer_s>(stream);
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kBodyTimers; ++i) {
    serialise::RWFloat(stream, &timer->timers[i], "timers");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821A5AA0, actorBodyTimer_Serialise);

}  // namespace detip::native::actor
