// entity_body_pinata_mood, native: the pinata body's mood, and its save.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_mood.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"

namespace detip::native::entity {

using namespace bodypinata;

// entityBodyPinataMood_Serialise(stream, mood): the mood (12 bytes): defaultMood, currentMood, currentTimer. Returns 1.
int32_t entityBodyPinataMood_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataMood_s* mood) {
  using namespace serialise;
  SetSize<entityBodyPinataMood_s>(stream);
  RWInt(stream, &mood->defaultMood, "defaultMood");
  RWInt(stream, &mood->currentMood, "currentMood");
  RWFloat(stream, &mood->currentTimer, "currentTimer");
  return 1;
}
DETIP_NATIVE(sub_823881D8, entityBodyPinataMood_Serialise);

}  // namespace detip::native::entity
