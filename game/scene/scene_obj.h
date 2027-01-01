#pragma once

// scene, native: the functions of the scene's object area that have native versions (scene_obj.cpp, scene_obj/ and
// scene_avatar.cpp), by the source file they mirror. Each is marked with its guest symbol where it is defined.
//
// The area keeps the scene's avatars: the lists and the tick tree their own nodes link them into, the delete list they
// wait on until they can be freed, the messages sent to all of them or to those in a place, deflection (cylinders
// pushed out of the avatars around them) and the hit tests against the background and the avatars' volumes. A test
// locks one of the scene's three hit workspaces (sceneObjHitLock), whose index is also the slot of the partition's
// iteration stamps it uses, and unlocks it when done (sceneObjHitUnlock, inlined by the original).

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::avatar {

struct avatarVolumePole_s;  // a pole of an avatar's volumes, placed in the world (game/avatar)
struct avatarVolumeBox_s;   // a box of an avatar's volumes, placed in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::scene {

// scene_obj.cpp

// Called with the scene and the avatar after each deletion while set (the guest's word at 0x83D3CAE4, which nothing in
// retail sets; name proposed).
using sceneObjDeleteCallback = void (*)(app::appScene_s* scene, avatar::avatarInst_s* avatar);
sceneObjDeleteCallback& sceneObjGetDeleteCallback();

// Each avatar made during the tick told its scene, moved into the avatar and dynamic lists and asked to be synced.
void sceneObjInsertAvatars(sceneObjWorkspace_s* objWorkspace, app::appScene_s* scene);

// Each dynamic avatar told the scene begins.
void sceneObjSendBeginMessageToDynamicAvatars(sceneObjWorkspace_s* objWorkspace);

// Each dynamic avatar taken off the dynamic list and, unless it is being removed, ticked and its matrices built.
void sceneObjTickDynamicAvatars(sceneObjWorkspace_s* objWorkspace);

// The workspace's remote avatar list (+8) and its insert list (+0x30) (names proposed).
ds::dsLinkedListNode_s* sceneObj_meGetOffset8(sceneObjWorkspace_s* workspace);
ds::dsLinkedListNode_s* sceneObj_meGetOffset48(sceneObjWorkspace_s* workspace);

// The avatar hung in the tick tree under parent (at the top without one), first among its siblings.
void sceneObjTickTreeInsertAvatarAsChild(sceneObjWorkspace_s* objWorkspace, avatar::avatarInst_s* avatar, avatar::avatarInst_s* parent);

// The delete list worked through: everyone told of each avatar once, the scene's emitters let go of it, and those due
// (or all, with force) deleted. 0 for an empty list, else 1.
uint32_t sceneObjPurgeDeleteList(sceneObjWorkspace_s* objWorkspace, app::appScene_s* scene, uint32_t force);

// The workspace's delete and dynamic list sentinels. Always 1.
int32_t sceneObjWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneObjWorkspace_s* toBeSerialised);

// scene_avatar.cpp

// A new avatar in the scene from the parameters asset objParamsAid, placed at pos (the origin without), turned by rot
// (none without) and scaled. Null when the parameters do not open.
avatar::avatarInst_s* sceneAvatarInsert(app::appScene_s* scene, const uint8_t* objParamsAid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale);

// The avatar and every avatar attached to it out of the scene, unless it is already going.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// An avatar in no scene deleted at once; one in a scene told it ends, put on the delete list and unlinked from the
// scene's avatars.
void meRemoveInst(avatar::avatarInst_s* avatar);

// Every avatar attached from node (a tick tree node, the first child of parent) on taken out of the scene, the avatars
// attached to each first.
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);

// scene_obj/scene_obj_tick.cpp

// Each avatar from tick tree node on ticked, then the avatars attached to it.
void meTickTree(ds::dsTreeNode_s* node, app::appScene_s* scene);

// The avatar ticked unless it is being removed; it leaves the scene once it has fallen below -1000.
void meTickOneAvatar(avatar::avatarInst_s* avatar, app::appScene_s* scene);

// scene_obj/scene_obj_msg.cpp

// msg sent to every avatar of the scene, those being removed too.
void sceneObjMsgSendToAllAvatars(app::appScene_s* scene, obj::objMsg_s* msg);

// msg sent to each avatar of the scene with the object tag tag that is not being removed.
void sceneObjMsgSendToAllWithTag(app::appScene_s* scene, obj::objMsg_s* msg, int32_t tag);

// msg (a sceneObjMsgInRadius_s) sent to each avatar not being removed within outerRadius of position on the ground
// plane; avatars of pinata tag 499 get it within innerRadius, told whether they are beyond outerRadius.
void sceneObjMsgSendToAllInRadius(app::appScene_s* scene, void* msg, const ml::mlVec* position, float innerRadius, float outerRadius);

// msg sent to each avatar not being removed whose extent cylinder meets a pole of radius, 10 high, from basePosition.
// above and below are not read.
void sceneObjMsgSendToAllIntersectingPole(app::appScene_s* scene, obj::objMsg_s* msg, const ml::mlVec* basePosition, float above, float below, float radius);

// scene_obj/scene_obj_hit.cpp

// The first of the scene's three hit workspaces not taken, now taken; the first when all are, without taking it.
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* objHitWorkspaceMain);

// A new list of the results of every object the last test hit, in order.
ds::dsList_s* sceneObjHitAllocMergedHitResultLists(sceneObjHitWorkspace_s* hitWorkspace);

// The point or sphere moved from wpFrom to wpTo tested against the background, wpTo cut short where it hits; whether it
// hit. A move too short to test leaves wpTo at wpFrom.
int32_t sceneObjHitTestMovingPoint(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask, uint32_t ignoreMask);
int32_t sceneObjHitTestMovingSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask, uint32_t ignoreMask);

// The sphere at wp tested against the background and its diggable ground. The number of objects hit.
int32_t sceneObjHitTestStaticSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask, uint32_t ignoreMask);

// The moving point or sphere tested against the volumes of the avatars in the partition cubes it crosses; whether one
// was hit (the nearest is kept).
int32_t sceneObjHitTestMovingPointVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask);
int32_t sceneObjHitTestMovingSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask);

// Every avatar volume the moving point or sphere crosses (surface mask 6; the point's mask is not read). The number of
// objects hit; for a move too short, -1 (the point) or 0 (the sphere).
int32_t sceneObjHitTestMovingPointVolGrab(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask);
int32_t sceneObjHitTestMovingSphereVolGrab(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius);

// The sphere at wp tested against the avatar volumes of the partition cubes it touches. The number of objects hit.
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask);

// The result list of the next object hit, made or emptied.
Ptr<ds::dsList_s>* sceneObjHitGetCurrentHitResultList(sceneObjHitWorkspace_s* hitWorkspace);

// msg sent to each avatar of the scene not being removed.
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

// The avatar of a locked workspace's contact index, its ignore list, and its unlock: the ignore list emptied and its
// partition lock slot given back. Inlined by the original.
avatar::avatarInst_s* sceneObjHitWorkspaceGetContact(const sceneObjHitWorkspace_s* hits, int32_t index);
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// scene_obj/scene_obj_hit/scene_obj_hit_callbacks.cpp: the partition callbacks of the volume tests, each given a
// partition entry and its test's data (sceneObjHit*Data_s). 0 ends the search.
int32_t sceneObjHitTestMovingPointVolCallback(scenePartitionInst_s* partitionInstance, void* data);
int32_t sceneObjHitTestMovingPointVolGrabCallback(scenePartitionInst_s* partitionInstance, void* data);
int32_t sceneObjHitTestMovingSphereVolCallback(scenePartitionInst_s* partitionInstance, void* data);
int32_t sceneObjHitTestMovingSphereVolGrabCallback(scenePartitionInst_s* partitionInstance, void* data);
int32_t sceneObjHitTestStaticSphereVolCallback(scenePartitionInst_s* partitionInstance, void* data);
int32_t sceneObjHitTestFrustumVolCallback(scenePartitionInst_s* partitionInstance, void* data);

// scene_obj/scene_obj_deflect.cpp

// The upright cylinder on the base position around all the cylinders.
void sceneObjDeflectCalculateCullCylinder(const ml::mlVec* basePosition, const prim::PrimCylinder_s* cylinders, int32_t numberOfCylinders, prim::PrimCylinder_s* cullCylinder);

// The cylinders pushed out of every avatar the partition finds around them, the sum of the pushes in deflectionDelta;
// 1 when any avatar was touched.
int32_t sceneObjDeflectCylinderPush(sceneObjDeflectWorkspace_s* workspace, avatar::avatarInst_s* avatarDeflecting, ml::mlVec* basePosition, prim::PrimCylinder_s* cylinders, const ml::mlVec* cylinderInitialBase, int32_t numberOfCylinders, ml::mlVec* deflectionDelta, int32_t* restartDeflectionTest);

// 1 when the two cylinders do not overlap.
int32_t sceneObjDeflectCylindersApart(const prim::PrimCylinder_s* a, const prim::PrimCylinder_s* b);

// The cylinder, moved by the pushes so far, against an avatar's deflect pole or box: 1 with the flat push out of it in
// delta (the box also sets the workspace's next point of contact).
int32_t sceneObjDeflectPoleCullTest(sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumePole_s* pole, const prim::PrimCylinder_s* testCylinder, const ml::mlVec* localDeflectionDelta, ml::mlVec* delta);
int32_t sceneObjDeflectPoleBoxTest(sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumeBox_s* box, const prim::PrimCylinder_s* testCylinder, const ml::mlVec* cylinderInitialBase, const ml::mlVec* localDeflectionDelta, ml::mlVec* delta);

// The contact count, the avatars touched and all eight points of contact. Always 1.
int32_t sceneObjDeflectWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneObjDeflectWorkspace_s* toBeSerialised);

// Every cylinder's base and the cull cylinder's moved by offset.
void _sceneObjDeflectOffsetPoints(prim::PrimCylinder_s* cylinders, int32_t numberOfCylinders, prim::PrimCylinder_s* cullCylinder, const ml::mlVec* offset);

// The partition callback of sceneObjDeflectCylinderPush: the entry's avatar tested against the cylinders. 0 ends the
// search once a box push asks for the test to restart.
int32_t meScenePartitionDeflectCallback(scenePartitionInst_s* inst, void* context);

// The workspace's next point of contact (pointsOfContact[numContactAvatars]), which a box push fills. Read inline.
inline const ml::mlVec* sceneObjDeflectWorkspaceGetPointOfContact(const sceneObjDeflectWorkspace_s* workspace) {
  return &workspace->pointsOfContact[workspace->numContactAvatars];
}

// scene_obj/scene_obj_draw/scene_obj_draw_shadow.cpp

// The avatar added to the shadow caster list being filled, as the scene's shadow type callback says.
void meBuildShadowLists(app::appScene_s* scene, avatar::avatarInst_s* avatar, uint32_t isInGarden);

// The avatars of a draw list (the nodes of view listIndex) sorted nearest the camera first.
void meSortAvatars(app::appScene_s* scene, ds::dsLinkedListNode_s* list, uint32_t pass, uint32_t listIndex);

}  // namespace detip::native::scene
