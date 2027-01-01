#pragma once

// scene, native: what the pinata target and fence area (scene_pinata_target.cpp, scene_pinata_target/,
// scene_pinata_fence/) calls that has no native version yet. Declared only, with the guest symbol each stands for; they
// get their definitions when their modules or areas go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout the
// area can include yet (the avatar's vertex path, its branches and perches, an actor body's path state, the garden).
// They are declared as accessors with the guest offset the original reads. Declarations other pending headers already
// have are repeated here word for word, so this area does not pull in theirs.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::anim {

struct animPose_s;  // a skeleton's pose (game/anim)

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // an avatar's drawn model

}  // namespace detip::native::model

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor); the targets' path push is given a pinata body

}  // namespace detip::native::actor

namespace detip::native::scene {

struct sceneRegion_s;               // a region of the scene's regions
struct scenePinataTriggerAvatar_s;  // a trigger avatar (scene_pinata_astar_types.h)

}  // namespace detip::native::scene

namespace detip::native::avatar {

struct avatarVertexPathBranch_s;  // the state of a branch of an avatar's vertex path (40 bytes)
struct avatarVertexPathNode_s;    // the world state of a vertex path node
struct avatarVertexPathPerch_s;   // a perch of an avatar's vertex path (a block of its perch list)

// avatarPosGet(avatar, pos) (sub_821EBC08). (Also in scene_misc_pending.h and actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarModelLocatorGetPosition(avatar, locator, pos) (sub_821E7D10): a locator's position in the world. (As
// avatar.h and actor_body_pending.h have it.)
void avatarModelLocatorGetPosition(avatarInst_s* avatar, const db::dbLocatorUnit_s* locator, ml::mlVec* pos);

// avatarVertexPathGetNodePosPtr(avatar, node) (sub_821EDE28): the world state of a node of the avatar's vertex path,
// rebuilt once a tick. (As avatar.h has it.)
avatarVertexPathNode_s* avatarVertexPathGetNodePosPtr(avatarInst_s* avatar, int32_t node);

// A vertex path node's world position (avatarVertexPathNode_s +0; native in game/avatar/avatar.h).
const ml::mlVec* avatarVertexPathNodeGetPosition(const avatarVertexPathNode_s* node);

// The avatar's scene (+248), drawn model (+596), world matrix (+656, _mtx.basis), scale (+176), model scale (+0x248)
// and model asset (+600). Read inline. (Also in scene_misc_pending.h, scene_astar_pending.h, scene_control_pending.h,
// actor_body_pending.h.)
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);
const ml::mlVec* avatarInstGetModelScaleVec(const avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);

// The avatar's vertex path (_vertexPath): its record (db::dbVertexPath_s), the state of a branch and its perch list
// (a dsList_s of avatarVertexPathPerch_s; also in bif_pending.h). Read inline on the guest; native in
// game/avatar/avatar.h (avatar_vertexpath.cpp), as are the branch and perch fields below.
const db::dbVertexPath_s* avatarInstGetVertexPathData(const avatarInst_s* avatar);
avatarVertexPathBranch_s* avatarInstGetVertexPathBranch(avatarInst_s* avatar, uint32_t index);
ds::dsList_s* avatarInstGetPerchList(const avatarInst_s* avatar);

// avatarVertexPathBranch_s fields: its type (+4), isDisabled (+12), maxFreeCount (+20), freeCount (+24), its
// occupants (+28, a dsList_s of Ptr<avatarInst_s>) and currentDirection (+36).
int32_t avatarVertexPathBranchGetType(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetIsDisabled(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetMaxFreeCount(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetFreeCount(const avatarVertexPathBranch_s* branch);
ds::dsList_s* avatarVertexPathBranchGetOccupiedList(const avatarVertexPathBranch_s* branch);
int32_t avatarVertexPathBranchGetCurrentDirection(const avatarVertexPathBranch_s* branch);

// avatarVertexPathPerch_s fields: its locator (+0), its data node (+4), its kind (+8), its value (+12), isDisabled
// (+16) and the avatar on it (+20, occupiedBy).
const db::dbLocatorUnit_s* avatarVertexPathPerchGetLocator(const avatarVertexPathPerch_s* perch);
int32_t avatarVertexPathPerchGetNode(const avatarVertexPathPerch_s* perch);
uint32_t avatarVertexPathPerchGetKind(const avatarVertexPathPerch_s* perch);
uint32_t avatarVertexPathPerchGetValue(const avatarVertexPathPerch_s* perch);
int32_t avatarVertexPathPerchGetIsDisabled(const avatarVertexPathPerch_s* perch);
avatarInst_s* avatarVertexPathPerchGetOccupiedBy(const avatarVertexPathPerch_s* perch);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (Also in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. The fence posts read it inline
// (the word at 0x83D27BD0, the scene at its +4). (Also in obj_pending.h.)
appScene_s* appSceneGetActiveScene();

}  // namespace detip::native::app

namespace detip::native::garden {

// The garden's scene (+0). Read inline. (Also in scene_pinata_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's largest size (+32) and half of it (+36, also in diggablesurface_pending.h). Read inline.
int32_t gardenMainGetMaxSize(const gardenMain_s* garden);
int32_t gardenMainGetMaxHalfSize(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::support {

// supportAStarNodeListGetClosestUnitToPoint(nodeList, point) (sub_822877C8): the entry of the node list whose node is
// nearest the point.
const uint16_t* supportAStarNodeListGetClosestUnitToPoint(const astar::aStarNodeList_s* nodeList, const ml::mlVec* point);

// supportPinataTargetTypeStartOfPathMustBeInGarden(type) (sub_825A4258): whether a target of the type has to start
// its path in the garden's home region.
int32_t supportPinataTargetTypeStartOfPathMustBeInGarden(int32_t type);

// supportPinataTargetGetTypeFromVertexPathType(type) (sub_825A3D40): the target type of a vertex path type.
uint32_t supportPinataTargetGetTypeFromVertexPathType(uint32_t type);

}  // namespace detip::native::support

namespace detip::native::entity {

// entityBodyPinataPathMovement_s and entityBodyPinataPath_s, the pinata body's path movement and path stack entries,
// are the entity module's own (game/entity/entity_body_types.h).
struct entityBodyPinataPathMovement_s;
struct entityBodyPinataPath_s;

struct entityBodyPinataInst_s;  // a pinata body, its actor body first (entity_body_types.h)

// entityBodyPinataPathSetOccupied(actor, body, occupied) (sub_82388D60): the pinata takes up or gives up its place on
// its current path. (As in entity_body_pinata_path.h.)
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied);

}  // namespace detip::native::entity

namespace detip::native::actor {

// A pinata body's path movement (+0x8C0). Read and written inline.
entity::entityBodyPinataPathMovement_s* actorBodyGetPinataPathMovement(actorBodyInst_s* body);

// The body's vertex path visits, the pinata body's path stack (a dsList2_s at +2332, the last one current). Read and
// written inline. (Also in avatar_pending.h.)
ds::dsList2_s* actorBodyGetVertexPathVisits(actorBodyInst_s* body);

}  // namespace detip::native::actor

namespace detip::native::scene {

// scene, another area (scene_region): not yet declared there.
// A region's kind (+0, the marker's regionId; 3 the garden's home). Read inline.
uint32_t sceneRegionGetKind(const sceneRegion_s* region);

}  // namespace detip::native::scene
