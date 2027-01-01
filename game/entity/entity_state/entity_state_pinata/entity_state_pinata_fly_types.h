#pragma once

// entity state pinata fly, native (stage 2): the fly state (class 81), a flyer steered by its stick through hover,
// glide and flap anims chosen by its speed (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_fly.cpp). The state is 408 bytes on the guest, its parameters 304 (entityStatePinataFly
// meGetSize, 8241DA00); offsets from entityStatePinataFlyInst_Serialise (8241F258).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// The fly anims: hover, glide and flap (currentAnim, an index into animationData).
inline constexpr int32_t kFlyAnimHover = 0;
inline constexpr int32_t kFlyAnimGlide = 1;
inline constexpr int32_t kFlyAnimFlap = 2;
inline constexpr uint32_t kFlyAnims = 3;

// The variations an anim's data holds, and the bytes of an anim label.
inline constexpr uint32_t kFlyAnimVariations = 3;
inline constexpr uint32_t kFlyAnimLabelSize = 32;

// fly_Mode_e.
inline constexpr uint32_t kFlyModeFly = 1;
inline constexpr uint32_t kFlyModeFlyOutOf = 2;
inline constexpr uint32_t kFlyModeDone = 3;

// entityStatePinataFlyAnimData_s: one fly anim, its variations chosen at random (entityStatePinataFlyAnimData_Serialise;
// 68 bytes).
struct entityStatePinataFlyAnimData_s {
  char animLabel[kFlyAnimLabelSize];                          // +0x00
  Ptr<const anim::animTableEntry_s> anim[kFlyAnimVariations];  // +0x20
  int32_t variationCounter;                                   // +0x2C the random choice's cursor
  int32_t variationIndex;                                     // +0x30 the variation chosen
  int32_t maxAnimVariations;                                  // +0x34 the anim table's count of the label, 0 or less for none
  float animSpeedMin;                                         // +0x38
  float animSpeedMax;                                         // +0x3C
  float fractionMax;                                          // +0x40 of the top speed: the top of the anim's range
};

// entityStatePinataFlyInst_s: the fly state (408 bytes on the guest).
struct entityStatePinataFlyInst_s {
  actor::actorStateInst_s state;                                    // +0x000
  uint32_t exitStateTransition;                                     // +0x080 supportPinataActorStateTransition_e
  supportPinataActorStateButtonTransition_s standTransition;        // +0x084
  supportPinataActorStateButtonTransition_s standQuickTransition;   // +0x088
  float maxSpeed;                                                   // +0x08C
  float changeAnimTimer;                                            // +0x090 counts down before the anim may change
  float turnRate;                                                   // +0x094 also the ground speed of one anim rate step
  int32_t currentAnim;                                              // +0x098 kFlyAnim*
  int32_t wantedAnim;                                               // +0x09C
  entityStatePinataFlyAnimData_s animationData[kFlyAnims];          // +0x0A0
  ml::mlVec currentDir;                                             // +0x16C the actor's facing, one unit long
  ml::mlVec requestedVel;                                           // +0x178
  uint32_t mode;                                                    // +0x184 kFlyMode*
  uint32_t hasStarted;                                              // +0x188 the stick has steered the flyer once
  uint32_t oldSelectBySpade;                                        // +0x18C the actor's ability 5 before the state took it
  uint32_t oldHitBySpade;                                           // +0x190 its ability 6
  uint8_t unknown_194[4];                                           // +0x194
};

// entityStatePinataFlyParams_s: what a fly state is made from (304 bytes on the guest).
struct entityStatePinataFlyParams_s {
  actor::actorStateParams_s state;                                  // +0x000
  char animLabels[kFlyAnims][kFlyAnimLabelSize];                    // +0x0C8 hover, glide, flap
  supportPinataActorStateButtonTransition_s standTransition;        // +0x128
  supportPinataActorStateButtonTransition_s standQuickTransition;   // +0x12C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataFlyAnimData_s) == 68 && offsetof(entityStatePinataFlyAnimData_s, variationCounter) == 44);
static_assert(sizeof(entityStatePinataFlyParams_s) == 304);
static_assert(sizeof(entityStatePinataFlyInst_s) == 408 && offsetof(entityStatePinataFlyInst_s, animationData) == 0xA0);
static_assert(offsetof(entityStatePinataFlyInst_s, currentDir) == 0x16C && offsetof(entityStatePinataFlyInst_s, mode) == 0x184);
#endif

}  // namespace detip::native::entity
