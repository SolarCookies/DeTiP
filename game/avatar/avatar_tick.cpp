// avatar_tick, native: an avatar's tick: its previous position kept, its model's pose carried into the scene's pose
// buffer, and its animation, skeleton, expression, model, emitters, look ats, path object and net sync ticked.

#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/obj/obj.h"

namespace detip::native::avatar {

namespace {

constexpr int32_t kHideBroken = 0x10000;  // a hide count the original traps on (a debug check left in retail)

// The bytes of a pose: its header and a matrix per joint of its first count.
uint32_t PoseBytes(const anim::animPose_s* pose) {
  return (static_cast<uint32_t>(pose->numExtendedJoints) * static_cast<uint32_t>(sizeof(mlMtx44))) + static_cast<uint32_t>(sizeof(anim::animPose_s));
}

// A model asked to (its double buffered pose dirty word) gets the other pose buffer's standard pose copied into the
// active scene's current one. Without an active scene the original reads the buffer index from address 196; natively
// that is buffer 0.
void CopyModelPose(model::modelInst_s* model) {
  app::appScene_s* scene = app::appSceneGetActiveScene();
  const uint32_t index = scene != nullptr ? app::appSceneGetPoseIndex(scene) : 0u;
  const uint32_t other = index == 0 ? 1u : 0u;
  anim::animPose_s* dst = gl::glModelGetPoseStandard(model, index);
  anim::animPose_s* src = gl::glModelGetPoseStandard(model, other);
  const uint32_t size = PoseBytes(dst);
  if (size != 0 && dst != src) {
    std::memcpy(dst, src, size);
  }
  *gl::glModelGetDoubleBufferedPoseDirty(model) = 0;
}

}  // namespace

// _avatarTickInst(avatar): the avatar's per frame update. Avatars ticked by the anim manager (animManagerList not -1)
// leave their animation, skeleton, expressions and model to it; the rest do them here.
void _avatarTickInst(avatarInst_s* inst) {
  inst->prevPosition = inst->position;
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr && static_cast<int32_t>(*gl::glModelGetDoubleBufferedPoseDirty(model)) == 1) {
    CopyModelPose(model);
  }
  const int32_t hide = inst->_draw.hide;
  if (hide > 1 && hide == kHideBroken) {
    // The original traps here (twi); natively the check only clears the count, as the code after the trap does.
    inst->_draw.hide = 0;
  }
  if (inst->animManagerList == -1) {
    if (inst->_anim.mixer != nullptr) {
      avatarAnimUpdateAnimation(inst);
    }
    if (inst->_skeleton.skeleton != nullptr) {
      avatarSkeletonTick(inst);
    }
    if (inst->_expression.numberOfValues > 0) {
      avatarExpressionPostAnimUpdate(inst);
    }
    if (inst->_anim.mixer != nullptr) {
      avatarAnimBuildAnimation(inst);
    }
    if (inst->_expression.numberOfValues > 0) {
      avatarExpressionPostAnimBuild(inst);
    }
    avatarModelTick(inst);
  }
  avatarEmitterTick(inst);
  for (ds::dsLinkedListNode_s* node = inst->_lookat.listSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    scene::sceneLookAtChangeOffset(scene::sceneLookAtFromAvatarNode(node), -1, nullptr);
  }
  avatarPathObjectTick(inst);
  const float age = inst->_lifetime.secs;
  ++inst->_lifetime.ticks;
  inst->_lifetime.secs = inst->_timer.secs + age;
  if (inst->animManagerList == -1) {
    obj::objNetSyncTick(&inst->objectInstance, inst->scene);
  }
}
DETIP_NATIVE(sub_821ECFE0, _avatarTickInst);

}  // namespace detip::native::avatar
