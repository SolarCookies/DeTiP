// actor_state_inst, native: a body state instance: its construction from its parameters, its clock, and its save.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// _actorStateInstConstruct(state, params, fromStream): the state's body (unless it is read from a stream) and its net
// sync settings from the parameters. Always succeeds.
int32_t _actorStateInstConstruct(actorStateInst_s* state, const actorStateParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    state->body = params->body;
  }
  state->netSyncCharacteristics = params->netSyncCharacteristics;
  state->netSyncUnknown_78 = params->netSyncUnknown_BC;
  return 1;
}
DETIP_NATIVE(sub_821BE5B0, _actorStateInstConstruct);

// _actorStateInstPreAnim(state, pad): the state's clock advanced by the frame's time step.
void _actorStateInstPreAnim(actorStateInst_s* state, [[maybe_unused]] pad::padInfo_s* pad) {
  const actorBodyInst_s* body = state->body;
  const float step = avatar::avatarInstGetTimerSecs(body->actor);
  state->time += step;
}
DETIP_NATIVE(sub_821BE5E0, _actorStateInstPreAnim);

// actorStateInst_Serialise(stream, state): a body state instance (128 bytes on the guest): body, wantedStateId (its
// result not kept as the stream's success), time.
int32_t actorStateInst_Serialise(serialise::serialiseStream_s* stream, actorStateInst_s* state) {
  using namespace serialise;
  SetSize<actorStateInst_s>(stream);
  RWPointer(stream, &state->body, "body");
  RWIntLeaveSuccess(stream, &state->wantedStateId, "wantedStateId");
  RWFloat(stream, &state->time, "time");
  return 1;
}
DETIP_NATIVE(sub_821BE600, actorStateInst_Serialise);

}  // namespace detip::native::actor
