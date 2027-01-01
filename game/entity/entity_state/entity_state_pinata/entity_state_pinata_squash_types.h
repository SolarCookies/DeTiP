#pragma once

// entity state pinata squash, native: the squash state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_squash.cpp; 616 and 648 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// entityStatePinataSquashMode_e.
inline constexpr uint32_t kSquashModeStart = 1;
inline constexpr uint32_t kSquashModeInto = 2;
inline constexpr uint32_t kSquashModeLoop = 3;
inline constexpr uint32_t kSquashModeOutOf = 4;
inline constexpr uint32_t kSquashModeDone = 5;

// The scale control points of each squash phase.
inline constexpr uint32_t kSquashIntoPoints = 4;
inline constexpr uint32_t kSquashLoopPoints = 1;
inline constexpr uint32_t kSquashOutOfPoints = 60;

inline constexpr uint32_t kSquashAidTextSize = 128;

// entityStatePinataSquashScaleEffectCore_s: a phase's scale effect (entityStatePinataSquashScaleEffectCore_Serialise; 12
// bytes).
struct entityStatePinataSquashScaleEffectCore_s {
  float scaleYControlPointsMax;
  float duration;
  float xzScaleMax;
};

// entityStatePinataSquashScaleEffect_s: a phase's control points and core, as meSquashEffectGet picks them
// (entityStatePinataSquashScaleEffect_Serialise; 12 bytes).
struct entityStatePinataSquashScaleEffect_s {
  Ptr<float> scaleYControlPoints;
  int32_t numScaleYControlPoints;
  Ptr<entityStatePinataSquashScaleEffectCore_s> core;
};

// The dust effect's asset id, kept as its text (128 bytes).
struct entityStatePinataSquashAidText_s {
  char text[kSquashAidTextSize];
};

// entityStatePinataSquashOwnParams_s: the squash's own parameters (entityStatePinataSquashOwnParams_Serialise; 448
// bytes).
struct entityStatePinataSquashOwnParams_s {
  float intoScaleYControlPoints[kSquashIntoPoints];          // +0x000
  entityStatePinataSquashScaleEffectCore_s intoCore;        // +0x010
  float loopScaleYControlPoints[kSquashLoopPoints];          // +0x01C
  entityStatePinataSquashScaleEffectCore_s loopCore;        // +0x020
  float outOfScaleYControlPoints[kSquashOutOfPoints];        // +0x02C
  entityStatePinataSquashScaleEffectCore_s outOfCore;       // +0x11C
  entityStatePinataSquashAidText_s dustFXAid;               // +0x128
  uint32_t numEmitters;                                      // +0x1A8 the dust puffs
  float stayDownTimeMin;                                     // +0x1AC
  supportPinataActorStateStand_s standTransition;            // +0x1B0 its buttons answer every transition asked about
  supportPinataActorStateLocation_s swimTransition;          // +0x1BC the location that ends the squash at once
};

// entityStatePinataSquashInst_s (entityStatePinataSquashInst_Serialise).
struct entityStatePinataSquashInst_s {
  actor::actorStateInst_s state;             // +0x000
  uint32_t exitStateTransition;              // +0x080
  uint32_t mode;                             // +0x084 entityStatePinataSquashMode_e
  float timer;                               // +0x088
  float stayDownTimer;                       // +0x08C
  ml::mlVec originalScaleVec;                // +0x090
  ml::mlVec squashedScaleVec;                // +0x09C
  entityStatePinataSquashOwnParams_s params;  // +0x0A8
};

// entityStatePinataSquashParams_s.
struct entityStatePinataSquashParams_s {
  actor::actorStateParams_s state;            // +0x000
  entityStatePinataSquashOwnParams_s params;  // +0x0C8
};

static_assert(sizeof(entityStatePinataSquashScaleEffectCore_s) == 12 && sizeof(entityStatePinataSquashOwnParams_s) == 448);
static_assert(offsetof(entityStatePinataSquashOwnParams_s, outOfCore) == 0x11C && offsetof(entityStatePinataSquashOwnParams_s, numEmitters) == 0x1A8);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataSquashScaleEffect_s) == 12);
static_assert(sizeof(entityStatePinataSquashInst_s) == 616 && sizeof(entityStatePinataSquashParams_s) == 648);
#endif

}  // namespace detip::native::entity
