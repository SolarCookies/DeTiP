// actor_body_input, native: the save of a body's input state.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// actorBodyInput_Serialise(stream, input): a body's input state (144 bytes): disableCount, disableTimer,
// mainStickTranslationMode, subStickTranslationMode, ignoreThisFrame, inputActions (the translation modes and the
// actions do not keep their result as the stream's success).
int32_t actorBodyInput_Serialise(serialise::serialiseStream_s* stream, actorBodyInput_s* input) {
  using namespace serialise;
  SetSize<actorBodyInput_s>(stream);
  RWShort(stream, &input->disableCount, "disableCount");
  RWFloat(stream, &input->disableTimer, "disableTimer");
  RWByteLeaveSuccess(stream, &input->mainStickTranslationMode, "mainStickTranslationMode");
  RWByteLeaveSuccess(stream, &input->subStickTranslationMode, "subStickTranslationMode");
  RWBool(stream, &input->ignoreThisFrame, "ignoreThisFrame");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kBodyInputActions; ++i) {
    RWIntLeaveSuccess(stream, &input->inputActions[i], "inputActions");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821A20C8, actorBodyInput_Serialise);

}  // namespace detip::native::actor
