// avatar_threadstate, native: what the graphics thread is given of an avatar each frame: its basis, position,
// rotation, scale, colour and sizes, captured on the game thread.

#include "core/native.h"
#include "game/gl/gl_model_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"

namespace detip::native::avatar {

// _avatarThreadStateCapture(inst, state): the avatar's state for the graphics thread.
void _avatarThreadStateCapture(const avatarInst_s* inst, avatarThreadState_s* state) {
  state->avatar = inst;
  if (&inst->_mtx.basis != &state->basis) {
    state->basis = inst->_mtx.basis;
  }
  avatarPosGet(inst, &state->position);
  avatarRotGetPYR(inst, &state->rotation);
  state->scale = inst->scale;
  state->colour = inst->_draw.colour;
  state->useOpaqueDithering = inst->_draw.useOpaqueDithering;
  state->secs = inst->_timer.secs;
  state->modelWord = 0;
  state->proximitySphereRadius = inst->_extent.proximitySphereRadius;
  const model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    state->modelWord = static_cast<uint32_t>(model->sgInst.disableDesaturation);
  }
}
DETIP_NATIVE(sub_821ECF08, _avatarThreadStateCapture);

// _avatarThreadStateSize(): the bytes of an avatar's thread state (124 on the guest).
int32_t _avatarThreadStateSize() {
  return static_cast<int32_t>(sizeof(avatarThreadState_s));
}
DETIP_NATIVE(sub_821ECFD8, _avatarThreadStateSize);

}  // namespace detip::native::avatar
