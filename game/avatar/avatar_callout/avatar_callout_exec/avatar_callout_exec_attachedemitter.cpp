// avatar_callout_exec_attachedemitter, native: an effect callout on a joint: an emitter unit inserted at the avatar's
// locator, created at once when it is a one shot.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_emitter_support.h"

namespace detip::native::avatar {

// avatarCalloutExecAttachedEmitter(inst, aid, locatorId, flags, runTime): an emitter of aid inserted at the avatar's
// first locator with locatorId, scaled by the run time's scale. A one shot unit is created and freed at once (0 is
// returned); otherwise the unit's unique id. 0 without an aid or a locator.
uint32_t avatarCalloutExecAttachedEmitter(avatarInst_s* inst, const uint8_t* aid, uint32_t locatorId, uint32_t flags, const dbOpCodeRunTime_s* runTime) {
  uint64_t aidValue;
  std::memcpy(&aidValue, aid, sizeof(aidValue));
  if (aidValue == 0) {
    return 0;
  }
  const db::dbLocatorUnit_s* locator = avatarModelLocatorGetFirst(inst, locatorId);
  if (locator == nullptr) {
    return 0;
  }
  avatarEmitterUnit_s* unit = avatarEmitter_meInsertUnitJoint(inst, &inst->_emitter, aid, kEmitterUnitLocator, flags, 1.0f);
  if (unit == nullptr) {
    return 0;
  }
  emitter::TakeRunTimeScale(unit, runTime);
  unit->locator = locator;
  return emitter::CreateIfOneShot(inst, unit);
}
DETIP_NATIVE(sub_821E1800, avatarCalloutExecAttachedEmitter);

}  // namespace detip::native::avatar
