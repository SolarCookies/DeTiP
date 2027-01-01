#pragma once

// bif, native: what the native plant part code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// Many are not guest functions but fields the original reads or writes inline in structures that have no native layout
// yet (the avatars and the plant, bud, flower head and vegetable avatars, the scenes, the gardens, the food sources,
// the garden budget, the stats assets) or guest globals other modules own. They are declared as accessors, with the
// offset or address the original uses; one returning a pointer stands for a field the original also writes.
// Declarations other pending headers already have are repeated here with the same signature, so this module does not
// pull in theirs.
//
// Asset records read through accessors: a plant's stats (its drain kind, statsCommonGetDrainKind) and a flower head's
// stats (its colour displacement spec and timer). The converted loader (docs/native_install.md) answers them from its
// own files.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/bif/bif_types.h"
#include "game/db/db.h"
#include "game/ds/ds_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animBase;  // an animation asset (the anim library's)

}  // namespace detip::native::anim

namespace detip::native::avatar {

struct avatarVolumeUnit_s;         // one of an avatar's collision volumes
struct avatarVertexPathPerch_s;    // a perch of an avatar's vertex path

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocator_s;  // a model's locators

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a background's diggable ground

}  // namespace detip::native::diggablesurface

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // a scene's particle emitters

}  // namespace detip::native::fx

namespace detip::native::garden {

struct gardenMain_s;  // a garden

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;  // an avatar's model

}  // namespace detip::native::model

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;             // a locked object hit workspace
struct sceneObjHitWorkspaceMain_s;         // a scene's object hits (+1816 of the scene)
struct scenePartitionInst_s;               // an entry of the partition
struct scenePinataFoodSourceWorkspace_s;   // the food sources of a scene (+2172 of the pinata workspace)

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;       // a stats asset's data
struct statsManagerUnit_s;  // an open stats asset

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataGameEvent_s;  // a game event (its layout is the support module's; bif fills its first two words)

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::anim {

// animMixerStartStream(mixer, streamId, params, aid, anim) (sub_821C24C0): the stream plays anim (or the asset aid
// names) as params say.
uint32_t animMixerStartStream(animMixer_s* mixer, uint32_t streamId, const animMixerStreamParams_s* params, const uint8_t* aid, const animBase* anim);

}  // namespace detip::native::anim

namespace detip::native::app {

// The scene of the first scene stack unit in state 1, the active scene, or null when none is: the five 504 byte units
// from g_appSceneWorkspace + 144 (0x83D27000), a unit's +16 its state and +4 its scene. The original inlines the walk.
// (Also in diggablesurface_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene's game clock state: its +18944, that one's +2276, that one's +19204. Read inline. (Also in fx_pending.h.)
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);

// The scene's object hits at +1816. (Also in diggablesurface_pending.h.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

// The scene's partition at +2648. (Also in diggablesurface_pending.h.)
scene::scenePartitionCube_s* appSceneGetPartitionCube(appScene_s* scene);

// The scene's pinata workspace at +18944. (Also in diggablesurface_pending.h.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (Also in
// fx_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene's particle emitters at +3072 (768 words in). Read inline.
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::asset {

// statsCommonGetStatsAidFromTag(tag, aid) (rex_statsCommonGetStatsAidFromTag_821D1890): the assetId_s of an aid string,
// 0 for anything else. (Also in stats_pending.h.)
void statsCommonGetStatsAidFromTag(const char* tag, uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::assetdb {

// assetDbExists, assetDbFindByHash and the package manager's load units (assetDbPackageManagerIsUnitLoaded,
// LoadBundlesX, FreeBundlesUsingLoadUnit) are native in game/asset/asset.h (namespace asset).
}  // namespace detip::native::assetdb

namespace detip::native::avatar {

// avatarInst_s fields read inline: the timer seconds of its last tick (+124), tag (+132), type (+136), scene (+248),
// model (+596) and matrix (+656). (Also in pinatajuice_pending.h.)
float avatarInstGetTimerSecs(const avatarInst_s* avatar);
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The avatar's juice (+120). Read inline. (Also in pinatajuice_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// The juice a pinata avatar keeps in itself at +2420 (what +120 points at on a pinata): the plant code reads its tag
// (+2420), garden (+2428) and stats unit (+2468) straight from the avatar.
pinatajuice::pinatajuiceInst_s* avatarInstGetOwnJuice(avatarInst_s* avatar);

// More avatarInst_s fields read inline: its anim mixer (+272), its model asset (+600) and locators (+604). (The last
// two also in fx_pending.h.)
anim::animMixer_s* avatarInstGetAnimMixer(const avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);
db::dbLocator_s* avatarInstGetLocators(const avatarInst_s* avatar);

// The word at +564, which a branch's extremity sets aside (clears, then puts back) while it tests the avatar's
// surroundings.
uint32_t* avatarInstGetHitIgnore(avatarInst_s* avatar);


// Whether the avatar has been taken out of its scene (+2336), and the avatar it hangs from in its scene (+2364).
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);
avatarInst_s* avatarInstGetSceneParent(const avatarInst_s* avatar);


// The plant's perch list (+2156, the list at +16 of its vertex path at +2140): a dsList_s of avatarVertexPathPerch_s.
ds::dsList_s* avatarInstGetPerchList(const avatarInst_s* avatar);

// A locator's position in its model (its floats at +16, +32 and +48). Read inline.
ml::mlVec avatarLocatorGetBindPosition(const db::dbLocatorUnit_s* locator);

// A bifplant's stunted alert's timer (+4316) and handle (+4320), a biftree's (+4372 and +4376), and a bifplant's weed
// special ability (+4400). Read and written inline.
float* avatarInstGetBifPlantAlertTimer(avatarInst_s* avatar);
uint32_t* avatarInstGetBifPlantAlertHandle(avatarInst_s* avatar);
float* avatarInstGetBifTreeAlertTimer(avatarInst_s* avatar);
uint32_t* avatarInstGetBifTreeAlertHandle(avatarInst_s* avatar);
uint32_t* avatarInstGetBifPlantSpecialAbility(avatarInst_s* avatar);


// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in fx_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar's anims, model locators, switches, vertex path perches and volumes (avatarAnimPostAttachUpdate,
// avatarAnimJointGetPositionOffset, avatarModelLocatorGetFirst, GetPosition, GetRotation, GetNumUnitsWithId,
// avatarModelIsSwitchPresent, avatarModelSetSwitchState, avatarVertexPathSetPerchDisabled,
// avatarVolumeGetFirstVolumeUnitMatching) are native in game/avatar/avatar.h; the next volume and a volume's sphere in
// game/avatar/avatar_volume_support.h.

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in fx_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::bif {

// bifWatermeterSetLevel(watermeter, level) (rex_bifWatermeterSetLevel_822BEB40): the level set (kept at the spec's
// level at +48), the previous kept, and the danger levels told. Not decompiled in stage 1.
void bifWatermeterSetLevel(bifWatermeter_s* watermeter, float level);

}  // namespace detip::native::bif

namespace detip::native::db {

// dbLocatorGetNextUnitWithId, dbLocatorGetPosition and dbModelGetBoneMap are native in game/db/db.h.

}  // namespace detip::native::db

namespace detip::native::entity {

// _entityAvatarPinataBudInstSetMode(avatar, mode) (sub_8231CFB0), entityAvatarPinataBudInstSetBudScale(avatar, scale)
// (sub_8231CEC0) and entityAvatarPinataBudPauseGrowth(avatar, paused) (sub_8231CF28): a bud avatar's mode, scale and
// pause.
void _entityAvatarPinataBudInstSetMode(avatar::avatarInst_s* avatar, uint32_t mode);
void entityAvatarPinataBudInstSetBudScale(avatar::avatarInst_s* avatar, float scale);
void entityAvatarPinataBudPauseGrowth(avatar::avatarInst_s* avatar, uint32_t paused);

// A bud avatar's fields: its mode (+3784), mode request (+3788), current mode (+3792), locator (+3796), owner (+3800),
// bud (+3804), data (+4720) and pause count (+4728). Read and written inline.
int32_t* entityAvatarPinataBudGetMode(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataBudGetModeRequest(avatar::avatarInst_s* avatar);
int32_t entityAvatarPinataBudGetCurrentMode(const avatar::avatarInst_s* avatar);
Ptr<const db::dbLocatorUnit_s>* entityAvatarPinataBudGetLocator(avatar::avatarInst_s* avatar);
Ptr<avatar::avatarInst_s>* entityAvatarPinataBudGetOwner(avatar::avatarInst_s* avatar);
Ptr<bif::bifPartGroupBudInst_s>* entityAvatarPinataBudGetBud(avatar::avatarInst_s* avatar);
float* entityAvatarPinataBudGetBudData(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataBudGetPauseCount(avatar::avatarInst_s* avatar);

// A flower head avatar's fields (entityAvatarPinataFlowerHeadInst_s, by its serialiser's names): its speed (+3272),
// wanted mode (+3784), timer (+3800), fire off particles (+3804), colour displacement (+3808), food source (+3812),
// notify animals on rest (+4692) and special ability (+4696). Written inline.
ml::mlVec* entityAvatarPinataFlowerHeadGetSpeed(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataFlowerHeadGetWantedMode(avatar::avatarInst_s* avatar);
float* entityAvatarPinataFlowerHeadGetTimer(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetFireOffParticles(avatar::avatarInst_s* avatar);
Ptr<bif::bifColourDisp_s>* entityAvatarPinataFlowerHeadGetColourDisp(avatar::avatarInst_s* avatar);
Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFlowerHeadGetFoodSource(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetNotifyAnimalsOnRest(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetSpecialAbility(avatar::avatarInst_s* avatar);

// A grown vegetable avatar's fields: its offset to the second locator (+3272) and the three words it starts with
// (+3792, +3796 and +4768). Written inline.
ml::mlVec* entityAvatarPinataVegetableGetOffset(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartA(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartB(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartC(avatar::avatarInst_s* avatar);

// The plant net messages the parts start (they pack guest network bits):
// entityAvatarPinataBifPlantNetSyncSendProjectileImpact(avatar, uid) (sub_8230FDB8),
// entityAvatarPinataBifTreeNetSyncSendBudDied(avatar, bud) (sub_8231A620) and
// entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(avatar, uid, a) (sub_8231A398).
void entityAvatarPinataBifPlantNetSyncSendProjectileImpact(avatar::avatarInst_s* avatar, uint32_t uid);
void entityAvatarPinataBifTreeNetSyncSendBudDied(avatar::avatarInst_s* avatar, bif::bifPartInst_s* bud);
void entityAvatarPinataBifTreeNetSyncSendBudFinishedSprouting(avatar::avatarInst_s* avatar, uint32_t uid, uint32_t a);

}  // namespace detip::native::entity

namespace detip::native::game {

// What gameIdPatchupAddTask calls once the object of an id exists: (avatar, id, userData).
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28): a task that fills slot with the object of id once
// it exists, and calls callback; gameIdPatchupCancelTask(task) (sub_82221C28) drops one.
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

// gameIdCompleteMarkForSave(id) (sub_822229A8): an id marked as one a save refers to.
void gameIdCompleteMarkForSave(obj::gameIdComplete_s* id);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle.
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument).
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::garden {

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (Also in generator2_pending.h.)
int32_t SpaceCheck2(uint32_t kind);

// gardenBudgetIsInSubGardenOrLangston() (sub_824DC1B0): nonzero while the main scene is Pinarctic, Dessert Desert or Langston's shop.
int32_t gardenBudgetIsInSubGardenOrLangston();

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// The verdict a flower head's budget test gives when the garden takes it (net::budget::kAccepted in stage 1
// game/net/net_sync/net_sync_budget.h); else the test gives the reason it was refused. The test itself is the garden
// budget's (game/budget).
inline constexpr int32_t kBudgetAccepted = -1;

// The garden budget's produce count (+27588) and last refusal's reason (+28008), read inline, and a refusal recorded
// (its tag, reason and kind at +28000, +28008 and +28004, in that order); returns the reason.
uint32_t gardenBudgetGetProduceCount();
uint32_t gardenBudgetGetRefusedReason();
int32_t gardenBudgetRefuse(int32_t tag, uint32_t kind, uint32_t reason);

// The garden's scene (+0). Read inline. (Also in fx_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's drain modifiers in force (+19124) and their factor (+19128). Read inline; the original reads through a
// null garden too.
int32_t gardenMainGetDrainModifierCount(const gardenMain_s* garden);
float gardenMainGetDrainFactor(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (Also in
// fx_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320): the model shown blend of
// the way between two displacement targets.
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

// A model's switch states (+212): two bits a switch. Written inline.
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in
// imap_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// strstr(haystack, needle) (sub_82ADEBD8): the guest CRT's own. (Also in pinatajuice_pending.h.)
const char* strstr(const char* haystack, const char* needle);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (Also in
// pinatajuice_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinata {

// The clock state's +4: the seconds of the day. Read inline. (Also in fx_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::scene {

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked. (Also in
// diggablesurface_pending.h.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitTestStaticSphereVol(hits, centre, radius, mask) (sub_822665F8): the objects whose volumes of the surfaces
// in mask touch the sphere, kept in the workspace. Returns how many. (Also in diggablesurface_pending.h.)
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hits, const ml::mlVec* centre, float radius, uint32_t mask);

// The avatar of a locked workspace's contact (8 bytes each from +8, the avatar first). (Also in
// diggablesurface_pending.h.)
avatar::avatarInst_s* sceneObjHitWorkspaceGetContact(const sceneObjHitWorkspace_s* hits, int32_t index);

// A locked workspace's ignore list (+268). Read and grown inline.
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared. (Also in diggablesurface_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene. (Also in fx_pending.h.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// meRecursiveRemove(parent, avatar) (sub_8225D9A8) and meRemoveInst(avatar) (sub_8225D8D0): an avatar taken out of the
// scene's tree under its parent, and out of the scene.
void meRecursiveRemove(avatar::avatarInst_s* parent, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);

// The pinata workspace's food sources (+2172). (Also in diggablesurface_pending.h.)
scenePinataFoodSourceWorkspace_s* scenePinataGetFoodSources(scenePinata_s* pinata);

// The food sources (scenePinataFoodSourceInsert, Update, Remove and the field accessors) are native in
// game/scene/scene_pinata_foodsource.h, the partition's occupancy (_scenePartitionCubeUpdateOccupancy,
// _scenePartitionCubeRemoveOccupancy) in game/scene/scene_misc.h.

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (Also in marker_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag. (Also in stats_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTagGetShortestName(tag) (sub_825A1B58): the shortest name of tag. (Also in stats_pending.h.)
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game. (Also in
// marker_pending.h.)
int32_t supportPinataTagIsUsable(int32_t tag);

// The plant messages the parts send through the support module: supportPinataMsg_Send_IsHappy(avatar) (sub_82587820),
// _GetCurrentGrowthStage(avatar) (sub_82587758), _AddToOwnersValue(avatar, value) (sub_82587DF8),
// _NotifyOwnerToExposePerchPath(avatar, uid) (sub_82587E58), _BifPartBudFinishedSprouting(part, a, b)
// (sub_825877C0), _GetBifBranchFromAnim(avatar, aid) (sub_82587A28), _GetNumWantedSeeds(avatar, seeds, flowerHeads)
// (sub_82587EC0), _PauseProduce(item, pause) (sub_82588328) and _ReversingGrowth(manager) (sub_82588398, message 437
// to the plant's bif part manager).
int32_t supportPinataMsg_Send_IsHappy(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_GetCurrentGrowthStage(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_AddToOwnersValue(avatar::avatarInst_s* avatar, int32_t value);
uint32_t supportPinataMsg_Send_NotifyOwnerToExposePerchPath(avatar::avatarInst_s* target, int32_t uid);
uint32_t supportPinataMsg_Send_BifPartBudFinishedSprouting(bif::bifPartInst_s* part, uint32_t a, uint32_t b);
bif::bifPartInst_s* supportPinataMsg_Send_GetBifBranchFromAnim(avatar::avatarInst_s* avatar, const uint8_t* aid);
uint32_t supportPinataMsg_Send_GetNumWantedSeeds(avatar::avatarInst_s* avatar, int32_t* seeds, int32_t* flowerHeads);
uint32_t supportPinataMsg_Send_PauseProduce(obj::objInst_s* item, uint32_t pause);
uint32_t supportPinataMsg_Send_ReversingGrowth(obj::objInst_s* manager);

// supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240) and supportPinataMsg_Send_GameEvent(event)
// (sub_8258A558). (Also in generator2_pending.h.)
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);

// The produce point (supportPinataAvatarProducePoint_s and its Alloc, Tick, PutItemInEmptySlot, SetPause, StateDump and
// StateRestore) is native in game/support/support_pinata_avatar.h.

// supportPinataAvatarSeedGenerateSeeds(avatar, tag, pos, target, count) (sub_82568178): seeds of tag thrown from pos
// towards target.
void supportPinataAvatarSeedGenerateSeeds(avatar::avatarInst_s* avatar, int32_t tag, const ml::mlVec* pos, const ml::mlVec* target, uint32_t count);

// supportPinataBifJournalAddPartDataToJournalData(journal, stream, group, aid, a, b) (sub_82571538): a part of a done
// spec walk added to the bif journal (whose vegetable boost list, its catalysts, is read inline).
void supportPinataBifJournalAddPartDataToJournalData(supportPinataBifJournalData_s* journal, uint32_t stream, uint32_t group, const uint8_t* aid, uint32_t a, uint32_t b);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen.
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (Also in pinatajuice_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (Also in
// gl_string_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
