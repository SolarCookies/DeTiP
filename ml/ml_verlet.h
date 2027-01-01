#pragma once

// ml_verlet, native: Verlet particle systems, particles that keep their last position instead of a velocity, joined by
// constraints between pairs of them.
//
// Stage 1 gives the system, its particles and its constraints proposed names of their own (mlVerlet_s and friends);
// they are the beta's infinite spring system (mlInfSprSystem_s, mlInfSprJoint_s, mlInfSprConstraint_s) field for field,
// so the native versions take those.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::ml {

// The system whose constraints are being sorted, for mlVerletConstraintCompare (Me_103.globalSpringSystemPtr, guest
// 0x83D3CAB0). Set around the sort by mlInfSprSortConstraints, null otherwise.
extern mlInfSprSystem_s* globalSpringSystemPtr;

void mlInfSprVerlet(const mlInfSprSystem_s* system);
void mlVerletIntegrate(mlInfSprSystem_s* system, float dt);
void mlVerletTransform(mlInfSprSystem_s* system, const mlMtx44* m);
int32_t mlVerletConstraintCompare(const mlInfSprConstraint_s* a, const mlInfSprConstraint_s* b);

}  // namespace detip::native::ml
