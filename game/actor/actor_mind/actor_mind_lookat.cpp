// actor_mind_lookat, native: what a mind wants its body to look at: its save.

#include "game/actor/actor_mind.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kNodeVec = 1014;  // mlVec

}  // namespace

// actorMindLookAt_Serialise(stream, lookAt): a mind's look at state (28 bytes on the guest): lookat, time, expiryTime,
// useForcedPosition, posForced.
int32_t actorMindLookAt_Serialise(serialise::serialiseStream_s* stream, actorMindLookAt_s* lookAt) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindLookAt_s)));
  RWPointer(stream, &lookAt->lookat, "lookat");
  RWFloat(stream, &lookAt->time, "time");
  RWFloat(stream, &lookAt->expiryTime, "expiryTime");
  RWBool(stream, &lookAt->useForcedPosition, "useForcedPosition");
  RWStructure(stream, &lookAt->posForced, "posForced", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_821BBD10, actorMindLookAt_Serialise);

}  // namespace detip::native::actor
