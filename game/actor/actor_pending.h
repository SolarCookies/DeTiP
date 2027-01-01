#pragma once

// actor, native: what the native actor files (game/actor itself: the class, instance, messages, tick, draw, position,
// regions, virtual pad and net sync) call that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native. The body, mind, strategy, move and state files
// have pending headers of their own; the body's (actor_body_pending.h) is included for the avatar functions both use.
//
// Fields the original reads inline from structures that have no native layout yet (the avatar part of an actor, the
// scene, the pad, an entity body, the stats) and guest globals other modules own are declared as accessors with the
// offset or address the original uses. Declarations other pending headers already have are repeated here word for
// word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_pending.h"  // avatarPosGet, avatarRotGetPYR, avatarRotSetPYR, avatarInstGetScene, avatarInstGetTimerSecs, avatarInstGetTag, avatarInstGetScale, avatarInstGetDeflectMask
#include "game/actor/actor_mind.h"       // actorMindClassFuncGet, actorStrategyClassFuncGet
#include "game/actor/actor_mind_goal.h"  // actorMindGoalListClear
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarNodeList_s;  // the A* nodes an object occupies

}  // namespace detip::native::astar

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an entity pinata body, which an actor's body is in the game (its happy meter at +1976)
struct entityHappyMeter_s;  // a pinata body's meter: its value at +0, previous value at +4, event count at +16

}  // namespace detip::native::entity

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

struct sceneMultiplayerWorkspace_s;  // a scene's multiplayer pads (+0x590 of the scene)
struct sceneRegionWorkspace_s;       // a scene's regions (+2824 of the scene)

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar (game/avatar, being converted alongside)
struct avatarFunc_s;  // the avatar class's function table

// avatar_meGetSize(sizeInfo) (sub_821E00E8): an avatar's instance and parameter sizes (0x960 and 0x1C8 bytes on the
// guest). An actor's own part follows each (actor_support.h, ActorOf).
void avatar_meGetSize(obj::objSizeInfo_s* sizeInfo);

// avatarClassFuncInit(funcs) (sub_821E0160): the avatar class's function table, which the actor's starts as.
void avatarClassFuncInit(avatarFunc_s* funcs);

// avatarPosSet(avatar, pos) (rex_meCursorCamCalculatePos_821EBE28) and avatarMtxBuild(avatar) (sub_821EA3D8). (Also in
// pinatajuice_pending.h.)
void avatarPosSet(avatarInst_s* avatar, const ml::mlVec* pos);
void avatarMtxBuild(avatarInst_s* avatar);

// _avatarMessageHandler(avatar, msg) (sub_821E6DE0): the avatar class's own handling of a message.
uint32_t _avatarMessageHandler(avatarInst_s* inst, obj::objMsg_s* msg);

// meDrawInst(avatar, params) (sub_821E0E40): the avatar's own draw. avatarDrawAddToLists(avatar, scene) (sub_821E0C88):
// the avatar back on the scene's draw lists. avatarLookAtSceneInsert(avatar) (sub_821E6BA0): its look ats back in the
// scene.
int32_t meDrawInst(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params);
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene);
void avatarLookAtSceneInsert(avatarInst_s* inst);

// The avatar's tick steps: avatarAnimUpdateAnimation (sub_821DE248), avatarSkeletonTick (sub_821ECC70),
// avatarAnimBuildAnimation (sub_821DE430), avatarEmitterTick (sub_821E1520) and avatarModelTick (sub_821E9B00).
void avatarAnimUpdateAnimation(avatarInst_s* inst);
void avatarSkeletonTick(avatarInst_s* inst);
void avatarAnimBuildAnimation(avatarInst_s* inst);
void avatarEmitterTick(avatarInst_s* inst);
void avatarModelTick(avatarInst_s* inst);

// avatarPathObjectTickEx(pathObject, pos, radius, height) (sub_822686F8): a path object moved to a new shape.
void avatarPathObjectTickEx(scene::scenePathObject_s* pathObject, const ml::mlVec* pos, float radius, float height);

// The avatar's juice (+120), the pinatajuiceInst_s a pinata avatar keeps at its +2420. Read inline. (Also in
// requirements_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// The word at +564 (_hit.hitMask), which the actor sets aside and puts back for hit states. (Also in bif_pending.h.)
uint32_t* avatarInstGetHitIgnore(avatarInst_s* avatar);

// The avatar's backup hit mask (+568, _hit.backupHitMask) and backup deflect mask (+372, _deflect.backupSurfaceMask).
// Read and written inline.
uint32_t* avatarInstGetBackupHitMask(avatarInst_s* avatar);
uint32_t* avatarInstGetDeflectBackupMask(avatarInst_s* avatar);

// The avatar's animated cylinder's height above (+524) and below (+528) its base. (Also in fx_pending.h and
// scene_obj_pending.h.)
float avatarInstGetExtentHeight(const avatarInst_s* avatar);
float avatarInstGetExtentBelow(const avatarInst_s* avatar);

// The avatar's marker unique id (+580, _marker.uniqueId; nonzero when a marker made it). Read inline.
uint16_t avatarInstGetMarkerUniqueId(const avatarInst_s* avatar);

// The path object the avatar occupies the A* grid with (+908, _pathObject), null until it is inserted. Read and written
// inline.
Ptr<scene::scenePathObject_s>* avatarInstGetPathObject(avatarInst_s* avatar);

// The avatar's _anim.applyMoveData (+332), which a new actor clears, and its partition entry's list mask (+852,
// _partition.instance.listMask), which takes bit 2 as the actor's parts change. Written inline.
uint32_t* avatarInstGetAnimApplyMoveData(avatarInst_s* avatar);
uint32_t* avatarInstGetPartitionListMask(avatarInst_s* avatar);

// The seconds the avatar has ticked (+2312) and its tick count (+2316). Read and written inline.
float* avatarInstGetAge(avatarInst_s* avatar);
uint32_t* avatarInstGetTicks(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's actor list (the sentinel at +1648), its regions (+2824), its multiplayer pads (+0x590), the pad an actor
// whose input is disabled ticks its body with (+200), and its bounds: whether it has them (the byte at +280), the
// lowest x, y and z (+284) and the highest (+296; the y is not tested). Read inline.
ds::dsLinkedListNode_s* appSceneGetActorList(appScene_s* scene);
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);
scene::sceneMultiplayerWorkspace_s* appSceneGetMultiplayer(appScene_s* scene);
pad::padInfo_s* appSceneGetNullPad(const appScene_s* scene);
uint8_t appSceneGetHasBounds(const appScene_s* scene);
const ml::mlVec* appSceneGetBoundsMin(const appScene_s* scene);
const ml::mlVec* appSceneGetBoundsMax(const appScene_s* scene);

// The scene's path objects at +2772. (Also in avatar_pending.h.)
scene::scenePathObjectSystem_s* appSceneGetPathObjects(appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in
// diggablesurface_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::scene {

// sceneRegionGetRegionFlags(regions, pos, mask) (sub_8226A490): the first region whose flags meet mask that holds pos,
// null for none.
sceneRegion_s* sceneRegionGetRegionFlags(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask);

// sceneRegionGetRegionFlagsWithIgnoreOption(regions, pos, mask, unused, id) (sub_8226A510): the first region whose
// flags meet mask that holds pos, only among the regions without an id or with id (any for id 0); null for none. (Also
// in scene_misc_pending.h.)
sceneRegion_s* sceneRegionGetRegionFlagsWithIgnoreOption(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask, uint32_t unused, uint32_t id);

// A region's tag (+0x20), 0 for any. Read inline.
uint32_t sceneRegionGetTag(const sceneRegion_s* region);

// The callbacks a path object runs as it registers and unregisters its nodes: (scene, its node list, representation).
// (As in avatar_pending.h.)
using scenePathObjectCallback = void (*)(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation);

// scenePathObjectInsert(pathObjects, avatar, flags, flightModel, surfacesAffectedBy, occupancyModel, volumeMask,
// representation, position, radius, height, pathingRadius, onUnregister, onRegister) (sub_822684C0): a new path object
// filled and placed at position. (Also in avatar_pending.h.)
scenePathObject_s* scenePathObjectInsert(scenePathObjectSystem_s* pathObjects, avatar::avatarInst_s* avatar, uint32_t flags, uint32_t flightModel, uint32_t surfacesAffectedBy, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, const ml::mlVec* position, float radius, float height, float pathingRadius, scenePathObjectCallback onUnregister, scenePathObjectCallback onRegister);

// scenePathObjectAStarUnregister(pathObject) (sub_82269328), scenePathObjectClearExtraCostZone(pathObject)
// (sub_82269550) and scenePathObjectSetExtraCostZone(pathObject) (sub_82269388).
void scenePathObjectAStarUnregister(scenePathObject_s* pathObject);
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject);

// A path object's ignore list (the dsList2_s at +144, blocks of the avatars it overlaps). Read inline.
ds::dsList2_s* scenePathObjectGetIgnoreList(scenePathObject_s* pathObject);

// sceneObjMsgSendToAllInScene(scene, msg) (sub_822666E8). (As in scene_obj.h.)
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

// sceneMultiplayerAddPad(multiplayer, pad, name) (sub_822548F8) and sceneMultiplayerRemovePad(multiplayer, pad)
// (sub_822549C8). (As in scene_misc.h.)
void sceneMultiplayerAddPad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad, const char* name);
void sceneMultiplayerRemovePad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad);

// The draw flags an object's draw is given (+4 of the draw parameters). Read inline.
uint32_t sceneObjDrawParamsGetFlags(const sceneObjDrawParams_s* params);

}  // namespace detip::native::scene

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400).
// (Also in scene_pinata_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// padManagerPush(pad, name) (sub_82254690) and padManagerPop(pad) (sub_82254720). (Also in scene_misc_pending.h.)
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// padInfoUpdate(pad) (sub_82254488): a local or remote pad's input read. padInfoSetButtonsManual(pad, buttons)
// (sub_822544F0): the buttons of its current frame set by hand.
void padInfoUpdate(padInfo_s* pad);
void padInfoSetButtonsManual(padInfo_s* pad, uint32_t buttons);

// The pad's kind (+8: 1 local, 2 remote, 3 multiplayer, 4 every pad) and flags (+232). Read inline.
int32_t padInfoGetKind(const padInfo_s* pad);
uint32_t padInfoGetFlags(const padInfo_s* pad);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline.
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);
float* padInfoGetCurrentFrameTriggers(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::net {

// netDeadReckoningInit(reckoning, pos, interval) (sub_8224CFD8), netDeadReckoningGenerateNewPos(reckoning, pos, out)
// (sub_8224D040; native in net_deadreckoning.cpp: 1 when the guess is away from pos) and netDeadReckoningUpdate(reckoning,
// newPos, current, velocity) (sub_8224D138). (As in net_deadreckoning.h.)
void netDeadReckoningInit(netDeadReckoningInst_s* reckoning, const ml::mlVec* pos, float interval);
int32_t netDeadReckoningGenerateNewPos(const netDeadReckoningInst_s* reckoning, const ml::mlVec* pos, ml::mlVec* out);
void netDeadReckoningUpdate(netDeadReckoningInst_s* reckoning, const ml::mlVec* newPos, const ml::mlVec* current, const ml::mlVec* velocity);

}  // namespace detip::native::net

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene. (Also in avatar_pending.h.)
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12, Me_134.stage): 2 and on while a save is loaded. Read inline. (Also in
// marker_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::entity {

// An entity pinata body's happy meter (+1976) and its fields. (Also in pinatajuice_pending.h.)
entityHappyMeter_s* entityBodyGetHappyMeter(entityBodyPinataInst_s* body);
void entityHappyMeterClearEvents(entityHappyMeter_s* meter);

// An entity pinata body's sweet and sour meter (+2108), a meter of the same shape. Read and written inline.
entityHappyMeter_s* entityBodyGetSweetNSourMeter(entityBodyPinataInst_s* body);

// meRecalcHappyMeterValue(stats, meter) (sub_82387310; the actor passes the body's actor as the first argument).
// (Also in pinatajuice_pending.h.) meRecalcSweetNSourMeterValue(stats, meter) (sub_8238A7A0).
void meRecalcHappyMeterValue(const void* stats, entityHappyMeter_s* meter);
void meRecalcSweetNSourMeterValue(const void* stats, entityHappyMeter_s* meter);

}  // namespace detip::native::entity

namespace detip::native::support {

// supportPinataTagIsPest(tag) (sub_825A1CA8). (Also in generator2_pending.h.)
int32_t supportPinataTagIsPest(int32_t tag);

// supportAvatarHideRemoveFromVisibleLists(avatar) (supportAvatarHideRemoveFromVisibleLists_82289650): the avatar
// taken off the draw lists and the look ats while hidden. (Also in avatar_pending.h.)
int32_t supportAvatarHideRemoveFromVisibleLists(avatar::avatarInst_s* avatar);

// supportPinataActorPathGetTargetPerchPosRot(body, pos, pyr) (sub_82552388): nonzero with the position and rotation of
// the perch the body's path leads to.
int32_t supportPinataActorPathGetTargetPerchPosRot(actor::actorBodyInst_s* body, ml::mlVec* pos, ml::mlRot_s* pyr);

}  // namespace detip::native::support
