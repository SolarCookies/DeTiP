// pinataactor_body_anim_event, native: the pinata body's animation events (body flags set and cleared by the
// animation, optional gravity), on top of the actor body's own.

#include <cstdint>

#include "game/anim/anim_event_types.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

// The animation event types the pinata body handles, records of the anim events asset (game/anim/anim_event_types.h).
constexpr uint16_t kEventBodyFlag = 34;         // animEvent_PinataTime_SetFlag: flagId, set at the start
constexpr uint16_t kEventBodyFlagRange = 35;    // animEvent_PinataTime_SetFlagDuration: and setOut at the end
constexpr uint16_t kEventOptionalGravity = 67;  // animEvent_Pinata_ToggleGravity: enableGravity

}  // namespace

// pinataactorBodyAnimEventHandler(body, msg): a body flag event sets the flag's byte to whether the event's value for
// this phase (0 the start, 1 the end) is nonzero; an optional gravity event switches it. The actor body handles the
// event afterwards, and its answer is returned.
uint32_t pinataactorBodyAnimEventHandler(pinataactorBodyInst_s* body, obj::objMsg_s* msg) {
  const actor::actorAnimEventMsg_s* eventMsg = reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg);
  const anim::animEvent_Common_Structure_s* event = eventMsg->event;
  const uint16_t type = event->eventId;
  if (type == kEventOptionalGravity) {
    support::supportPinataActorMoveSetOptionalGravity(AsActorBody(body), static_cast<uint32_t>(anim::animEventAs<anim::animEvent_Pinata_ToggleGravity_Structure_s>(event)->enableGravity));
  } else if (type == kEventBodyFlagRange || type == kEventBodyFlag) {
    // Both kinds start alike, so both are read through the longer one's structure; setOut only for 35.
    const anim::animEventExtra_PinataTime_SetFlagDuration_s* flagEvent = &anim::animEventAs<support::supportPinataTimeCtrlSetFlagEvent_s>(event)->extra;
    const uint32_t phase = eventMsg->phase;
    const int32_t* value = nullptr;
    if (phase == 0) {
      value = &flagEvent->set;
    } else if (type == kEventBodyFlagRange && phase == 1) {
      value = &flagEvent->setOut;
    }
    if (value != nullptr) {
      pinataactorBodyFlag(body, static_cast<uint32_t>(flagEvent->flagId)) = *value != 0 ? 1 : 0;
    }
  }
  return actor::actorBodyAnimEventHandler(AsActorBody(body), msg);
}
DETIP_NATIVE(sub_82500E98, pinataactorBodyAnimEventHandler);

}  // namespace detip::native::pinataactor
