#pragma once

// entity state pinata anim2stand, native (stage 2): the anim to stand state (class 74), a body state that plays an
// into, loop and out of anim and then stands, and its parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.cpp). Its children (the eat, drink,
// knock back, rest, sick, sleep, dizzy, groom, special on target, cocoon, produce ready and time bomb states) start
// with this instance and these parameters. Offsets from entityStatePinataAnim2StandInst_Serialise (82417408) and
// meInstConstruct (82416828); the instance is 232 bytes on the guest, its parameters 336 (meGetSize, 82416470).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// anim2stand_Mode_e: the anim to stand state's modes. Its children use the custom mode for anims of their own.
inline constexpr int32_t kAnim2StandModeInit = 0;
inline constexpr int32_t kAnim2StandModeInto = 1;
inline constexpr int32_t kAnim2StandModeRunning = 2;
inline constexpr int32_t kAnim2StandModeWaitForEnd = 3;
inline constexpr int32_t kAnim2StandModeCustom = 4;
inline constexpr int32_t kAnim2StandModeOutOf = 6;
inline constexpr int32_t kAnim2StandModeOutOfQuick = 7;
inline constexpr int32_t kAnim2StandModeDone = 8;

// The bytes of a state's anim label.
inline constexpr uint32_t kAnim2StandLabelSize = 32;

// entityStatePinataAnim2StandInst_s: the anim to stand state (232 bytes on the guest).
struct entityStatePinataAnim2StandInst_s {
  actor::actorStateInst_s state;                               // +0x00 (128 bytes)
  int32_t mode;                                                // +0x80 anim2stand_Mode_e
  float loopTime;                                              // +0x84 how long the loop plays when useLoopTime is set
  uint32_t useLoopTime;                                        // +0x88
  uint32_t noDeflection;                                       // +0x8C the actor's deflect mask is cleared while it loops
  uint32_t canMove;                                            // +0x90
  uint32_t canBeSquashed;                                      // +0x94
  char animLabel[kAnim2StandLabelSize];                        // +0x98
  uint32_t playingSfx;                                         // +0xB8 the looping sound's handle
  int32_t waitForButton;                                       // +0xBC 1: the out of anim waits for a button
  uint32_t waitForEnd;                                         // +0xC0
  uint32_t transitionId;                                       // +0xC4 the parameters' transition (supportPinataActorStateTransition_e)
  uint32_t exitStateTransition;                                // +0xC8 the transition it leaves by
  supportPinataActorStateButtonTransition_s standTransition;       // +0xCC
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0xD0
  supportPinataActorStateButtonTransition_s squashTransition;      // +0xD4
  int32_t animationNumber;                                     // +0xD8 the weighted anim's number
  int32_t numberOfLoops;                                       // +0xDC 0 loops for ever
  int32_t isWeightedAnim;                                      // +0xE0
  uint32_t mustEndNow;                                         // +0xE4
};

// entityStatePinataAnim2StandParams_s: what an anim to stand state is made from (336 bytes on the guest).
struct entityStatePinataAnim2StandParams_s {
  actor::actorStateParams_s state;                             // +0x000 (200 bytes)
  char animLabel[kAnim2StandLabelSize];                        // +0x0C8
  float loopTime;                                              // +0x0E8 (the time bomb reads it as its pulse's blend time)
  uint32_t useLoopTime;                                        // +0x0EC
  uint32_t noDeflection;                                       // +0x0F0
  uint32_t canMove;                                            // +0x0F4
  uint32_t canBeSquashed;                                      // +0x0F8
  int32_t waitForButton;                                       // +0x0FC
  uint32_t waitForEnd;                                         // +0x100
  supportPinataActorStateTransitionDb_s transitionDb;          // +0x104
  supportPinataActorStateButtonTransition_s standTransition;       // +0x144
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x148
  supportPinataActorStateButtonTransition_s squashTransition;      // +0x14C
};

// The anim events the states answer through the anim event message (objMsg_e 11, actor::actorAnimEventMsg_s): the
// special ability's effect (86, its phase 0 to make it and 1 to end it) and the special's use or a produce (87,
// animEvent_Pinata_SpecialAbilityNotifyTarget), whose msg is the use's value: a record of the anim events asset
// (game/anim/anim_event_types.h).
inline constexpr uint16_t kAnimEventSpecialEffect = 86;
inline constexpr uint16_t kAnimEventSpecialUse = 87;

using entityStatePinataAnimEventValue_s = anim::animEvent_Pinata_SpecialAbilityNotifyTarget_Structure_s;

// A state object as the anim to stand state it is (each child starts with it).
inline entityStatePinataAnim2StandInst_s* Anim2StandOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataAnim2StandInst_s*>(state);
}

inline entityStatePinataAnim2StandInst_s* Anim2StandOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataAnim2StandInst_s*>(inst);
}

static_assert(sizeof(entityStatePinataAnim2StandParams_s) - sizeof(actor::actorStateParams_s) == 0x150 - 0xC8);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataAnim2StandInst_s) == 232 && offsetof(entityStatePinataAnim2StandInst_s, animLabel) == 0x98);
static_assert(offsetof(entityStatePinataAnim2StandInst_s, standTransition) == 0xCC && offsetof(entityStatePinataAnim2StandInst_s, mustEndNow) == 0xE4);
static_assert(sizeof(entityStatePinataAnim2StandParams_s) == 336 && offsetof(entityStatePinataAnim2StandParams_s, transitionDb) == 0x104);
#endif

}  // namespace detip::native::entity
