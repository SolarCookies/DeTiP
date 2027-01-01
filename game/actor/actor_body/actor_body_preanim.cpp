// actor_body_preanim, native: a body's work before the animation: its input actions cleared, then its state's and its
// move controller's steps.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// _actorBodyPreAnimUpdate(body, pad): the input actions cleared, then the state's and the move controller's steps
// before the anim, given the pad.
void _actorBodyPreAnimUpdate(actorBodyInst_s* body, pad::padInfo_s* pad) {
  for (uint32_t action = 0; action < kBodyInputActions; ++action) {
    body->_input.inputActions[action] = 0;
  }
  actorStateInst_s* state = body->_state.controller;
  if (state != nullptr) {
    FuncsOf<actorStateFunc_s>(AsObj(state))->preAnim(state, pad);
  }
  actorMoveInst_s* move = body->_move.controller;
  if (move != nullptr) {
    FuncsOf<actorMoveFunc_s>(AsObj(move))->preAnim(move, pad);
  }
}
DETIP_NATIVE(sub_821A4598, _actorBodyPreAnimUpdate);

}  // namespace detip::native::actor
