// ml_serialise, native: the maths library's _Serialise functions (stage 1 keeps each beside its type, in ml_vec.cpp,
// ml_quat.cpp, ml_rot.cpp, ml_mtx.cpp, ml_colour.cpp, ml_envelope.cpp and ml_floatblend.cpp). Natively they live apart
// from the maths, so the maths links without the serialise module.

#include "game/ml/ml_serialise.h"

#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::ml {

using namespace serialise;

// mlVec_Serialise(stream, vec): reads or writes x, y and z. Returns 1.
int32_t mlVec_Serialise(serialiseStream_s* stream, mlVec* vec) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlVec));
  RWFloat(stream, &vec->x, "x");
  RWFloat(stream, &vec->y, "y");
  RWFloat(stream, &vec->z, "z");
  return 1;
}
DETIP_NATIVE(sub_8224C6B8, mlVec_Serialise);

// mlQuat_Serialise(stream, quat): reads or writes x, y, z and w. Returns 1.
int32_t mlQuat_Serialise(serialiseStream_s* stream, mlQuat* quat) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlQuat));
  RWFloat(stream, &quat->x, "x");
  RWFloat(stream, &quat->y, "y");
  RWFloat(stream, &quat->z, "z");
  RWFloat(stream, &quat->w, "w");
  return 1;
}
DETIP_NATIVE(sub_8224ACA8, mlQuat_Serialise);

// mlRot_Serialise(stream, rot): reads or writes p, y and r. Returns 1.
int32_t mlRot_Serialise(serialiseStream_s* stream, mlRot_s* rot) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlRot_s));
  RWFloat(stream, &rot->p, "p");
  RWFloat(stream, &rot->y, "y");
  RWFloat(stream, &rot->r, "r");
  return 1;
}
DETIP_NATIVE(sub_8224A798, mlRot_Serialise);

// mlMtx_Serialise(stream, mtx): reads or writes the matrix as one 64 byte block, its floats big endian as the guest's
// memory held them. Returns 1.
int32_t mlMtx_Serialise(serialiseStream_s* stream, mlMtx44* mtx) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlMtx44));
  RWBlockArray(stream, &mtx->m[0][0], 16, "mlMtx");
  return 1;
}
DETIP_NATIVE(sub_82247900, mlMtx_Serialise);

// mlColour_Serialise(stream, colour): reads or writes r, g, b and a as bytes. Returns 1.
int32_t mlColour_Serialise(serialiseStream_s* stream, mlColour_s* colour) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlColour_s));
  RWByte(stream, &colour->r, "r");
  RWByte(stream, &colour->g, "g");
  RWByte(stream, &colour->b, "b");
  RWByte(stream, &colour->a, "a");
  return 1;
}
DETIP_NATIVE(sub_82242430, mlColour_Serialise);

// mlEnvelope_Serialise(stream, envelope): reads or writes keyCycle and rate. Returns 1.
int32_t mlEnvelope_Serialise(serialiseStream_s* stream, mlEnvelope_s* envelope) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlEnvelope_s));
  RWFloat(stream, &envelope->keyCycle, "keyCycle");
  RWFloat(stream, &envelope->rate, "rate");
  return 1;
}
DETIP_NATIVE(sub_82242990, mlEnvelope_Serialise);

// mlFloatBlend_Serialise(stream, blend): reads or writes its seven floats and the wrap flag (a word on the guest, saved
// as a bool node). Returns 1.
int32_t mlFloatBlend_Serialise(serialiseStream_s* stream, mlFloatBlend_s* blend) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlFloatBlend_s));
  RWFloat(stream, &blend->value, "value");
  RWFloat(stream, &blend->to, "to");
  RWFloat(stream, &blend->from, "from");
  RWFloat(stream, &blend->blendTime, "blendTime");
  RWFloat(stream, &blend->elapsedTime, "elapsedTime");
  RWFloat(stream, &blend->min, "min");
  RWFloat(stream, &blend->max, "max");
  uint32_t wrap = blend->wrap ? 1u : 0u;
  RWBool(stream, &wrap, "wrap");
  blend->wrap = wrap != 0;
  return 1;
}
DETIP_NATIVE(sub_82243030, mlFloatBlend_Serialise);

// The other maths types' _Serialise functions (stage 1 ml_float/ml_float_pingpong.cpp, ml_floatcolour.cpp,
// ml_gridindex.cpp, ml_infspr.cpp, ml_lerp.cpp, ml_plane.cpp, ml_pulse.cpp, ml_rnd/ml_rnd_clock.cpp, ml_v2.cpp,
// ml_vec/ml_vec_pingpong.cpp and ml_vec/ml_vec_wibble.cpp).

// mlFloatPingPong_Serialise(stream, pingPong): reads or writes min, max, rate, value and flags. Returns 1.
int32_t mlFloatPingPong_Serialise(serialiseStream_s* stream, mlFloatPingPong_s* pingPong) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlFloatPingPong_s));
  RWFloat(stream, &pingPong->min, "min");
  RWFloat(stream, &pingPong->max, "max");
  RWFloat(stream, &pingPong->rate, "rate");
  RWFloat(stream, &pingPong->value, "value");
  RWInt(stream, &pingPong->flags, "flags");
  return 1;
}
DETIP_NATIVE(sub_82242CB0, mlFloatPingPong_Serialise);

// mlFloatColour_Serialise(stream, colour): reads or writes r, g, b and a. Returns 1.
int32_t mlFloatColour_Serialise(serialiseStream_s* stream, mlFloatColour_s* colour) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlFloatColour_s));
  RWFloat(stream, &colour->r, "r");
  RWFloat(stream, &colour->g, "g");
  RWFloat(stream, &colour->b, "b");
  RWFloat(stream, &colour->a, "a");
  return 1;
}
DETIP_NATIVE(sub_822433E8, mlFloatColour_Serialise);

// mlIntVec_Serialise(stream, vec): reads or writes x, y and z as ints. Returns 1.
int32_t mlIntVec_Serialise(serialiseStream_s* stream, mlIntVec_s* vec) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlIntVec_s));
  RWInt(stream, &vec->x, "x");
  RWInt(stream, &vec->y, "y");
  RWInt(stream, &vec->z, "z");
  return 1;
}
DETIP_NATIVE(sub_82243570, mlIntVec_Serialise);

// mlInfSprJoint_Serialise(stream, joint): reads or writes the joint's positions and accelerations (vector structures),
// its inverse mass and whether it is fixed. Returns 1.
int32_t mlInfSprJoint_Serialise(serialiseStream_s* stream, mlInfSprJoint_s* joint) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlInfSprJoint_s));
  RWStructure(stream, &joint->curJointPos, "curJointPos", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &joint->lastJointPos, "lastJointPos", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &joint->accel, "accel", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &joint->lastAccel, "lastAccel", kTypeIdVec, 1, mlVec_Serialise);
  RWFloat(stream, &joint->invMass, "invMass");
  RWByte(stream, &joint->isFixed, "isFixed");
  return 1;
}
DETIP_NATIVE(sub_82243CE8, mlInfSprJoint_Serialise);

// mlInfSprConstraint_Serialise(stream, constraint): reads or writes the length, both joint indices and both joint
// pointers. Returns 1.
int32_t mlInfSprConstraint_Serialise(serialiseStream_s* stream, mlInfSprConstraint_s* constraint) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlInfSprConstraint_s));
  RWFloat(stream, &constraint->length, "length");
  RWShort(stream, &constraint->index1, "index1");
  RWShort(stream, &constraint->index2, "index2");
  RWPointer(stream, &constraint->joint1Ptr, "joint1Ptr");
  RWPointer(stream, &constraint->joint2Ptr, "joint2Ptr");
  return 1;
}
DETIP_NATIVE(sub_82243F90, mlInfSprConstraint_Serialise);

// mlInfSprSystem_Serialise(stream, system): reads or writes the counts, the joint and constraint pointers, the flags,
// the drag and the scale. Returns 1.
int32_t mlInfSprSystem_Serialise(serialiseStream_s* stream, mlInfSprSystem_s* system) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlInfSprSystem_s));
  RWInt(stream, &system->numJoints, "numJoints");
  RWPointer(stream, &system->joint, "joint");
  RWInt(stream, &system->numConstraints, "numConstraints");
  RWInt(stream, &system->maxConstraints, "maxConstraints");
  RWInt(stream, &system->numUnfixedConstraints, "numUnfixedConstraints");
  RWPointer(stream, &system->constraint, "constraint");
  RWByte(stream, &system->isLockedConstraints, "isLockedConstraints");
  RWByte(stream, &system->isUsingSqrtApprox, "isUsingSqrtApprox");
  RWFloat(stream, &system->drag, "drag");
  RWFloat(stream, &system->scale, "scale");
  return 1;
}
DETIP_NATIVE(sub_82244108, mlInfSprSystem_Serialise);

// mlLerp_Serialise(stream, lerp): reads or writes the three rotations and three positions (structures) and both times.
// Returns 1.
int32_t mlLerp_Serialise(serialiseStream_s* stream, mlLerp_s* lerp) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlLerp_s));
  RWStructure(stream, &lerp->rotTarget, "rotTarget", kTypeIdRot, 1, mlRot_Serialise);
  RWStructure(stream, &lerp->rotInitial, "rotInitial", kTypeIdRot, 1, mlRot_Serialise);
  RWStructure(stream, &lerp->rotCurrent, "rotCurrent", kTypeIdRot, 1, mlRot_Serialise);
  RWStructure(stream, &lerp->posInitial, "posInitial", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &lerp->posTarget, "posTarget", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &lerp->posCurrent, "posCurrent", kTypeIdVec, 1, mlVec_Serialise);
  RWFloat(stream, &lerp->secsTotal, "secsTotal");
  RWFloat(stream, &lerp->secsRemain, "secsRemain");
  return 1;
}
DETIP_NATIVE(sub_82245E30, mlLerp_Serialise);

// mlPlane_Serialise(stream, plane): reads or writes x, y, z and dist. Returns 1.
int32_t mlPlane_Serialise(serialiseStream_s* stream, mlPlane_s* plane) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlPlane_s));
  RWFloat(stream, &plane->x, "x");
  RWFloat(stream, &plane->y, "y");
  RWFloat(stream, &plane->z, "z");
  RWFloat(stream, &plane->dist, "dist");
  return 1;
}
DETIP_NATIVE(sub_82248F88, mlPlane_Serialise);

// mlPulse_Serialise(stream, pulse): reads or writes the scales and the pulse's timer and duration. Returns 1.
int32_t mlPulse_Serialise(serialiseStream_s* stream, mlPulse_s* pulse) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlPulse_s));
  RWFloat(stream, &pulse->scale, "scale");
  RWFloat(stream, &pulse->baseScale, "baseScale");
  RWFloat(stream, &pulse->pulseScalar, "pulseScalar");
  RWFloat(stream, &pulse->pulseTimer, "pulseTimer");
  RWFloat(stream, &pulse->pulseDuration, "pulseDuration");
  return 1;
}
DETIP_NATIVE(sub_822492A8, mlPulse_Serialise);

// mlRndClock_Serialise(stream, clock): reads or writes the seconds left and the range (an unregistered structure of
// type 19: min and max). A failed begin clears the range and stops there. Returns 1.
int32_t mlRndClock_Serialise(serialiseStream_s* stream, mlRndClock_s* clock) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlRndClock_s));
  RWFloat(stream, &clock->secsRemain, "secsRemain");
  if (serialiseStreamRW_BeginStructureX(stream, &clock->secsRnd, "secsRnd", kTypeIdRange, 0) == 0) {
    serialiseStreamRW_Failed(stream, &clock->secsRnd, sizeof(clock->secsRnd));
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(clock->secsRnd));
  RWFloat(stream, &clock->secsRnd.min, "min");
  RWFloat(stream, &clock->secsRnd.max, "max");
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_82249A78, mlRndClock_Serialise);

// mlV2_Serialise(stream, v): reads or writes x and y. Returns 1.
int32_t mlV2_Serialise(serialiseStream_s* stream, mlV2_s* v) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlV2_s));
  RWFloat(stream, &v->x, "x");
  RWFloat(stream, &v->y, "y");
  return 1;
}
DETIP_NATIVE(sub_8224ABB8, mlV2_Serialise);

// mlVecPingPong_Serialise(stream, pingPong): reads or writes the three axes' ping pongs (structures). Returns 1.
int32_t mlVecPingPong_Serialise(serialiseStream_s* stream, mlVecPingPong_s* pingPong) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlVecPingPong_s));
  RWStructure(stream, &pingPong->x, "x", kTypeIdFloatPingPong, 1, mlFloatPingPong_Serialise);
  RWStructure(stream, &pingPong->y, "y", kTypeIdFloatPingPong, 1, mlFloatPingPong_Serialise);
  RWStructure(stream, &pingPong->z, "z", kTypeIdFloatPingPong, 1, mlFloatPingPong_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8224B588, mlVecPingPong_Serialise);

// mlVecWibble_Serialise(stream, wibble): reads or writes the rate, phase, base, range and value (vector structures) and
// the tick count. Returns 1.
int32_t mlVecWibble_Serialise(serialiseStream_s* stream, mlVecWibble_s* wibble) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(mlVecWibble_s));
  RWStructure(stream, &wibble->rate, "rate", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &wibble->phase, "phase", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &wibble->base, "base", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &wibble->range, "range", kTypeIdVec, 1, mlVec_Serialise);
  RWStructure(stream, &wibble->value, "value", kTypeIdVec, 1, mlVec_Serialise);
  RWInt(stream, &wibble->modPiTicks, "modPiTicks");
  return 1;
}
DETIP_NATIVE(sub_8224BFF8, mlVecWibble_Serialise);

}  // namespace detip::native::ml
