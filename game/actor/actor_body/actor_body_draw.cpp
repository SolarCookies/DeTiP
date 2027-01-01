// actor_body_draw, native: drawing a body, which its current state does.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// _actorBodyDrawInst(body, flags): the body's current state draws it (its class's draw), if it has one.
void _actorBodyDrawInst(actorBodyInst_s* body, uint32_t flags) {
  actorStateInst_s* state = body->_state.controller;
  if (state == nullptr) {
    return;
  }
  FuncsOf<actorStateFunc_s>(AsObj(state))->draw(state, flags);
}
DETIP_NATIVE(sub_821A1658, _actorBodyDrawInst);

}  // namespace detip::native::actor
