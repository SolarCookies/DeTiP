#pragma once

// scene, native: the object area's structures (scene_obj.cpp, scene_obj/ and scene_avatar.cpp): the scene's object
// lists and tick tree, the deflection contacts, the three hit test workspaces, the data the hit tests hand the
// partition's callbacks and the messages the area sends. Names follow the beta PDB; names proposed say so.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::hit {

struct HitResult_s;  // one hit of a collision query (game/hit/hit_types.h)

}  // namespace detip::native::hit

namespace detip::native::ml {

struct mlFrustum_s;  // frustum3d (ml/ml_isect.h)

}  // namespace detip::native::ml

namespace detip::native::scene {

// sceneObjWorkspace_s: the scene's object lists (sceneMainWorkspace_s +0x620, 112 bytes). The avatar lists link the
// avatars' own nodes: the avatar list and the insert list their avatarListNode, the delete list their deleteListNode,
// the dynamic list their dynamicListNode, the tick tree their tickTreeNode. The background list links a background's
// node 2400 bytes into it.
struct sceneObjWorkspace_s {
  ds::dsLinkedListNode_s avatarListSentinel;
  ds::dsLinkedListNode_s avatarRemoteListSentinel;
  ds::dsLinkedListNode_s avatarNetSyncUpdateListSentinel;
  ds::dsLinkedListNode_s cameraListSentinel[3];
  ds::dsLinkedListNode_s insertListSentinel;  // the avatars made during the tick, waiting for sceneObjInsertAvatars
  ds::dsTreeNode_s tickTreeSentinel;
  ds::dsLinkedListNode_s backgroundListSentinel;
  ds::dsLinkedListNode_s actorListSentinel;
  ds::dsLinkedListNode_s deleteListSentinel;
  ds::dsLinkedListNode_s dynamicListSentinel;
  ds::dsLinkedListNode_s netSyncUpdateListSentinel;
};

// sceneObjDeflectWorkspace_s: the contacts of the last deflection (sceneMainWorkspace_s +0x690, 136 bytes).
inline constexpr int kSceneObjDeflectContacts = 8;
struct sceneObjDeflectWorkspace_s {
  Ptr<app::appScene_s> scene;
  int32_t numContactAvatars;
  Ptr<avatar::avatarInst_s> contactAvatars[kSceneObjDeflectContacts];
  ml::mlVec pointsOfContact[kSceneObjDeflectContacts];
};

// An object a hit test hit and the results it gave (name proposed): the result list stays with its slot from test to
// test and is emptied when the slot is used again.
struct sceneObjHitContact_s {
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<ds::dsList_s> hitResultList;  // of hit::HitResult_s
};

// sceneObjHitWorkspace_s: one hit test workspace (276 bytes): the objects the last test hit and their result lists, its
// index among the scene's three (the partition lock slot it holds) and the objects the tests skip.
inline constexpr int kSceneObjHitContacts = 32;
struct sceneObjHitWorkspace_s {
  Ptr<app::appScene_s> scene;
  int32_t numContacts;
  sceneObjHitContact_s contacts[kSceneObjHitContacts];
  int32_t index;
  Ptr<ds::dsList_s> ignoreList;  // of Ptr<avatar::avatarInst_s>
  uint8_t unknown_110[4];
};

// sceneObjHitWorkspaceMain_s: the scene's three hit test workspaces (sceneMainWorkspace_s +0x718, 832 bytes).
inline constexpr int kSceneObjHitWorkspaces = 3;
struct sceneObjHitWorkspaceMain_s {
  Ptr<app::appScene_s> scene;
  sceneObjHitWorkspace_s workspaces[kSceneObjHitWorkspaces];
};

// What each volume hit test hands the scene partition's callback for every object it finds (locals of the tests, so
// plain pointers; names proposed).

// sceneObjHitTestMovingPointVol: the move, the surfaces, the result the nearest hit fills and the object it was on.
struct sceneObjHitMovingPointVolData_s {
  const ml::mlVec* from;
  ml::mlVec* to;  // cut short at each hit
  uint32_t mask;
  hit::HitResult_s* result;
  avatar::avatarInst_s* hit;
  sceneObjHitWorkspace_s* workspace;
};

// sceneObjHitTestMovingPointVolGrab: the move and where it ends, every object it crosses being kept.
struct sceneObjHitMovingPointVolGrabData_s {
  const ml::mlVec* from;
  ml::mlVec* to;            // put back to end before each object's test
  const ml::mlVec* end;
  uint32_t mask;
  sceneObjHitWorkspace_s* workspace;
};

// sceneObjHitTestMovingSphereVol: as the moving point's, with the sphere's radius.
struct sceneObjHitMovingSphereVolData_s {
  const ml::mlVec* from;
  ml::mlVec* to;
  float radius;
  uint32_t mask;
  hit::HitResult_s* result;
  avatar::avatarInst_s* hit;
  sceneObjHitWorkspace_s* workspace;
};

// sceneObjHitTestMovingSphereVolGrab: as the moving point's grab, with the sphere's radius.
struct sceneObjHitMovingSphereVolGrabData_s {
  const ml::mlVec* from;
  ml::mlVec* to;
  const ml::mlVec* end;
  float radius;
  uint32_t mask;
  sceneObjHitWorkspace_s* workspace;
};

// sceneObjHitTestStaticSphereVol: the sphere and the surfaces.
struct sceneObjHitStaticSphereVolData_s {
  const ml::mlVec* centre;
  float radius;
  uint32_t mask;
  sceneObjHitWorkspace_s* workspace;
};

// The frustum test's data (sceneObjHitTestFrustumVolCallback): the frustum, the surfaces it finds and those that keep
// an avatar out.
struct sceneObjHitFrustumVolData_s {
  const ml::mlFrustum_s* frustum;
  uint32_t mask;
  uint32_t excludeMask;
  sceneObjHitWorkspace_s* workspace;
};

// The messages the area sends (objMsg_e; names proposed).

// objMsgId_Avatar_SceneInsert (44): an avatar made during the tick told the scene it is in.
inline constexpr uint32_t kObjMsgAvatarSceneInsert = 44;
struct sceneObjMsgSceneInsert_s {
  obj::objMsg_s head;
  Ptr<app::appScene_s> scene;
};

// objMsgId_Scene_AvatarRemoved (160) and objMsgId_Scene_AvatarDeleted (161): an avatar leaving its scene, and going for
// good.
inline constexpr uint32_t kObjMsgSceneAvatarRemoved = 160;
inline constexpr uint32_t kObjMsgSceneAvatarDeleted = 161;
struct sceneObjMsgAvatarRemoved_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
};

// objMsgId_Scene_Begin (163) and objMsgId_Scene_End (167), which carry nothing.
inline constexpr uint32_t kObjMsgSceneBegin = 163;
inline constexpr uint32_t kObjMsgSceneEnd = 167;

// A message sceneObjMsgSendToAllInRadius sends, as far as it touches it: the word at +8 it sets while an avatar of
// pinata tag 499 is beyond the outer radius. The senders' own messages (the ground level changed message) share it.
struct sceneObjMsgInRadius_s {
  obj::objMsg_s head;
  uint32_t value;
  uint32_t outside;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneObjWorkspace_s) == 112 && sizeof(sceneObjDeflectWorkspace_s) == 136 && sizeof(sceneObjHitWorkspace_s) == 276 && sizeof(sceneObjHitWorkspaceMain_s) == 832);
static_assert(offsetof(sceneObjWorkspace_s, insertListSentinel) == 0x30 && offsetof(sceneObjWorkspace_s, tickTreeSentinel) == 0x38 && offsetof(sceneObjWorkspace_s, backgroundListSentinel) == 0x48);
static_assert(offsetof(sceneObjWorkspace_s, deleteListSentinel) == 0x58 && offsetof(sceneObjWorkspace_s, dynamicListSentinel) == 0x60 && offsetof(sceneObjDeflectWorkspace_s, pointsOfContact) == 0x28);
static_assert(offsetof(sceneObjHitWorkspace_s, contacts) == 0x08 && offsetof(sceneObjHitWorkspace_s, index) == 0x108 && offsetof(sceneObjHitWorkspace_s, ignoreList) == 0x10C);
static_assert(sizeof(sceneObjMsgSceneInsert_s) == 8 && sizeof(sceneObjMsgAvatarRemoved_s) == 12 && sizeof(sceneObjMsgInRadius_s) == 12);
#endif

}  // namespace detip::native::scene
