#pragma once

// entity state pinata test anim, native: the test anim state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_testanim.cpp; 208 and 216 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The test anim modes.
inline constexpr uint32_t kTestAnimModeStart = 1;
inline constexpr uint32_t kTestAnimModeAnim = 2;
inline constexpr uint32_t kTestAnimModeDone = 3;

inline constexpr uint32_t kTestAnimLabelSize = 32;

// entityStatePinataTestAnimSettings_s: the anim a test anim message asks for (entityStatePinataTestAnimSettings_Serialise;
// 44 bytes): its label, the movement type and style it is played as and its speed.
struct entityStatePinataTestAnimSettings_s {
  char animLabel[kTestAnimLabelSize];
  uint32_t movementType;   // statsActorMovementType_e
  uint32_t movementStyle;  // statsActorMovementStyle_e
  float animSpeed;
};

// entityStatePinataTestAnimInst_s (entityStatePinataTestAnimInst_Serialise).
struct entityStatePinataTestAnimInst_s {
  actor::actorStateInst_s state;                     // +0x00
  uint32_t exitStateTransition;                      // +0x80
  uint32_t turnFree;                                 // +0x84 saved as "isLeaping": the turn event let the pinata turn freely
  Ptr<const anim::animTableEntry_s> animEntry;       // +0x88 saved as "animationData": the anim table entry playing
  entityStatePinataTestAnimSettings_s settings;      // +0x8C
  uint32_t mode;                                     // +0xB8
  float turnRate;                                    // +0xBC
  supportPinataActorStateStand_s standTransition;    // +0xC0
  uint8_t unknown_CC[4];                             // +0xCC
};

// entityStatePinataTestAnimParams_s.
struct entityStatePinataTestAnimParams_s {
  actor::actorStateParams_s state;                   // +0x00
  supportPinataActorStateStand_s standTransition;    // +0xC8
  uint8_t unknown_D4[4];                             // +0xD4
};

// 561: the test anim message (name proposed): the settings to play, and the answer at +48 (1 found, -1 not).
inline constexpr uint32_t kMsgTestAnim = 561;

struct entityMsgTestAnim_s {
  obj::objMsg_s msg;
  entityStatePinataTestAnimSettings_s settings;
  int32_t answer;
};

static_assert(sizeof(entityStatePinataTestAnimSettings_s) == 44 && sizeof(entityMsgTestAnim_s) == 52);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataTestAnimInst_s) == 208 && offsetof(entityStatePinataTestAnimInst_s, mode) == 0xB8);
static_assert(sizeof(entityStatePinataTestAnimParams_s) == 216);
#endif

}  // namespace detip::native::entity
