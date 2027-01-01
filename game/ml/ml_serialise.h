#pragma once

// ml, native: the maths library's _Serialise functions (stage 1 game/ml/ml_serialise.h has the stage 1 steps). Each
// sets the size of the structure it is in, then reads or writes each field by name; stub and undefined streams skip
// the fields. A module saves one of these types as a structure through RWStructure with the type id below.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::ml {

// The structure type ids the maths library's types are saved under.
inline constexpr uint32_t kTypeIdRot = 1011;  // mlRot_s
inline constexpr uint32_t kTypeIdVec = 1014;  // mlVec
inline constexpr uint32_t kTypeIdFloatPingPong = 9038;  // mlFloatPingPong_s
inline constexpr uint32_t kTypeIdRange = 19;  // a min and max pair (mlRndClock_s.secsRnd)

int32_t mlVec_Serialise(serialise::serialiseStream_s* stream, mlVec* vec);
int32_t mlQuat_Serialise(serialise::serialiseStream_s* stream, mlQuat* quat);
int32_t mlRot_Serialise(serialise::serialiseStream_s* stream, mlRot_s* rot);
int32_t mlMtx_Serialise(serialise::serialiseStream_s* stream, mlMtx44* mtx);
int32_t mlColour_Serialise(serialise::serialiseStream_s* stream, mlColour_s* colour);
int32_t mlEnvelope_Serialise(serialise::serialiseStream_s* stream, mlEnvelope_s* envelope);
int32_t mlFloatBlend_Serialise(serialise::serialiseStream_s* stream, mlFloatBlend_s* blend);
int32_t mlFloatPingPong_Serialise(serialise::serialiseStream_s* stream, mlFloatPingPong_s* pingPong);
int32_t mlFloatColour_Serialise(serialise::serialiseStream_s* stream, mlFloatColour_s* colour);
int32_t mlIntVec_Serialise(serialise::serialiseStream_s* stream, mlIntVec_s* vec);
int32_t mlInfSprJoint_Serialise(serialise::serialiseStream_s* stream, mlInfSprJoint_s* joint);
int32_t mlInfSprConstraint_Serialise(serialise::serialiseStream_s* stream, mlInfSprConstraint_s* constraint);
int32_t mlInfSprSystem_Serialise(serialise::serialiseStream_s* stream, mlInfSprSystem_s* system);
int32_t mlLerp_Serialise(serialise::serialiseStream_s* stream, mlLerp_s* lerp);
int32_t mlPlane_Serialise(serialise::serialiseStream_s* stream, mlPlane_s* plane);
int32_t mlPulse_Serialise(serialise::serialiseStream_s* stream, mlPulse_s* pulse);
int32_t mlRndClock_Serialise(serialise::serialiseStream_s* stream, mlRndClock_s* clock);
int32_t mlV2_Serialise(serialise::serialiseStream_s* stream, mlV2_s* v);
int32_t mlVecPingPong_Serialise(serialise::serialiseStream_s* stream, mlVecPingPong_s* pingPong);
int32_t mlVecWibble_Serialise(serialise::serialiseStream_s* stream, mlVecWibble_s* wibble);

}  // namespace detip::native::ml
