// actor_body_lookat, native: whether a body looks at things, counted per reason, and the save of its look at state.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// Each reason bit's disable count changed by delta (byte arithmetic: 0xFF takes one away).
void CountReasons(actorBodyInst_s* body, uint32_t reasons, uint8_t delta) {
  for (uint32_t reason = 0; reason < kBodyLookAtReasons; ++reason) {
    if ((reasons & (1u << reason)) != 0) {
      uint8_t& count = body->_lookAt.disabled[reason];
      count = static_cast<uint8_t>(count + delta);
    }
  }
}

}  // namespace

// actorBodyLookAtEnable(body, reasons): one disable of each reason bit (bits 0 .. 3) undone.
void actorBodyLookAtEnable(actorBodyInst_s* body, uint32_t reasons) {
  CountReasons(body, reasons, 0xFF);
}
DETIP_NATIVE(sub_821A3140, actorBodyLookAtEnable);

// actorBodyLookAtDisable(body, reasons): each reason bit (bits 0 .. 3) disabled once more.
void actorBodyLookAtDisable(actorBodyInst_s* body, uint32_t reasons) {
  CountReasons(body, reasons, 1);
}
DETIP_NATIVE(sub_821A31A8, actorBodyLookAtDisable);

// actorBodyLookAt_Serialise(stream, lookAt): a body's look at state (24 bytes): position, isValid, disabled,
// disableJointManipulation.
int32_t actorBodyLookAt_Serialise(serialise::serialiseStream_s* stream, actorBodyLookAt_s* lookAt) {
  using namespace serialise;
  SetSize<actorBodyLookAt_s>(stream);
  SerialiseMember(stream, &lookAt->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWByte(stream, &lookAt->isValid, "isValid");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kBodyLookAtReasons; ++i) {
    RWByte(stream, &lookAt->disabled[i], "disabled");
  }
  stream->isSerialisingLoop = 0;
  RWBool(stream, &lookAt->disableJointManipulation, "disableJointManipulation");
  return 1;
}
DETIP_NATIVE(sub_821A3210, actorBodyLookAt_Serialise);

}  // namespace detip::native::actor
