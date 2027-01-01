// scene_avatar, native: putting avatars into a scene and taking them out again, with the avatars attached to them.

#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/avatars/game_objects.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};    // mlVecConstOrigin, 0x820EB760
constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};  // zeroRot, 0x8211A2EC

}  // namespace

// sceneAvatarInsert(scene, objParamsAid, pos, rot, scale): a new avatar in scene from a copy of the parameters asset
// objParamsAid, at pos (the origin without), turned by rot (none without) and scaled; the copy is freed after. Null when
// the parameters do not open.
avatar::avatarInst_s* sceneAvatarInsert(app::appScene_s* scene, const uint8_t* objParamsAid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale) {
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(objParamsAid);
  if (params == nullptr) {
    return nullptr;
  }
  avatar::avatarParams_s* avatarParams = reinterpret_cast<avatar::avatarParams_s*>(params);
  const ml::mlVec* at = pos != nullptr ? pos : &kOrigin;
  ml::mlVec* position = avatar::avatarParamsGetPosition(avatarParams);
  *position = *at;
  const ml::mlRot_s* turn = rot != nullptr ? rot : &kZeroRot;
  ml::mlRot_s* rotation = avatar::avatarParamsGetRotation(avatarParams);
  *rotation = *turn;
  params->scene = scene;
  *avatar::avatarParamsGetScale(avatarParams) = scale;
  avatar::avatarInst_s* avatar = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(params));
  gl::glMemFree(params);
  return avatar;
}
DETIP_NATIVE(sub_8225D7B8, sceneAvatarInsert);

// sceneAvatarRemoveInstX(avatar): the avatar and every avatar attached to it out of the scene, unless already going.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar) {
  if (avatar::avatarInstGetIsRemoved(avatar) != 0) {
    return;
  }
  meRecursiveRemove(avatar::avatarInstGetTickTreeNode(avatar)->childPtr, avatar);
  meRemoveInst(avatar);
}
DETIP_NATIVE(sub_8225D888, sceneAvatarRemoveInstX);

// meRemoveInst(avatar): an avatar in no scene deleted at once; one in a scene, unless already going, told the scene
// ends for it (unless private), put on the delete list and unlinked from the scene's dynamic avatars.
void meRemoveInst(avatar::avatarInst_s* avatar) {
  modding::avatars::ObjectLeaves(avatar);  // native only
  if (avatar::avatarInstGetScene(avatar) == nullptr) {
    obj::objFactoryDeleteInst(avatar::avatarInstAsObj(avatar));
    return;
  }
  if (avatar::avatarInstGetIsRemoved(avatar) != 0) {
    return;
  }
  if (avatar::avatarInstGetPrivateFlag(avatar) == 0) {
    obj::objMsg_s msg{};
    obj::objMsgInit(&msg, kObjMsgSceneEnd);
    obj::objInstSendMsg(avatar::avatarInstAsObj(avatar), &msg);
  }
  if (avatar::avatarInstGetIsRemoved(avatar) == 0) {
    avatar::_avatarInstAddToDeleteList(avatar);
  }
  // The dynamic list's node (+2344), not the avatar list's: the avatar stays in the scene's avatars until the delete
  // list is purged, so it hears its own removal (message 160) and leaves the partition cubes.
  ds::dsLinkedListNode_s* node = avatar::avatarInstGetDynamicListNode(avatar);
  ds::dsLinkedListNode_s* previous = node->prevPtr;
  if (previous == nullptr) {
    return;
  }
  previous->nextPtr = node->nextPtr;
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
}
DETIP_NATIVE(sub_8225D8D0, meRemoveInst);

// meRecursiveRemove(node, parent): every avatar attached from tick tree node on, the avatars attached to each first,
// out of the scene. The retail linker put it after the scene controller's net sync code; it is the beta's scene_avatar
// helper. parent is passed down and not read.
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent) {
  while (node != nullptr) {
    ds::dsTreeNode_s* children = node->childPtr;
    if (children != nullptr) {
      meRecursiveRemove(children, parent);
    }
    avatar::avatarInst_s* avatar = avatar::avatarInstFromTickTreeNode(node);
    node = node->nextSiblingPtr;
    meRemoveInst(avatar);
  }
}
DETIP_NATIVE(sub_8225D9A8, meRecursiveRemove);

}  // namespace detip::native::scene
