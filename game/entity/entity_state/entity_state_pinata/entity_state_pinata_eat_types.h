#pragma once

// entity state pinata eat, native (stage 2): the eat state (class 77), an anim to stand state that keeps the pinata
// looking at what it eats; the drink state (class 78) has the same instance (entityStatePinataEat meGetSize, 8241A0F8:
// 248 bytes on the guest, its parameters the anim to stand state's 336). Offsets from
// entityStatePinataEatInst_Serialise (8241AB48).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene (game/scene/scene_control_types.h)

}  // namespace detip::native::scene

namespace detip::native::entity {

// entityStatePinataEatInst_s: the eat and drink states (248 bytes on the guest).
struct entityStatePinataEatInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;   // +0x00 (232 bytes)
  Ptr<scene::sceneLookAt_s> lookAt;               // +0xE8 where the pinata looks while it eats, null for none
  Ptr<avatar::avatarInst_s> remoteLookAt;         // +0xEC what it eats or drinks from
  uint32_t playingSfx;                            // +0xF0
  uint8_t unknown_F4[4];                          // +0xF4
};

// The drink state's instance is the eat state's.
using entityStatePinataDrinkInst_s = entityStatePinataEatInst_s;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataEatInst_s) == 248 && offsetof(entityStatePinataEatInst_s, remoteLookAt) == 0xEC);
#endif

}  // namespace detip::native::entity
