#pragma once

// scene, native: what the region area (scene_region.cpp, scene_region_box.cpp, scene_pathobject.cpp and
// scene_pinata/scene_pinata_count.cpp, scene_pinata_script2.cpp, scene_pinata_effect.cpp) calls that has no native
// version yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules or
// areas go native.
//
// A few are not guest functions but fields or globals the original reads inline out of structures that have no native
// layout yet (the avatar, the garden, the cursor, the app's scene stack, the saving and script workspaces). They are
// declared as accessors with the guest offset or address the original reads. Declarations other pending headers already
// have are repeated here word for word, so this area does not pull in theirs.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_region_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;  // a model asset (game/db)

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::live {

struct liveSessionInst_s;  // a network session (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::app {

// appSceneGetSceneById(id), inlined: the scene of the scene stack's five units (504 bytes each from +0x90 of the
// workspace at 0x83D26F70: +16 the id, +4 the scene) with that id, null when none has it. (As in generator2_pending.h.)
appScene_s* appSceneGetSceneById(int32_t id);

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70), the drawn one;
// null without one. Read inline. (As in award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16 (1 while running). Read inline. (As in obj_pending.h and avatar_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// DeTiP's DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. (As in scene_obj_pending.h and others.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive) (sub_821C9DC0): the next scene set up
// (its label, app id, start mode and parent) and, with load, loaded into a free unit at once. Returns the loaded scene,
// else null.
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarInst_s fields read inline: tag (+132), type (+136), scene (+248). (As in scene_obj_pending.h.)
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);

// The avatar's juice (+120), null for an avatar without one. Read inline. (As in pinatajuice_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's position.
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar's partition entry's list mask (+852, _partition.instance.listMask). Written inline. (As in
// actor_pending.h.) Bit 0x10 is set while the avatar has a path object.
uint32_t* avatarInstGetPartitionListMask(avatarInst_s* avatar);

// The avatar's extent: its animated cylinder's base (+496), radius (+520), height above (+524) and below (+528) the base,
// and its scale (+176). (As in scene_obj_pending.h.)
const ml::mlVec* avatarInstGetExtentBase(const avatarInst_s* avatar);
float avatarInstGetExtentRadius(const avatarInst_s* avatar);
float avatarInstGetExtentHeight(const avatarInst_s* avatar);
float avatarInstGetExtentBelow(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);

// The avatar's model scale's z (+592) and its model asset (+600, _model.model). Read inline. (As in fx_pending.h and
// actor_body_pending.h.)
float avatarInstGetModelScaleZ(const avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// avatarInstFromListNode(node) (sub_821E5930): the avatar whose avatarListNode (+0x910) is node. (As in
// scene_misc_pending.h.)
avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s* node);

// The avatar whose subclass list node is node: the node just past avatarInst_s (+0x960), an actor's actorListNode in
// the scene's actor list. The original subtracts 2400. Read inline. (As in scene_misc_pending.h.)
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

// The avatar's node in the scene's delete list (+0x920): its prevPtr is set once the avatar is to be deleted. Read
// inline. (As in scene_misc_pending.h.)
const ds::dsLinkedListNode_s* avatarInstGetDeleteListNode(const avatarInst_s* avatar);

// avatarPathObjectTickEx(pathObject, pos, radius, height) (sub_822686F8): the path object's footprint placed at pos.
// (As in avatar.h.)
void avatarPathObjectTickEx(scene::scenePathObject_s* pathObject, const ml::mlVec* pos, float radius, float height);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box.
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// The cursor's couch flag (+1280: a box's second cursor, which its partner's camera shows), and the cursor's avatar
// (the avatar at +0 of the block whose address is at +216). Read inline.
int32_t cursorInstHasPartner(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::db {

// The float at +16 of the record whose address is at +28 of a model asset's data (the block whose address is at the
// model's +16), the speed of the gait the ripple an animal makes is sized by; null when that record's address is 0.
// Read inline.
const float* dbModelGetGaitSpeed(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::entity {

// The pinata scripts queued for the scene (entitySceneControlPinataScriptAddPendingScript's list at 0x83DBDC38): ten
// aids of 8 bytes, their count at +80; and the flag that runs the tutorial's script as the scene begins (0x83DBDC34).
// Read and written inline.
uint8_t* entitySceneControlPinataScriptGetQueuedScriptAid(uint32_t index);
uint32_t* entitySceneControlPinataScriptGetQueuedScriptCount();
int32_t* entitySceneControlPinataScriptGetStartTutorial();

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes); false with aidText empty when no table has it. (As in stats_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's scene, its word at +0. Read inline. (As in pinatajuice_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (As in
// imap_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegions_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenMainSetParameters(garden, width, height, depth, dimensions) (sub_824E04C0): the garden's three extents and its
// dimensions.
void gardenMainSetParameters(gardenMain_s* garden, int32_t width, int32_t height, int32_t depth, uint32_t dimensions);

// gardenMainUpdateGardenWidthFromProfile(garden) (sub_824E1050): the width saved in the active player's profile
// applied; 1 when it was.
int32_t gardenMainUpdateGardenWidthFromProfile(gardenMain_s* garden);

// gardenMainUpdateGardenWidth(garden, width) (sub_824E0F30): the garden's width changed, and kept in the profile.
void gardenMainUpdateGardenWidth(gardenMain_s* garden, int32_t width);

// The garden main's settings the pinata scene script sets (named by the beta's setters): its time spline's aid (+72, 8
// bytes), whether it has a diggable surface (+80), everything unlocked (+84), the basics unlocked (+88), whether it has
// tables (+92), the growth animations (+96) and the time of day in seconds (+100). Written inline.
uint8_t* gardenMainGetTimeSplineAid(gardenMain_s* garden);
int32_t* gardenMainGetHaveDiggableSurface(gardenMain_s* garden);
int32_t* gardenMainGetUnlockAll(gardenMain_s* garden);
int32_t* gardenMainGetUnlockBasics(gardenMain_s* garden);
int32_t* gardenMainGetHaveTables(gardenMain_s* garden);
int32_t* gardenMainGetGrowthAnims(gardenMain_s* garden);
float* gardenMainGetTimeOfDay(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session; null asks about the
// current session. (As in generator2_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the player who hosts: this box's own unless it is a client of the session.
playerInst_s* playerMainGetHost();

// playerInstWorkspace_s.justForFunFlag (the guest word at 0x83DBED4C + 0x34): nonzero in the just for fun mode. (As in
// stats_pending.h.)
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12, Me_134.stage): 2 and on while a save is loaded. Read inline. (As in
// actor_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag, 46 for none. (As in
// stats_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// The object type of a tag class: the word for tagClass in the guest table at 0x820D36F0, 1 for an actor. (As in
// pinatajuice_pending.h.)
int32_t supportPinataTagClassObjType(uint32_t tagClass);

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game. (As in
// stats_pending.h.)
int32_t supportPinataTagIsUsable(int32_t tag);

// supportPinataTag_meCountsTowardsTagLimit(tag) (sub_825A2778): nonzero when the tag counts towards the garden's tag
// limit.
uint32_t supportPinataTag_meCountsTowardsTagLimit(int32_t tag);

// supportPinataObjGetResidency(avatar) (sub_8258D168) and supportPinataObjGetMaturity(avatar) (sub_8258D1C0). (As in
// requirements_pending.h.)
int32_t supportPinataObjGetResidency(avatar::avatarInst_s* avatar);
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_CalculateValue(avatar, a, b) (sub_8258A1C0) and supportPinataMsg_Send_GetLogicalSize(avatar)
// (sub_8258A330). (As in pinatajuice_pending.h and requirements_pending.h.)
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);

// supportFxNextGenQuickPosRotScale(scene, aid, pos, rot, scale) (sub_8228C390): the effect asset of the aid run at pos
// with a rotation and a scale. Returns the run's handle, -1 for none.
int32_t supportFxNextGenQuickPosRotScale(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale);

}  // namespace detip::native::support

namespace detip::native::scene {

// scene, another area (scene_pinata_search): not yet declared there.

// scene, another area (scene_pinata_saving): not yet declared there.

// The saving workspace's idle cursor test and the auto save's settings are scene_pinata_saving.h's (its workspace's
// still test fields and scenePinataSavingGetSettings).

}  // namespace detip::native::scene
