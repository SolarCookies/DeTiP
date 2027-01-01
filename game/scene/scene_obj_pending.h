#pragma once

// scene, native: what the scene's object area calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures that have no native
// layout the area can include yet: the avatar (game/avatar/avatar_types.h lays out scene::scenePartitionInst_s as well
// as scene_partition_types.h does, so the two cannot meet in one file until one of them gives it up), the garden and
// the globals of modules that are not native. They are declared as accessors, with the guest offset or address the
// original uses.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/ml/ml_types.h"
#include "game/obj/obj_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::hit {

struct HitResult_s;  // one hit of a collision query (game/hit)

}  // namespace detip::native::hit

namespace detip::native::ml {

struct mlFrustum_s;  // frustum3d (ml/ml_isect.h)

}  // namespace detip::native::ml

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::avatar {

struct avatarParams_s;      // what an avatar is built from, objParams_s first
struct avatarVolumePole_s;  // a pole of an avatar's volumes, placed in the world
struct avatarVolumeBox_s;   // a box of an avatar's volumes, placed in the world

// An avatar as the object it is: every avatarInst_s starts with its objInst_s.
inline obj::objInst_s* avatarInstAsObj(avatarInst_s* avatar) {
  return reinterpret_cast<obj::objInst_s*>(avatar);
}

// The avatar's scene list nodes and the avatar a node belongs to: avatarListNode (+0x910, the scene's avatar and insert
// lists), deleteListNode (+0x920), dynamicListNode (+0x928) and tickTreeNode (+0x938). Read inline.
ds::dsLinkedListNode_s* avatarInstGetAvatarListNode(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetDynamicListNode(avatarInst_s* avatar);
ds::dsTreeNode_s* avatarInstGetTickTreeNode(avatarInst_s* avatar);
avatarInst_s* avatarInstFromAvatarListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromDeleteListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromDynamicListNode(ds::dsLinkedListNode_s* node);
avatarInst_s* avatarInstFromTickTreeNode(ds::dsTreeNode_s* node);

// The avatar's place in view `view`'s draw list (_draw.camera[view], +392, 12 bytes a view): the avatar of a node and
// the squared distance to the camera its node holds. Read inline.
avatarInst_s* avatarInstFromDrawCameraNode(ds::dsLinkedListNode_s* node, uint32_t view);
float* avatarDrawCameraNodeGetDistanceSqr(ds::dsLinkedListNode_s* node);

// Whether the avatar is on its scene's delete list (+2336, deleteListNode.prevPtr). (Also in bif_pending.h.)
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);

// avatarInst_s fields read and written inline: its scene (+248), the step of its tick (+124, _timer.secs) and its time
// scale (+128, _timer.scalar), the tick it may be deleted on (+224, threadRef), whether the scene was told it goes
// (+240, haveProcessedRemoveMessage), whether it is private (+244, privateFlag: it releases its sounds when deleted
// and leaves quietly), its partition entry's static flag (+856, _partition.instance.staticObject: no occupancy updates)
// and its pinata tag (+132) and tag class (+136).
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
void avatarInstSetScene(avatarInst_s* avatar, app::appScene_s* scene);
float avatarInstGetTimerScalar(const avatarInst_s* avatar);
void avatarInstSetTimerSecs(avatarInst_s* avatar, float secs);
uint32_t avatarInstGetThreadRef(const avatarInst_s* avatar);
int32_t avatarInstGetHaveProcessedRemoveMessage(const avatarInst_s* avatar);
int32_t avatarInstGetPrivateFlag(const avatarInst_s* avatar);
int32_t avatarInstGetPartitionStaticObject(const avatarInst_s* avatar);
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);

// The avatar's extent: its proximity sphere radius (+492, which the shadow lists take as the shadow's size), its
// animated cylinder's base (+496), radius (+520), height above (+524) and below (+528) the base, and its scale (+176).
// (avatarInstGetExtentHeight, avatarInstGetExtentBelow and avatarInstGetScale also in fx_pending.h.)
float avatarInstGetProximitySphereRadius(const avatarInst_s* avatar);
const ml::mlVec* avatarInstGetExtentBase(const avatarInst_s* avatar);
float avatarInstGetExtentRadius(const avatarInst_s* avatar);
float avatarInstGetExtentHeight(const avatarInst_s* avatar);
float avatarInstGetExtentBelow(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);

// The avatar's class tick (avatarFunc_s.tickX, its function table's +0xA4) called. Called inline.
void avatarInstCallTickX(avatarInst_s* avatar);

// The placement fields of avatar params: position (+0xB8), rotation (+0xC4) and scale (+0xD0). Written inline.
ml::mlVec* avatarParamsGetPosition(avatarParams_s* params);
ml::mlRot_s* avatarParamsGetRotation(avatarParams_s* params);
float* avatarParamsGetScale(avatarParams_s* params);

// A pole's centre and radius (its half height too), and a box's centre, half extents and three axes (x, y and z in a
// row, nine floats). Read inline by the deflect tests.
const ml::mlVec* avatarVolumePoleGetCentre(const avatarVolumePole_s* pole);
float avatarVolumePoleGetRadius(const avatarVolumePole_s* pole);
const ml::mlVec* avatarVolumeBoxGetCentre(const avatarVolumeBox_s* box);
const ml::mlVec* avatarVolumeBoxGetExtents(const avatarVolumeBox_s* box);
const ml::mlVec* avatarVolumeBoxGetAxes(const avatarVolumeBox_s* box);

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in bif_pending.h and fx_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08) and avatarMtxBuild(avatar) (sub_821EA3D8). (Also in
// diggablesurface_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarMtxBuild(avatarInst_s* avatar);

// avatarExtentUpdateProximitySphereScale(avatar) (sub_821E3180), avatarPartitionUpdateOccupancy(avatar, force)
// (sub_821EB6B8), _avatarInstAddToDeleteList(avatar) (sub_821E5880) and avatarSfxReleaseAll(avatar) (sub_821EC500).
void avatarExtentUpdateProximitySphereScale(avatarInst_s* avatar);
void avatarPartitionUpdateOccupancy(avatarInst_s* avatar, int32_t force);
void _avatarInstAddToDeleteList(avatarInst_s* avatar);
void avatarSfxReleaseAll(avatarInst_s* avatar);

// _avatarDeflectTest(avatar, other, hit, unused, vecs, pole, prims, count, push, boxHit) (sub_821E0318): the cylinders
// tested against the avatar's deflect volumes; nonzero with the push out of them in push. The fourth argument (the
// avatar offset the scene hands over) is not read. (As game/avatar/avatar.h has it.)
int32_t _avatarDeflectTest(avatarInst_s* avatar, avatarInst_s* other, scene::sceneObjDeflectWorkspace_s* hit, uint32_t unused, const ml::mlVec* vecs, const prim::PrimCylinder_s* pole, const prim::PrimCylinder_s* prims, int32_t count, ml::mlVec* push, uint32_t* boxHit);

// The avatar's hit tests (avatar_hit_test): against its model's triangles, _avatarHitTestStaticSphere(avatar, wp,
// radius, mask, ignoreMask, results) (sub_821E3B90); against its hit volumes, _avatarHitTestMovingPointVol(avatar,
// from, to, mask, result) (sub_821E4340), _avatarHitTestMovingPointVolGrab(avatar, from, to, mask, results)
// (sub_821E45F8), _avatarHitTestMovingSphereVol(avatar, from, to, radius, mask, result) (sub_821E3E08),
// avatarHitTestMovingSphereVolGrab(avatar, from, to, radius, mask, results) (sub_821E4170),
// _avatarHitTestStaticSphereVol(avatar, wp, radius, mask, results) (sub_821E47D0) and avatarHitTestFrustumVol(avatar,
// frustum, mask, excludeMask, results) (sub_821E4978). Nonzero on a hit; a moving test cuts its to short at the hit.
int32_t _avatarHitTestStaticSphere(avatarInst_s* avatar, const ml::mlVec* wp, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* results);
int32_t _avatarHitTestMovingPointVol(avatarInst_s* avatar, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, hit::HitResult_s* result);
int32_t _avatarHitTestMovingPointVolGrab(avatarInst_s* avatar, const ml::mlVec* from, const ml::mlVec* to, uint32_t mask, Ptr<ds::dsList_s>* results);
int32_t _avatarHitTestMovingSphereVol(avatarInst_s* avatar, const ml::mlVec* from, ml::mlVec* to, float radius, uint32_t mask, hit::HitResult_s* result);
int32_t avatarHitTestMovingSphereVolGrab(avatarInst_s* avatar, const ml::mlVec* from, const ml::mlVec* to, float radius, uint32_t mask, Ptr<ds::dsList_s>* results);
int32_t _avatarHitTestStaticSphereVol(avatarInst_s* avatar, const ml::mlVec* wp, float radius, uint32_t mask, Ptr<ds::dsList_s>* results);
int32_t avatarHitTestFrustumVol(avatarInst_s* avatar, const ml::mlFrustum_s* frustum, uint32_t mask, uint32_t excludeMask, Ptr<ds::dsList_s>* results);

}  // namespace detip::native::avatar

namespace detip::native::pinatabg {

// pinatabgClassHitTestMovingPoint(background, from, to, mask, ignoreMask, result) (sub_82516348) and
// pinatabgClassHitTestMovingSphere(background, from, to, radius, mask, ignoreMask, result) (sub_82516590): the move
// tested against the background's ground and models, to cut short at the hit; nonzero on a hit.
uint32_t pinatabgClassHitTestMovingPoint(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);
uint32_t pinatabgClassHitTestMovingSphere(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, float radius, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);

}  // namespace detip::native::pinatabg

namespace detip::native::app {

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. (Also in diggablesurface_pending.h, fx_pending.h and pinatajuice_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240 (0x83D30254). (Also in
// fx_pending.h, diggablesurface_pending.h and generator2_pending.h.)
float appGetDeltaTick();

// Me_24.ticks (0x82C34528): the game's tick count. Read inline. (Also in fx_pending.h.)
uint32_t appGetTickCount();

// appSceneSendMsgToAllSceneControllersInAllScenes(msg) (sub_821CB878): msg sent to the controllers of every scene.
void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg);

}  // namespace detip::native::app

namespace detip::native::scene {

// scene, another area (scene_partition): not yet declared there.

// The partition's iteration callback: an entry and the iteration's data; 0 ends the iteration.
using scenePartitionIteratorCallback = int32_t (*)(scenePartitionInst_s* inst, void* data);

// scene, another area (scene_control): not yet declared there.

// scene, another area (scene_pinata): not yet declared there.

}  // namespace detip::native::scene

namespace detip::native::garden {

// gardenMainGetGardenScene() (rex_gardenMainGetGardenScene_824E1120): the garden's scene.
app::appScene_s* gardenMainGetGardenScene();

// The garden's selected avatar (+19956), which a removed avatar clears. Read and written inline.
Ptr<avatar::avatarInst_s>* gardenMainGetSelectedAvatar(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::game {

// meGameIdPatchupRemoveTaskThorough(avatar) (sub_82221CC8): the garden's tasks let go of a removed avatar.
int32_t meGameIdPatchupRemoveTaskThorough(avatar::avatarInst_s* avatar);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionObjSyncRequestSync(obj, how) (sub_8223A840): the object queued for a net sync message of kind how. (Also
// in obj_pending.h.)
int32_t liveSessionObjSyncRequestSync(obj::objInst_s* inst, uint32_t how);

}  // namespace detip::native::live

namespace detip::native::player {

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
// (Also in pinatajuice_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// playerInstSendMessage(player, msg) (sub_8252C6B8). (Also in award_pending.h and generator2_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::ui {

// XuiHandleManager_c::IterateAllAssets(manager, meDestroyScenesOfIdCallback, avatar) (sub_82297EB0 with the callback
// sub_8229A0F0 and the handle manager at +84 of the XUI system's scene, 0x83DBD4C0 +40): every UI handle to the avatar
// let go. (Also in pinatajuice_pending.h.)
void uiDestroyScenesOfAvatar(avatar::avatarInst_s* avatar);

}  // namespace detip::native::ui

namespace detip::native::ml {

// mlIntersectMovingCircleWithBox(from, to, radius, xAxis, zAxis, halfX, halfZ, time, side) (sub_82245548): whether a
// circle moving from from to to (flat, from the box's centre) crosses the box's faces; the fraction of the move at the
// crossing in time and the face (0 +x, 1 -x, 2 +z, 3 -z) in side.
int32_t mlIntersectMovingCircleWithBox(const mlVec* from, const mlVec* to, float radius, const mlVec* xAxis, const mlVec* zAxis, float halfX, float halfZ, float* time, uint32_t* side);

// intrStaticSphereOBB(centre, radius, boxCentre, boxExtents, boxAxes) (sub_829370F0): whether the sphere touches the
// box. (Also in avatar_pending.h.)
int32_t intrStaticSphereOBB(const mlVec* centre, float radius, const mlVec* boxCentre, const mlVec* boxExtents, const float* boxAxes);

}  // namespace detip::native::ml

namespace detip::native::light {

// The shadow caster list being filled (g_shadowCasterListIndex, 0x82C495D0, just past the shadow buffers). Read inline.
uint32_t lightShadowGetShadowCasterListIndex();

// lightShadowShadowBufferAddShadow(avatar, radius, height, useAvatarDrawFunc, isHighPriority, alwaysRenderFirst,
// useSweptVisibilityTest, skipVisibilityTest, frameIndex) (sub_8222C1B8): the avatar added to the frame's shadow casters;
// its index, or -1.
int32_t lightShadowShadowBufferAddShadow(avatar::avatarInst_s* avatar, float radius, float height, uint32_t useAvatarDrawFunc, uint32_t isHighPriority, uint32_t alwaysRenderFirst, uint32_t useSweptVisibilityTest, uint32_t skipVisibilityTest, uint32_t frameIndex);

// lightShadowCubeShadowBufferAddModelToShadowList(avatar, buffer, distance) (sub_8222A858): the avatar's model added to
// the cube shadow buffer's models. The original's r4 and r5 (the scene passes 1 in r5) are not read.
void lightShadowCubeShadowBufferAddModelToShadowList(avatar::avatarInst_s* avatar, uint32_t buffer, float distance);

}  // namespace detip::native::light
