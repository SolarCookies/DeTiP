// avatar_anim_joint, native: where an avatar's joints are: their positions and rotations in the world, from the animated
// skeleton and the model's pose, and joints found by their model reference.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "lib/anim/anim.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

constexpr mlVec kVecOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760

constexpr uint32_t kNoJoint = 255;
constexpr uint32_t kNoRef = 0xFFFFFFFF;

// The controller of a mixer's stream, null for none.
anim::animCtrl_s* StreamCtrl(const anim::animMixer_s* mixer, uint32_t stream) {
  return mixer->streamUnits[stream].anCtrl;
}

// The anim library's state of a controller. Without a controller the original asks about the state at guest address
// 8; natively that is null.
const anim::animState_s* CtrlState(const anim::animCtrl_s* ctrl) {
  return ctrl != nullptr ? &ctrl->state.header : nullptr;
}

// The model's joint index of a model reference, kNoJoint when the model has no reference table (the model asset's
// joint remap table, by reference).
uint32_t JointOfRef(const avatarInst_s* inst, int16_t ref) {
  const uint8_t* table = db::dbModelGetJointRemap(inst->_model.model);
  return table != nullptr ? table[ref] : kNoJoint;
}

// The calling thread's top matrix.
ml::mlMtx44* MatStackTop() {
  return ml::mlMtxStackGetThread()->top;
}

// The avatar's world matrix times the joint's pose matrix, translated to the joint's skeleton position, on top of the
// matrix stack. The pose's joint matrices follow its header. (Without a model the original reads matrices from near
// guest address 0.)
void PushJointMatrix(avatarInst_s* inst, const anim::animPose_s* pose, uint32_t joint, const mlVec* position) {
  ml::mlMtxStackResetWith(&inst->_mtx.basis);
  const ml::mlMtx44* jointMtx = reinterpret_cast<const ml::mlMtx44*>(pose + 1) + (joint & 0xFFFFu);
  ml::mlMtx44* top = MatStackTop();
  d3dx::D3DXMatrixMultiply(top, jointMtx, top);
  ml::mlMtxStackTranslate(position->x, position->y, position->z);
}

// The model's pose, null without a model.
const anim::animPose_s* ModelPose(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// avatarAnimJointGetSkeletonJointPosition(inst, joint, pos, unused, stream): the joint's position in the skeleton of
// the stream's animation (the joint's world position in its bind pose).
void avatarAnimJointGetSkeletonJointPosition(avatarInst_s* inst, uint32_t joint, mlVec* pos, [[maybe_unused]] uint32_t unused, uint32_t stream) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  const anim::animCtrl_s* ctrl = mixer != nullptr ? StreamCtrl(mixer, stream) : nullptr;
  skeleton::skeleton* skel = nullptr;
  anim::animGetSkeleton(CtrlState(ctrl), &skel);
  const float* data = skel->jointBuffer[joint & 0xFFFFu].worldPosition;
  *pos = {data[0], data[1], data[2]};
}
DETIP_NATIVE(sub_821DCFA0, avatarAnimJointGetSkeletonJointPosition);

// avatarAnimJointGetPositionFromRef(inst, ref, pos, stream): the world position of the joint behind a model reference.
// 0 when there is none, or the avatar has no model or the stream no animation.
int32_t avatarAnimJointGetPositionFromRef(avatarInst_s* inst, uint32_t ref, mlVec* pos, uint32_t stream) {
  if (ref == kNoRef || inst->_model.model == nullptr) {
    return 0;
  }
  const uint32_t joint = JointOfRef(inst, static_cast<int16_t>(ref)) & 0xFFu;
  if (joint == kNoJoint) {
    return 0;
  }
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr || StreamCtrl(mixer, stream) == nullptr) {
    return 0;
  }
  avatarAnimJointGetPositionOffset(inst, joint & 0xFFFFu, &kVecOrigin, pos, stream);
  return 1;
}
DETIP_NATIVE(sub_821DD038, avatarAnimJointGetPositionFromRef);

// avatarAnimJointGetPositionOffset(inst, joint, offset, pos, stream): offset in the joint's space taken to the world:
// the avatar's basis times the joint's pose matrix, at the joint's skeleton position. Uses the matrix stack.
void avatarAnimJointGetPositionOffset(avatarInst_s* inst, uint32_t joint, const mlVec* offset, mlVec* pos, uint32_t stream) {
  mlVec position;
  avatarAnimJointGetSkeletonJointPosition(inst, joint, &position, 0, stream);
  PushJointMatrix(inst, ModelPose(inst), joint, &position);
  *pos = TransformPoint(*offset, *MatStackTop());
}
DETIP_NATIVE(sub_821DD0F8, avatarAnimJointGetPositionOffset);

// avatarAnimJointGetRotation(inst, joint, rot, unused): the joint's world rotation, from the same matrix as
// avatarAnimJointGetPositionOffset (the first stream's skeleton). Uses the matrix stack. The original takes three
// arguments; its callers pass a fourth, 0, which it does not read.
void avatarAnimJointGetRotation(avatarInst_s* inst, uint32_t joint, mlRot_s* rot, [[maybe_unused]] uint32_t unused) {
  const anim::animPose_s* pose = ModelPose(inst);
  mlVec position;
  avatarAnimJointGetSkeletonJointPosition(inst, joint, &position, 0, 0);
  PushJointMatrix(inst, pose, joint, &position);
  ml::mlMtxBasisGetRot(MatStackTop(), rot);
}
DETIP_NATIVE(sub_821DD230, avatarAnimJointGetRotation);

// avatarAnimJointGetRotationFromRef(inst, ref, rot): the world rotation of the joint behind a model reference; 0 when
// there is none.
int32_t avatarAnimJointGetRotationFromRef(avatarInst_s* inst, uint32_t ref, mlRot_s* rot) {
  const int16_t ref16 = static_cast<int16_t>(ref);
  if (ref16 == -1 || inst->_model.model == nullptr) {
    return 0;
  }
  const uint32_t joint = JointOfRef(inst, ref16) & 0xFFu;
  if (joint == kNoJoint) {
    return 0;
  }
  avatarAnimJointGetRotation(inst, joint & 0xFFFFu, rot, 0);
  return 1;
}
DETIP_NATIVE(sub_821DD300, avatarAnimJointGetRotationFromRef);

// avatarAnimJointGetJointAtIndex(inst, joint): the anim library's joint of the first stream's skeleton.
const skeleton::skeletonJoint* avatarAnimJointGetJointAtIndex(avatarInst_s* inst, uint32_t joint) {
  const anim::animMixer_s* mixer = inst->_anim.mixer;
  const anim::animCtrl_s* ctrl = mixer != nullptr ? StreamCtrl(mixer, 0) : nullptr;
  skeleton::skeleton* skel = nullptr;
  anim::animGetSkeleton(CtrlState(ctrl), &skel);
  return &skel->jointBuffer[joint & 0xFFFFu];
}
DETIP_NATIVE(sub_821DD390, avatarAnimJointGetJointAtIndex);

}  // namespace detip::native::avatar
