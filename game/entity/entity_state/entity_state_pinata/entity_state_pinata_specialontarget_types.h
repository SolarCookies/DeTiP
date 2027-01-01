#pragma once

// entity state pinata special on target, native (stage 2): the special on target state (class 102), an anim to stand
// state in which a pinata uses its special ability on a target. Offsets from
// entityStatePinataSpecialOnTargetInst_Serialise (8242E480) and its constructor (8242DD98); 256 bytes on the guest, its
// parameters the anim to stand state's 336 (meGetSize, 8242DCF0). Its look at, target and sound flag sit where the eat
// state's do, and the eat state's target handler reads its target messages.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene (game/scene/scene_control_types.h)

}  // namespace detip::native::scene

namespace detip::native::fx {

struct effectBase;  // an effect of the scene (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::entity {

// The special ability's parameters asset (the stats' special parameters aid; entityStrategyPinataIdParamsClose closes
// it), as the state reads it: the first two members of its native record, support::supportPinataSpecialAbilityParams_s
// (the misc loader fills it from the installed json), the rest read by the support module.
struct entityStatePinataSpecialParams_s {
  uint32_t id;
  float duration;  // seconds; the state's loop time when above 0
};

// entityStatePinataSpecialOnTargetInst_s: the special on target state (256 bytes on the guest).
struct entityStatePinataSpecialOnTargetInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;          // +0x00 (232 bytes; its loop time is the special's duration)
  Ptr<scene::sceneLookAt_s> lookAt;                      // +0xE8 the head's look at on the target, null for none
  Ptr<avatar::avatarInst_s> remoteLookAt;                // +0xEC the avatar the special targets
  uint32_t playingSfx;                                   // +0xF0
  Ptr<entityStatePinataSpecialParams_s> paramsData;      // +0xF4 the special's parameters asset
  Ptr<fx::effectBase> effect;                            // +0xF8 the special's effect, null for none (not saved)
  uint32_t emitterRef;                                   // +0xFC the special's emitter, -1 for none (not saved)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataSpecialOnTargetInst_s) == 256 && offsetof(entityStatePinataSpecialOnTargetInst_s, paramsData) == 0xF4);
#endif

}  // namespace detip::native::entity
