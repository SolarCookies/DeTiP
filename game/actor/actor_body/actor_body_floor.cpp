// actor_body_floor, native: the save of a body's floor state.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// actorBodyFloor_Serialise(stream, floor): a body's floor state (16 bytes): lastFloorPosition, slideTimer.
int32_t actorBodyFloor_Serialise(serialise::serialiseStream_s* stream, actorBodyFloor_s* floor) {
  SetSize<actorBodyFloor_s>(stream);
  SerialiseMember(stream, &floor->lastFloorPosition, "lastFloorPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &floor->slideTimer, "slideTimer");
  return 1;
}
DETIP_NATIVE(sub_821A1760, actorBodyFloor_Serialise);

}  // namespace detip::native::actor
