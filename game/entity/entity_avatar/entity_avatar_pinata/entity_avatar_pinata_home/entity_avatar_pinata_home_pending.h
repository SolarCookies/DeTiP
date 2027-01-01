#pragma once

// entity_avatar_pinata_home, native: what the home's files call that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Declarations other pending
// headers already have are repeated word for word, with the header they come from. This header does not include
// game/avatar/avatar_pending.h, whose stand ins for the scene's structures clash with game/scene/scene_types.h and
// game/support/support_pinata_msg.h: the net sync files include entity_avatar_pending.h for the live and pack calls.
//
// Fields the original reads inline from structures of other modules that leave them unknown (the juice's object
// functions, the pinata avatar's target group, the vertex path's event nodes) are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbVertexPath_s;

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::game {

struct gameIdPatchupTask_s;

}  // namespace detip::native::game

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::platform::online {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::platform::online

namespace detip::native::app {

// appSceneGetActiveSceneId() (sub_821C9FA0): the active scene's app scene id. (As in
// entity_strategy_pending_id05.h.)
uint32_t appSceneGetActiveSceneId();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// meOnImpact_4(avatar, other, pos, dir, b, force, threshold) (sub_82347648, stage 1 entity_avatar_pinata_paving.cpp): the impact
// callback the home and the toy give their juice (a jump to supportPinataImpactHandleImpact), typed as the juice's
// onImpact.
void meOnImpact_4(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);

// The create params sizes the home's version 1 and 2 sets use: _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize
// (sub_823448B0, stage 1 entity_avatar_pinata_flowerhead_netsync.cpp: 344 bytes on the guest) and
// _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize (sub_82340100, the fruit's donetsync: 336, shared).
uint32_t _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity

namespace detip::native::frame_rate {

// Stage 1's frame rate fixes (its support/frame_rate.h, no guest function): whether decompiled code steps its per
// frame logic by time, the frame's seconds as the game steps by them and how many console frames (30 Hz) a span is.
// (As in entity_mind_pincam_pending.h.)
bool Enabled();
float FrameSeconds();
float ConsoleFrames(float seconds);

}  // namespace detip::native::frame_rate

namespace detip::native::game {

// gameIdComplete_Serialise(stream, id) (sub_822224D8): a game id read or written. (As in avatar_pending.h.)
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);

// What gameIdPatchupAddTask calls once the object of an id exists: (avatar, id, userData). (As in bif_pending.h.)
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28): a task that fills slot with the object of id once
// it exists, and calls callback; gameIdPatchupCancelTask(task) (sub_82221C28) drops one. (As in bif_pending.h.)
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenBudgetIsInSubGardenOrLangston() (sub_824DC1B0): nonzero while the main scene is Pinarctic, Dessert Desert or Langston's shop. (As in bif_pending.h.)
int32_t gardenBudgetIsInSubGardenOrLangston();

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenMainGetTopMostGardenScene() (sub_824E1158). (As in entity_strategy_pending_id05.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's scene (+0). Read inline. (As in bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);


// The garden's clock (gardenMain_s +19204) and the garden object its link at +1644 holds (an avatar of kind 23
// whose +3712 is the diggable surface): the garden's diggable surface, null when the link is not the garden. Read
// inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelGetDbVertexPath(model) (sub_822258E8): the vertex path asset of the model, null for none. (As in
// avatar_pending.h.)
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.) liveSessionInstIsHosting(session) (sub_821C2158). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state at +12 (0 idle) and its word at +484 (set on the box that hosts it). Read inline. (As in
// avatar_pending.h.) liveUserGroupGetSessionKey(user, key) (sub_8223EA30): its member in the key's session. (As in
// avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// A session's word at +492, set once this box has joined it. Read inline. (entity_scenecontrol_pinata_gardenparts_pending.h
// declares it in live as liveSessionInstGetWord492.)
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

}  // namespace detip::native::platform::online

namespace detip::native::pinataavatar {

// The pinata avatar's functions the home calls (as in entity_avatar_pending.h, word for word).
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// The pinata avatar's target group handle (pinataavatarInst_s +0x960, a scenePinataTargetHandle_s). Read inline. (As
// in entity_avatar_pinata_bifplant_pending.h.)
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

// pinataAvatarAdjustOccupancy(avatar, on, occupancy) (sub_8255E6F0): the avatar's A star occupancy changed. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void pinataAvatarAdjustOccupancy(avatar::avatarInst_s* avatar, uint32_t on, uint32_t occupancy);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's object functions the home sets, which the native juice leaves as unknown bytes: the set XZ call
// (+0x1B4, whose native type takes guest words) and the occupancy call (+0x1B8). (As in
// entity_avatar_pinata_bifplant_pending.h.)
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
using pinatajuiceAdjustOccupancyFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t affect);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc func);
void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func);

// The juice's hard impact call (+0x1B0, beside onImpact, of its type), the call it makes when a resident moves in or
// out (+0x1C4: the owner's data at +0x3C, the resident, 1 in or 0 out) and its display's occupant getter (+0x1C8: the
// home and a bed). Read and written inline.
using pinatajuiceResidentFunc = void (*)(avatar::avatarInst_s* owner, avatar::avatarInst_s* resident, uint32_t in);
using pinatajuiceOccupantFunc = avatar::avatarInst_s* (*)(avatar::avatarInst_s* home, uint32_t bed);
void pinatajuiceInstSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc func);
pinatajuiceResidentFunc pinatajuiceInstGetOnResident(const pinatajuiceInst_s* juice);
void pinatajuiceInstSetDisplayOccupant(pinatajuiceInst_s* juice, pinatajuiceOccupantFunc func);

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588): a juice net sync send, which packs network bits.
// (As in entity_avatar_pinata_bifplant_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, owner, flags, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30). (As in entity_scenecontrol_pinata_competition_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, avatar::avatarInst_s* owner, uint32_t flags, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
// (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui
