#pragma once

// entity state pinata perform trick, native: the perform trick state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick.cpp; 776 and 232 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "ml/ml_types.h"

namespace detip::native::cutscene {

struct cutsceneStackNode_s;  // a cutscene playing

}  // namespace detip::native::cutscene

namespace detip::native::entity {

inline constexpr uint32_t kPerformTrickAidSize = 128;

// entityStatePinataPerformTrickInst_s (entityStatePinataPerformTrickInst_Serialise).
struct entityStatePinataPerformTrickInst_s {
  actor::actorStateInst_s state;                       // +0x000
  Ptr<cutscene::cutsceneStackNode_s> cutscene;         // +0x080 the trick's cutscene, null for none; made again on a read
  uint32_t exitStateTransition;                        // +0x084 the stand transition (98) from the start
  uint32_t underwater;                                 // +0x088 the paddle trick's cutscene plays
  char cutsAid[kPerformTrickAidSize];                  // +0x08C the trick's cutscene asset (an aid_ name)
  uint8_t unknown_10C[4];                              // +0x10C
  pinataactor::pinataactorLoadUnit_u loadUnit;         // +0x110 the trick's bundles
  uint32_t bundlesLoading;                             // +0x2E8 set while the bundles load
  ml::mlVec posBeforeCutscene;                         // +0x2EC where the actor is put back
  ml::mlVec posOffset;                                 // +0x2F8 how far the cutscene moved it
  uint8_t unknown_304[4];                              // +0x304
};

// entityStatePinataPerformTrickParams_s: the state's parameters, none of its own read (the class starts from the anim
// to stand state's table).
struct entityStatePinataPerformTrickParams_s {
  actor::actorStateParams_s state;  // +0x00
  uint8_t unknown_C8[32];           // +0xC8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataPerformTrickInst_s) == 776 && offsetof(entityStatePinataPerformTrickInst_s, loadUnit) == 0x110);
static_assert(offsetof(entityStatePinataPerformTrickInst_s, bundlesLoading) == 0x2E8 && offsetof(entityStatePinataPerformTrickInst_s, posOffset) == 0x2F8);
static_assert(sizeof(entityStatePinataPerformTrickParams_s) == 232);
#endif

}  // namespace detip::native::entity
