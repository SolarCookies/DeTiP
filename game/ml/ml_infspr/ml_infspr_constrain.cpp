// ml_infspr_constrain, native: the constraints of an infinite spring system, sorted so the ones between free joints
// come first.

#include "core/native.h"
#include "game/ml/ml_rest.h"
#include "lib/crt/crt.h"
#include "ml/ml_verlet.h"

namespace detip::native::ml {

namespace {

int32_t CompareConstraints(const void* a, const void* b) {
  return mlVerletConstraintCompare(static_cast<const mlInfSprConstraint_s*>(a), static_cast<const mlInfSprConstraint_s*>(b));
}

}  // namespace

// mlInfSprSortConstraints(system): once per system (it locks the constraints), the constraints sorted by
// mlVerletConstraintCompare, numUnfixedConstraints set to the index of the first one that touches a fixed joint (all of
// them when none does), and each constraint's joint pointers set from its joint indices.
void mlInfSprSortConstraints(mlInfSprSystem_s* system) {
  if (system->isLockedConstraints != 0) {
    return;
  }
  system->isLockedConstraints = 1;
  globalSpringSystemPtr = system;
  crt::qsort(system->constraint, system->numConstraints, sizeof(mlInfSprConstraint_s), CompareConstraints);
  globalSpringSystemPtr = nullptr;
  const uint32_t count = system->numConstraints;
  system->numUnfixedConstraints = count;
  if (count != 0) {
    const mlInfSprConstraint_s* const constraints = system->constraint;
    const mlInfSprJoint_s* const joints = system->joint;
    uint32_t i = 0;
    do {
      if (joints[constraints[i].index1].isFixed != 0 || joints[constraints[i].index2].isFixed != 0) {
        system->numUnfixedConstraints = i;
        break;
      }
      ++i;
    } while (i < system->numConstraints);
  }
  if (count == 0) {
    return;
  }
  uint32_t i = 0;
  do {
    system->constraint[i].joint1Ptr = &system->joint[system->constraint[i].index1];
    system->constraint[i].joint2Ptr = &system->joint[system->constraint[i].index2];
    ++i;
  } while (i < system->numConstraints);
}
DETIP_NATIVE(sub_822436B0, mlInfSprSortConstraints);

}  // namespace detip::native::ml
