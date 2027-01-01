#pragma once

// prim, native: what the shapes' _Serialise functions share: their structure type ids and the vector member step.

#include <cstdint>

#include "game/ml/ml_serialise.h"
#include "game/prim/prim.h"
#include "game/prim/prim_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::prim {

// The structure type ids the shapes pass to serialiseStreamRW_BeginStructureX.
inline constexpr uint32_t kTypeIdVec = ml::kTypeIdVec;  // mlVec, also used for an mlRot_s
inline constexpr uint32_t kTypeIdPrimAABox = 9048;
inline constexpr uint32_t kTypeIdPrimCylinder = 9049;
inline constexpr uint32_t kTypeIdPrimOrientedBox = 9050;
inline constexpr uint32_t kTypeIdPrimSphere = 9051;
inline constexpr uint32_t kTypeIdPrimTri = 9052;
inline constexpr uint32_t kTypeIdPrimUnit = 9054;

inline constexpr const char* kNameHead = "head";

// A shape's header as a registered member structure.
inline void SerialiseHead(serialise::serialiseStream_s* stream, PrimUnit_s* head) {
  serialise::RWStructure(stream, head, kNameHead, kTypeIdPrimUnit, 1, PrimUnit_Serialise);
}

// A vector as a registered member structure.
inline void SerialiseVec(serialise::serialiseStream_s* stream, mlVec* vec, const char* name) {
  serialise::RWStructure(stream, vec, name, kTypeIdVec, 1, ml::mlVec_Serialise);
}

}  // namespace detip::native::prim
