// actor_mind_mood, native: a mind's mood: its save.

#include "game/actor/actor_mind.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

// actorMindMood_Serialise(stream, mood): a mind's mood (8 bytes): id, rageTimer.
int32_t actorMindMood_Serialise(serialise::serialiseStream_s* stream, actorMindMood_s* mood) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindMood_s)));
  RWInt(stream, &mood->id, "id");
  RWFloat(stream, &mood->rageTimer, "rageTimer");
  return 1;
}
DETIP_NATIVE(sub_821BC430, actorMindMood_Serialise);

}  // namespace detip::native::actor
