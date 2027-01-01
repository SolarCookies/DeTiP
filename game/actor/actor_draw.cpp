// actor_draw, native: drawing an actor (the avatar's draw, then its body's) and the save of its draw state.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

// _actorDrawInst(actor, drawParams): the avatar drawn, then the body's draw (its class's) with the params' flags; what
// the avatar's draw returned.
int32_t _actorDrawInst(avatar::avatarInst_s* actor, const scene::sceneObjDrawParams_s* drawParams) {
  const int32_t result = avatar::meDrawInst(actor, drawParams);
  actorBodyInst_s* body = ActorOf(actor)->body;
  FuncsOf<actorBodyFunc_s>(AsObj(body))->draw(body, scene::sceneObjDrawParamsGetFlags(drawParams));
  return result;
}
DETIP_NATIVE(sub_821A5D20, _actorDrawInst);

// actorDraw_Serialise(stream, draw): an actor's draw state (4 bytes on the guest): hideIfViewedThrough. The pointer's
// result is not kept.
int32_t actorDraw_Serialise(serialise::serialiseStream_s* stream, actorDraw_s* draw) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorDraw_s)));
  serialise::RWPointer(stream, &draw->hideIfViewedThrough, "hideIfViewedThrough");
  return 1;
}
DETIP_NATIVE(sub_821A5D80, actorDraw_Serialise);

}  // namespace detip::native::actor
