#pragma once

// ml, the maths library, native (stage 2): the structs of stage 1 game/ml/ml_types.h on host types.
//
// Same names, fields and order as the guest structs. Floats are host floats, a guest pointer is a Ptr to the native
// struct (native_ptr.h), a word that holds a flag is a bool, and unknown padding stays, so in 32 bit pointer mode every
// size is the guest's (checked below). The basic vector types come from ml/ml_types.h.

#include <cstdint>

#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::ml {

// A byte colour.
struct mlColour_s {
  uint8_t r;
  uint8_t g;
  uint8_t b;
  uint8_t a;
};

// The word the guest loads from a colour's four bytes (big endian): red in the top byte, alpha in the low one. Code that
// takes the colour as one word (a lwz of it) reads this, not the bytes reinterpreted on the host.
inline uint32_t mlColourWord(const mlColour_s& colour) {
  return (uint32_t{colour.r} << 24) | (uint32_t{colour.g} << 16) | (uint32_t{colour.b} << 8) | uint32_t{colour.a};
}

// The colour whose four bytes the guest's stw of a colour word leaves in memory: the word's top byte is red, its low
// byte alpha. Code that stores a colour word (a stw of it) writes this, never the host word's bytes.
inline mlColour_s mlColourFromWord(uint32_t word) {
  return {static_cast<uint8_t>(word >> 24), static_cast<uint8_t>(word >> 16), static_cast<uint8_t>(word >> 8), static_cast<uint8_t>(word)};
}

struct mlEnvelope_s {
  float keyCycle;
  float rate;
};

// A value moving between min and max and back.
struct mlFloatPingPong_s {
  float min;
  float max;
  float rate;
  float value;
  uint32_t flags;
};

// A value blending from one value to another over time.
struct mlFloatBlend_s {
  float value;
  float to;
  float from;
  float blendTime;
  float elapsedTime;
  float min;
  float max;
  bool wrap;  // a word in the guest
};

// A float colour.
struct mlFloatColour_s {
  float r;
  float g;
  float b;
  float a;
};

struct mlIntVec_s {
  int32_t x;
  int32_t y;
  int32_t z;
};

// A joint of an infinite spring system.
struct mlInfSprJoint_s {
  mlVec curJointPos;
  uint8_t unknown_0C[4];
  mlVec lastJointPos;
  uint8_t unknown_1C[4];
  mlVec accel;
  mlVec lastAccel;
  float invMass;
  uint8_t isFixed;
  uint8_t unknown_3D[3];
};

// A constraint between two joints.
struct mlInfSprConstraint_s {
  float length;
  uint16_t index1;
  uint16_t index2;
  Ptr<mlInfSprJoint_s> joint1Ptr;
  Ptr<mlInfSprJoint_s> joint2Ptr;
};

// An infinite spring system: its joints and the length constraints between them.
struct mlInfSprSystem_s {
  uint32_t numJoints;
  Ptr<mlInfSprJoint_s> joint;
  uint32_t numConstraints;
  uint32_t maxConstraints;
  uint32_t numUnfixedConstraints;
  Ptr<mlInfSprConstraint_s> constraint;
  uint8_t isLockedConstraints;
  uint8_t isUsingSqrtApprox;
  uint8_t unknown_1A[2];
  float drag;
  float scale;
};

// A position and rotation moving from an initial to a target value.
struct mlLerp_s {
  mlRot_s rotTarget;
  mlRot_s rotInitial;
  mlRot_s rotCurrent;
  mlVec posInitial;
  mlVec posTarget;
  mlVec posCurrent;
  float secsTotal;
  float secsRemain;
};

struct mlPlane_s {
  float x;
  float y;
  float z;
  float dist;
};

// The retail pulse, shorter than the beta's.
struct mlPulse_s {
  float scale;
  float baseScale;
  float pulseScalar;
  float pulseTimer;
  float pulseDuration;
};

// A countdown restarted from a random time in a range.
struct mlRndClock_s {
  float secsRemain;
  struct {
    float min;
    float max;
  } secsRnd;
};

struct mlV2_s {
  float x;
  float y;
};

struct mlVecPingPong_s {
  mlFloatPingPong_s x;
  mlFloatPingPong_s y;
  mlFloatPingPong_s z;
};

// A vector wobbling about a base value.
struct mlVecWibble_s {
  mlVec rate;
  mlVec phase;
  mlVec base;
  mlVec range;
  mlVec value;
  uint32_t modPiTicks;
};

static_assert(sizeof(mlColour_s) == 4 && sizeof(mlEnvelope_s) == 8 && sizeof(mlFloatPingPong_s) == 20 && sizeof(mlFloatBlend_s) == 32 && sizeof(mlFloatColour_s) == 16 && sizeof(mlIntVec_s) == 12);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(mlInfSprConstraint_s) == 16 && sizeof(mlInfSprSystem_s) == 36);
#endif
static_assert(sizeof(mlInfSprJoint_s) == 64 && sizeof(mlLerp_s) == 80 && sizeof(mlPlane_s) == 16 && sizeof(mlPulse_s) == 20);
static_assert(sizeof(mlRndClock_s) == 12 && sizeof(mlV2_s) == 8 && sizeof(mlVecPingPong_s) == 60 && sizeof(mlVecWibble_s) == 64);

}  // namespace detip::native::ml
