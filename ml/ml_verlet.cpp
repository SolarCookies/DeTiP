// ml_verlet, native: Verlet particle systems, particles that keep their last position instead of a velocity, joined by
// constraints between pairs of them.
//
// mlInfSprVerlet runs in the vector unit in the original, with reciprocals estimated and refined by Newton Raphson
// steps; here they are plain divisions and square roots. The guest's vector unit may flush denormals; host code keeps
// them.

#include "ml/ml_verlet.h"

#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

mlInfSprSystem_s* globalSpringSystemPtr = nullptr;

namespace {

// Whether the joint at index of the system's joints is fixed, as a byte.
uint8_t FixedAt(const mlInfSprSystem_s* system, uint16_t index) {
  return system->joint[index].isFixed;
}

}  // namespace

// stage 1 not verified yet
// mlInfSprVerlet(system): the system's constraints satisfied once, as springs of their rest length (scaled by the
// system's scale). The unfixed constraints, sorted first, move both ends half the stretch towards each other; the rest
// move the end that is not fixed onto the rest length from the fixed one (the first joint counts as the fixed one when
// it is). What the original leaves in the vector registers it never restores has no native counterpart.
void mlInfSprVerlet(const mlInfSprSystem_s* system) {
  const float scale = system->scale;
  uint32_t at = 0;
  for (; at < system->numUnfixedConstraints; ++at) {
    const mlInfSprConstraint_s& spring = system->constraint[at];
    mlVec& second = spring.joint2Ptr->curJointPos;
    mlVec& first = spring.joint1Ptr->curJointPos;
    const float rest = spring.length * scale;
    const mlVec delta = second - first;
    const float length = Length(delta);
    const mlVec move = delta * ((length - rest) / (length * 2.0f));
    first += move;
    second -= move;
  }
  for (; at < system->numConstraints; ++at) {
    const mlInfSprConstraint_s& spring = system->constraint[at];
    const float rest = spring.length * scale;
    const bool first_fixed = spring.joint1Ptr->isFixed != 0;
    const mlVec& from = (first_fixed ? spring.joint1Ptr : spring.joint2Ptr)->curJointPos;
    mlVec& moving = (first_fixed ? spring.joint2Ptr : spring.joint1Ptr)->curJointPos;
    const mlVec offset = moving - from;
    moving = from + offset * (rest / Length(offset));
  }
}
DETIP_NATIVE(sub_822437E8, mlInfSprVerlet);

// mlVerletIntegrate(system, dt): one Verlet step for every joint that is not fixed:
// position += (position - last position) * (1 - drag) + accel * dt^2, and the old position kept as the last
// one.
void mlVerletIntegrate(mlInfSprSystem_s* system, float dt) {
  const float dt_sq = dt * dt;
  const float keep = 1.0f - system->drag;
  for (uint32_t i = 0; i < system->numJoints; ++i) {
    mlInfSprJoint_s& joint = system->joint[i];
    if (joint.isFixed != 0) {
      continue;
    }
    const mlVec place = joint.curJointPos;
    const mlVec step = (place - joint.lastJointPos) * keep + joint.accel * dt_sq;
    joint.curJointPos = step + place;
    joint.lastJointPos = place;
  }
}
DETIP_NATIVE(sub_82243AA8, mlVerletIntegrate);

// mlVerletTransform(system, m): every joint's position and last position moved by m, and system->scale set to the
// length of m's x axis (0 for a zero axis).
void mlVerletTransform(mlInfSprSystem_s* system, const mlMtx44* m) {
  for (uint32_t i = 0; i < system->numJoints; ++i) {
    system->joint[i].curJointPos = TransformPoint(system->joint[i].curJointPos, *m);
    system->joint[i].lastJointPos = TransformPoint(system->joint[i].lastJointPos, *m);
  }
  system->scale = Length(Row(*m, 0));
}
DETIP_NATIVE(sub_82243B78, mlVerletTransform);

// mlVerletConstraintCompare(a, b): the qsort order of the constraints of globalSpringSystemPtr: -1 when a touches no
// fixed joint, else 1 when b touches none, else 0, so the unfixed constraints come first.
int32_t mlVerletConstraintCompare(const mlInfSprConstraint_s* a, const mlInfSprConstraint_s* b) {
  const mlInfSprSystem_s* system = globalSpringSystemPtr;
  if ((FixedAt(system, a->index2) | FixedAt(system, a->index1)) == 0) {
    return -1;
  }
  return (FixedAt(system, b->index2) | FixedAt(system, b->index1)) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82243A30, mlVerletConstraintCompare);

}  // namespace detip::native::ml
