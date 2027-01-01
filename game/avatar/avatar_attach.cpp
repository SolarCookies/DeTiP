// avatar_attach, native: avatars hung on another avatar: on its basis, a joint or a locator, their basis built each
// tick and their place in the scene's tick tree under the parent.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ds/ds_tree.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/serialise/serialise.h"
#include "ml/ml_mtx_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

using namespace serialise;

namespace {

constexpr uint32_t kStructureNodeType = 19;

constexpr mlVec kVecOrigin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760
constexpr mlRot_s kRotZero = {0.0f, 0.0f, 0.0f};  // 0x8211A2EC

// The mode the attach is in, or will be in once its wanted parent takes it.
uint8_t CurrentMode(const avatarAttach_s* attach) {
  return attach->wantedParent != nullptr ? attach->wantedMode : attach->mode;
}

// The length of the basis' first row: the scale the parent space applies. 0 for a zero row.
float BasisScale(const avatarAttach_s* attach) {
  return Length(Row(attach->basis, 0));
}

// The pose of an avatar's model in the active scene's pose buffer (stage 1 ActiveModelPose, glModelGetPose inlined).
anim::animPose_s* ModelPose(const avatarInst_s* inst) {
  return gl::glModelGetPose(inst->_model.draw);
}

}  // namespace

// avatarAttach_Serialise(stream, attach): the modes, flags and wanted parent, then the data union as the current mode
// reads it (a joint index, a parent unit, or both units). A failed data structure is cleared on a read.
int32_t avatarAttach_Serialise(serialiseStream_s* stream, avatarAttach_s* attach) {
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarAttach_s)));
  RWByte(stream, &attach->mode, "mode");
  RWByte(stream, &attach->wantedMode, "wantedMode");
  RWByte(stream, &attach->flags, "flags");
  RWPointer(stream, &attach->wantedParent, "wantedParent");
  avatarAttachData_s* data = &attach->data;
  if (serialiseStreamRW_BeginStructureX(stream, data, "data", kStructureNodeType, 0) == 0) {
    serialiseStreamRW_Failed(stream, data, static_cast<uint32_t>(sizeof(avatarAttachData_s)));
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarAttachData_s)));
  const uint8_t mode = CurrentMode(attach);
  if (mode != kAttachModeJoint && mode != kAttachModeParentLocator && mode != kAttachModeLocatorToLocator) {
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (serialiseStreamRW_BeginStructureX(stream, data, "joint", kStructureNodeType, 0) == 0) {
    // The original's inlined clear of 4 bytes.
    if (stream->streamType == kStreamRead && data != nullptr) {
      data->joint = 0;
    }
    stream->success = 0;
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(data->joint)));
  if (mode == kAttachModeLocatorToLocator) {
    RWPointer(stream, &data->parentLocator, "parentUnit");
    RWPointer(stream, &data->avatarLocator, "avatarUnit");
  } else if (mode == kAttachModeParentLocator) {
    RWPointer(stream, &data->parentLocator, "unit");
  } else {
    RWInt(stream, &data->joint, "index");
  }
  serialiseStreamRW_EndStructureX2(stream);
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821DEDB8, avatarAttach_Serialise);

// avatarAttachDetachFromParent(inst): the avatar let go of its parent where it hangs now: its world position, the
// parent's rotation and its scale in the parent's space over the parent's model scale.
void avatarAttachDetachFromParent(avatarInst_s* inst) {
  avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    return;
  }
  avatarInst_s* parent = AttachParent(inst);
  if (parent == nullptr) {
    return;
  }
  mlVec position;
  avatarPosGet(inst, &position);
  const float scale = BasisScale(attach);
  const float ownScale = inst->scale.z;
  const float parentScale = parent->_model.scale.z;
  avatarAttach_meMatureAvatarBasedOnStatus(inst, parent, attach);
  gl::glMemFree(attach);
  inst->_attach = nullptr;
  mlRot_s rotation;
  avatarRotGetPYR(parent, &rotation);
  const float relative = scale / parentScale;
  avatarAttach_meUpdateAvatar(inst, &position, &rotation, relative * ownScale);
}
DETIP_NATIVE(sub_821DF1E0, avatarAttachDetachFromParent);

// avatarAttachDetachLocatorFromParent(inst): as avatarAttachDetachFromParent, but the avatar is placed and turned as
// its first locator (id 1).
void avatarAttachDetachLocatorFromParent(avatarInst_s* inst) {
  avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    return;
  }
  avatarInst_s* parent = AttachParent(inst);
  if (parent == nullptr) {
    return;
  }
  const float ownScale = inst->scale.z;
  const float relative = BasisScale(attach) / parent->_model.scale.z;
  avatarAttach_meMatureAvatarBasedOnStatus(inst, parent, attach);
  gl::glMemFree(attach);
  inst->_attach = nullptr;
  const db::dbLocatorUnit_s* locator = avatarModelLocatorGetFirst(inst, 1);
  mlRot_s rotation;
  avatarModelLocatorGetRotation(inst, locator, &rotation);
  model::modelInst_s* model = inst->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  mlVec position;
  db::dbLocatorGetPosition(locator, &inst->_mtx.basis, pose, &position);
  avatarAttach_meUpdateAvatar(inst, &position, &rotation, relative * ownScale);
}
DETIP_NATIVE(sub_821DF2D0, avatarAttachDetachLocatorFromParent);

// avatarAttachBuildBasisMtx(inst): the attach basis for its mode, normalised to scale 1 unless the flags keep the
// scale, and its inverse. The avatar must be attached. (The original hands mlMtxBasisMeRescale 1.0 in f1, which it
// does not read.)
void avatarAttachBuildBasisMtx(avatarInst_s* inst) {
  avatarAttach_s* attach = inst->_attach;
  mlMtx44* basis = &attach->basis;
  switch (CurrentMode(attach)) {
    case kAttachModeParentBasis: {
      const mlMtx44* parentBasis = &AttachParent(inst)->_mtx.basis;
      if (parentBasis != basis) {
        *basis = *parentBasis;
      }
      break;
    }
    case kAttachModeJoint:
      meBuildBasisMtxForJoint(inst, basis, attach->data.joint);
      break;
    case kAttachModeParentLocator:
      meBuildBasisMtxForWpToLocator(inst, basis, attach->data.parentLocator);
      break;
    case kAttachModeLocatorToLocator:
      meBuildBasisMtxForLocatorToLocator(inst, basis, attach->data.avatarLocator, attach->data.parentLocator);
      break;
    default:
      break;
  }
  if ((attach->flags & kAttachFlagKeepScale) == 0) {
    ml::mlMtxBasisMeRescale(basis);
  }
  d3dx::D3DXMatrixInverse(&attach->invBasis, nullptr, basis);
}
DETIP_NATIVE(sub_821DF3F8, avatarAttachBuildBasisMtx);

// avatarAttachSetWantedAvatarLocatorToParentLocator(inst, parent, avatarUnit, parentUnit): the avatar to hang its
// locator avatarUnit on the parent's parentUnit once inserted; until then its basis is the parent's locator.
void avatarAttachSetWantedAvatarLocatorToParentLocator(avatarInst_s* inst, avatarInst_s* parent, const db::dbLocatorUnit_s* avatarUnit, const db::dbLocatorUnit_s* parentUnit) {
  if (parent == nullptr) {
    return;
  }
  if (meAllocAttachStructure(inst) == nullptr) {
    return;
  }
  avatarAttach_s* attach = inst->_attach;
  attach->wantedMode = kAttachModeLocatorToLocator;
  attach->wantedParent = parent;
  attach->flags = 0;
  attach->data.avatarLocator = avatarUnit;
  attach->data.parentLocator = parentUnit;
  avatarMtxBuild(parent);
  meBuildBasisMtxForWpToLocator(inst, &inst->_mtx.basis, parentUnit);
}
DETIP_NATIVE(sub_821DF520, avatarAttachSetWantedAvatarLocatorToParentLocator);

// avatarAttachSceneInsert(inst): a waiting attach taken up: the avatar moved under its wanted parent in the tick tree
// (its own children follow it), its local position and rotation reset and its matrices rebuilt.
void avatarAttachSceneInsert(avatarInst_s* inst) {
  avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    return;
  }
  attach->mode = attach->wantedMode;
  avatarInst_s* parent = attach->wantedParent;
  scene::sceneTickTree_s* tree = scene::sceneMainGetTickTree(inst->scene);
  ds::dsTreeNode_s* child = inst->tickTreeNode.childPtr;
  inst->tickTreeNode.childPtr = nullptr;
  ds::dsTreeNodeRemove(&inst->tickTreeNode);
  scene::sceneObjTickTreeInsertAvatarAsChild(tree, inst, parent);
  if (child != nullptr) {
    scene::sceneObjTickTreeInsertAvatarAsChild(tree, AvatarOfTickTreeNode(child), inst);
  }
  avatarPosSetLocal(inst, &kVecOrigin);
  avatarRotSetPYR(inst, &kRotZero);
  avatarMtxBuild(inst);
  attach->wantedParent = nullptr;
}
DETIP_NATIVE(sub_821DF590, avatarAttachSceneInsert);

// meAllocAttachStructure(inst): the avatar's attach, allocated cleared with identity matrices the first time. The IDA
// name avatarAttachSetWantedAvatarWpToParentLocator is the beta's caller, inlined in retail.
avatarAttach_s* meAllocAttachStructure(avatarInst_s* inst) {
  if (inst->_attach == nullptr) {
    avatarAttach_s* attach = static_cast<avatarAttach_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(avatarAttach_s))));
    inst->_attach = attach;
    if (attach != nullptr) {
      gl::glMemClear1(attach, 0, static_cast<uint32_t>(sizeof(avatarAttach_s)));
      ml::mlMtxIdentity(&inst->_attach->basis);
      ml::mlMtxIdentity(&inst->_attach->invBasis);
    }
  }
  return inst->_attach;
}
DETIP_NATIVE(sub_821DF630, meAllocAttachStructure);

// meBuildBasisMtxForJoint(inst, mtx, joint): mtx = the parent's basis times its pose matrix of joint, at the position
// of joint in the avatar's own first skeleton. Uses the matrix stack. (The original passes avatarAnimJointGetJointAtIndex
// a third argument, 0, which it does not read; the pose matrix is indexed by the whole joint word, the skeleton's joint
// by its low 16 bits.)
void meBuildBasisMtxForJoint(avatarInst_s* inst, mlMtx44* mtx, uint32_t joint) {
  avatarInst_s* parent = AttachParent(inst);
  const anim::animPose_s* pose = ModelPose(parent);
  const float* position = avatarAnimJointGetJointAtIndex(inst, joint & 0xFFFFu)->worldPosition;
  ml::mlMtxStackResetWith(&parent->_mtx.basis);
  const mlMtx44* jointMtx = reinterpret_cast<const mlMtx44*>(reinterpret_cast<const uint8_t*>(pose) + sizeof(anim::animPose_s) + (joint << 6));
  mlMtx44* top = ml::mlMtxStackGetThread()->top;
  d3dx::D3DXMatrixMultiply(top, jointMtx, top);
  ml::mlMtxStackTranslate(position[0], position[1], position[2]);
  const mlMtx44* result = ml::mlMtxStackGetThread()->top;
  if (result != mtx) {
    *mtx = *result;
  }
}
DETIP_NATIVE(sub_821DF6A8, meBuildBasisMtxForJoint);

// meBuildBasisMtxForWpToLocator(inst, mtx, parentUnit): mtx = the parent's locator matrix in the world. (The original
// returns what dbLocatorGetMtx returns, which no caller reads.)
void meBuildBasisMtxForWpToLocator(avatarInst_s* inst, mlMtx44* mtx, const db::dbLocatorUnit_s* parentUnit) {
  avatarInst_s* parent = AttachParent(inst);
  const anim::animPose_s* pose = ModelPose(parent);
  db::dbLocatorGetMtx(parentUnit, &parent->_mtx.basis, pose, mtx);
}
DETIP_NATIVE(sub_821DF7D0, meBuildBasisMtxForWpToLocator);

// meBuildBasisMtxForLocatorToLocator(inst, mtx, avatarUnit, parentUnit): the parent's locator matrix, moved by how far
// the avatar's own locator is from the avatar, so that locator meets the parent's.
void meBuildBasisMtxForLocatorToLocator(avatarInst_s* inst, mlMtx44* mtx, const db::dbLocatorUnit_s* avatarUnit, const db::dbLocatorUnit_s* parentUnit) {
  avatarInst_s* parent = AttachParent(inst);
  const anim::animPose_s* parentPose = ModelPose(parent);
  mlMtx44 local;
  db::dbLocatorGetMtx(parentUnit, &parent->_mtx.basis, parentPose, &local);
  const anim::animPose_s* ownPose = ModelPose(inst);
  mlVec position;
  avatarPosGet(inst, &position);
  mlVec locatorPosition;
  db::dbLocatorGetPosition(avatarUnit, &inst->_mtx.basis, ownPose, &locatorPosition);
  const mlVec offset = position - locatorPosition;
  local.m[3][0] += offset.x;
  local.m[3][1] += offset.y;
  local.m[3][2] += offset.z;
  *mtx = local;
}
DETIP_NATIVE(sub_821DF868, meBuildBasisMtxForLocatorToLocator);

// avatarAttach_meUpdateAvatar(inst, pos, pyr, scale): the avatar set to pos, pyr and a uniform scale (dirtying the
// scale when it changed) and its matrices rebuilt.
void avatarAttach_meUpdateAvatar(avatarInst_s* inst, const mlVec* pos, const mlRot_s* pyr, float scale) {
  avatarRotSetPYR(inst, pyr);
  avatarPosSet(inst, pos);
  mlVec& current = inst->scale;
  if (!(current.x == scale) || !(current.y == scale) || !(current.z == scale)) {
    const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags;
    current = {scale, scale, scale};
    inst->_mtx.isValid = 0;
    inst->objectInstance._netsync.actualDirtyFlags = flags | kDirtyScale;
  }
  avatarMtxBuild(inst);
}
DETIP_NATIVE(sub_821DF9F8, avatarAttach_meUpdateAvatar);

// avatarAttach_meMatureAvatarBasedOnStatus(inst, parent, attach): a detaching avatar's tick tree node moved from under
// parent to beside it, its children inserted back under it; an avatar still waiting for its parent only rebuilds its
// matrices. The attach argument is not read.
void avatarAttach_meMatureAvatarBasedOnStatus(avatarInst_s* inst, avatarInst_s* parent, avatarAttach_s* attach) {
  const avatarAttach_s* own = inst->_attach;
  if (own == nullptr) {
    return;
  }
  if (own->wantedParent != nullptr) {
    avatarMtxBuild(inst);
    return;
  }
  ds::dsTreeNode_s& node = inst->tickTreeNode;
  ds::dsTreeNode_s* child = node.childPtr;
  node.childPtr = nullptr;
  scene::sceneTickTree_s* tree = scene::sceneMainGetTickTree(inst->scene);
  ds::dsTreeNodeRemove(&node);
  ds::dsTreeNode_s& parentNode = parent->tickTreeNode;
  node.parentPtr = parentNode.parentPtr;
  node.nextSiblingPtr = parentNode.nextSiblingPtr;
  node.prevSiblingPtr = &parentNode;
  ds::dsTreeNode_s* next = parentNode.nextSiblingPtr;
  if (next != nullptr) {
    next->prevSiblingPtr = &node;
  }
  parentNode.nextSiblingPtr = &node;
  if (child != nullptr) {
    scene::sceneObjTickTreeInsertAvatarAsChild(tree, AvatarOfTickTreeNode(child), inst);
  }
}
DETIP_NATIVE(sub_821DFA98, avatarAttach_meMatureAvatarBasedOnStatus);

}  // namespace detip::native::avatar
