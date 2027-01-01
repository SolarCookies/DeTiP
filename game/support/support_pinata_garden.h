#pragma once

// support_pinata_garden, native: the functions of the garden support files (the clustered and diggable surfaces, the
// competition, entrance, flight target, hit, house, marker, scene and script files), by the source file they mirror
// (stage 1 game/support/support_pinata). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_pinata_target.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_garden_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appMainFileSubUnit_s;
struct appMainFileUnit_s;
struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarParams_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbLocatorUnit_s;

}  // namespace detip::native::db

namespace detip::native::fs {

struct FSObject_s;

}  // namespace detip::native::fs

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::hit {

struct HitResult_s;

}  // namespace detip::native::hit

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::marker {

struct markerList_s;
struct marker_Common_Structure_s;

}  // namespace detip::native::marker

namespace detip::native::ml {

struct mlRot_s;

}  // namespace detip::native::ml

namespace detip::native::obj {

struct gameIdComplete_s;
struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneAStarWorkspace_s;
struct sceneControlObjInst_s;
struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::platform {

struct ContentData_s;

}  // namespace detip::native::platform

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

struct supportPinataCrate_s;         // a crate of the crate table (game/game/game_digitalobjects.h)
struct supportPinataPhotoCapture_s;  // a captured photo (support_pinata_shop_types.h)
struct supportPinataPhotoRequest_s;
struct supportPinataPhotoSource_s;
struct supportPinataPhotoStats_s;
struct supportPinataPhotoSubmit_s;
struct supportPinataPhotoThumbnail_s;
struct supportPinataSaveGameContentHeader_s;
struct supportPinataSaveGameHeader_s;
struct supportPinataSaveGameImage_s;
struct supportPinataSaveGameImageList_s;
struct supportPinataSaveGameSlot_s;

// support_pinata/support_pinata_clusteredsurface.cpp
void supportPinataClusteredSurfaceInit(supportPinataClusteredSurface_s* surface, uint32_t seed);
void meInitRandomiseClusterPoints(supportPinataClusteredSurface_s* surface, uint32_t seed);
void meRunClusterAlgorithm(supportPinataClusteredSurface_s* surface);

// support_pinata/support_pinata_competition.cpp
uint32_t supportPinataCompetitionJoin(uint32_t index);
void supportPinataCompetitionFillParams(uint32_t slot, obj::objParams_s* params);
uint32_t supportPinataCompetitionEnterLobby();
uint32_t supportPinataCompetitionStart();
void supportPinataCompetitionSetup(uint32_t hosting, uint32_t joining, uint32_t user, avatar::avatarInst_s* avatar, uint32_t parentScene, uint32_t invite);
void supportPinataCompetitionExitLobby(app::appScene_s* scene, uint32_t toFrontend);
void supportPinataCompetitionGetGameModeFromType(uint32_t type);
void supportPinataCompetitionGetRandomNumberSeeds(uint32_t member, uint32_t* seeds);
uint32_t meGetLobbySlotValueForMember(uint32_t member);
uint32_t meCanEnterCompetition(avatar::avatarInst_s* avatar);

// support_pinata/support_pinata_diggablesurface.cpp
float supportPinataDiggableSurfaceGetSurfaceHeightAtWp(const ml::mlVec* pos, garden::gardenMain_s* garden);
float supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(avatar::avatarInst_s* avatar, garden::gardenMain_s* garden);

// support_pinata/support_pinata_entrance.cpp
void supportPinataEntranceOnSceneInsert(supportPinataEntrance_s* entrance, app::appScene_s* scene);
void supportPinataEntranceOnSceneEnd(supportPinataEntrance_s* entrance);
void supportPinataEntranceMessage(supportPinataEntrance_s* entrance, const obj::objMsg_s* msg);
void supportPinataEntranceInUseEntryHandleRemove(supportPinataEntrance_s* entrance, const scene::scenePinataTargetHandle_s* handle, avatar::avatarInst_s* user);
void supportPinataEntranceAffectAStar(supportPinataEntrance_s* entrance, uint32_t blocking);
int32_t supportPinataEntrance_Serialise(serialise::serialiseStream_s* stream, supportPinataEntrance_s* entrance);

// support_pinata/support_pinata_flighttarget.cpp
int32_t supportPinataFlightTargetStartEffect(avatar::avatarInst_s* actor, const ml::mlVec* pos);
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForward(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, int32_t filter, float minDot, float maxHeight, uint32_t region, uint32_t* foundAhead);
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForwardInGroup(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* groupHandle, int32_t filter, float minDot, float maxHeight, uint32_t kind, uint32_t* foundAhead);
int32_t supportPinataFlightTargetGetTargetInfo(avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* handle, const ml::mlVec* pos, const ml::mlVec* forward, ml::mlVec* dir, float* dot, float* distance, float* inRange);

// support_pinata/support_pinata_hit.cpp
int32_t supportPinataHitAvatarTestGroundHits(const diggablesurface::diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, const ml::mlVec* velocity, uint32_t a, uint32_t b, hit::HitResult_s* hit, float* depth);
uint32_t supportPinataHitAvatarTestAvatarHits(scene::sceneObjHitWorkspace_s* hits, hit::HitResult_s* record, avatar::avatarInst_s* avatar, const ml::mlVec* velocity, uint32_t a, uint32_t b, float* depth, const ds::dsList2_s* ignore);
float meGetAvatarVolHeightAboveDiggableSurface(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, const ml::mlVec* pos);
uint32_t supportPinataHitGetIsAvatarVolBelowDiggableSurface(avatar::avatarInst_s* avatar);
ds::dsList2_s* meOpenAvatarHitGroup(avatar::avatarInst_s* avatar);
int32_t supportPinataHitTestForHitsCallback(avatar::avatarInst_s* avatar, ml::mlVec* velocity, float* depth, const ds::dsList2_s* ignore, float damping, uint32_t flags);

// support_pinata/support_pinata_house.cpp
supportPinataHouseMating_s* supportPinataHouseGetMating();
int32_t supportPinataHouseMatingGetTag(uint32_t index);
avatar::avatarInst_s* supportPinataHouseMatingGetAnimal(uint32_t index);
avatar::avatarInst_s* supportPinataHouseMatingGetHouse();
void supportPinataHouseMatingClearHouse();
uint32_t supportPinataHouseMatingIsViewing();
const obj::gameIdComplete_s* supportPinataHouseMatingGetControllerUid();
uint32_t meLoadInteriorForViewing(int32_t tagA, int32_t tagB, uint8_t* aid);
uint32_t supportPinataHouseLoadInteriorForMating(avatar::avatarInst_s* house, avatar::avatarInst_s* a, avatar::avatarInst_s* b, uint32_t unused, const obj::gameIdComplete_s* controller, uint32_t* answer);
uint32_t supportPinataHouseLoadInteriorForMatingEx(avatar::avatarInst_s* a, avatar::avatarInst_s* b, int32_t tag, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone);
void supportPinataHouseEndMating(app::appScene_s* scene);
void supportPinataHouseRetextureApply(app::appScene_s* house);
void supportPinataHouseRetextureRemove();
char* supportPinataHouse_meGetOverrideTextureAid(char* out, const char* textureName, const char* house);

// support_pinata/support_pinata_marker.cpp
void supportPinataMarkerAddBackgroundProps(app::appScene_s* scene, marker::markerList_s* layout, int32_t most);
uint32_t supportPinataMarkerGetStartingPoint(uint32_t unused, marker::markerList_s* layout, uint32_t group, ml::mlVec* pos, ml::mlRot_s* rot);
marker::marker_Common_Structure_s* meSelectRandomChild(marker::marker_Common_Structure_s* node, marker::markerList_s* layout);
uint32_t meAddBackgroundProp(app::appScene_s* scene, const supportPinataMarkerBackgroundProp_s* prop);
void supportPinataMarkerAddMarkerObjects(app::appScene_s* scene, marker::markerList_s* layout);
void mePlaceObjectAtMarker(app::appScene_s* scene, const supportPinataMarkerObject_s* marker);
void meAddCutsceneAnimal(app::appScene_s* scene, supportPinataMarkerCutsceneAnimal_s* marker);

// support_pinata/support_pinata_scene.cpp
uint32_t meSupportPinataSaveGameCanSaveProfile(uint32_t* result, uint32_t* giftsPending);
uint32_t supportPinataSceneGetMinigameSlot(avatar::avatarInst_s* object, uint32_t first);
void supportPinataSceneSetAmbientTuneController(scene::sceneControlObjInst_s* controller, int32_t kind);
uint32_t supportPinataSceneIsMateControllerRunning(uint32_t inMinigame, int32_t species);
scene::sceneControlObjInst_s* supportPinataSceneGetMateControllerForUser(const obj::gameIdComplete_s* uid);
void supportPinataSceneInterruptMateCutScene(const obj::gameIdComplete_s* uid, uint32_t secondPlayer);
scene::sceneControlObjInst_s* supportPinataSceneGetMateHouseInteriorController();
scene::sceneControlObjInst_s* supportPinataSceneGetSlotMachineController();
scene::sceneControlObjInst_s* supportPinataSceneGetHunterController();
scene::sceneControlObjInst_s* supportPinataSceneGetFightController();
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController();
int32_t supportPinataSceneCanLaunchMinigame();
uint32_t supportPinataSceneCanLaunchMateCutscene();
void supportPinataSceneGetUidForMateMinigame(obj::gameIdComplete_s* uid);
void supportPinataSceneSetUidForMateCutscene(const obj::gameIdComplete_s* uid);
ds::dsList2_s* supportPinataSceneGetMatings();  // native only: the garden's matings (0x83DBDC0C)
uint32_t supportPinataSceneClearStaticGardenData();
uint32_t supportPinataScenePrepareToFollowAlertToMainGarden();
void supportPinataSceneCalmGardenPinatas();

// support_pinata/support_pinata_script.cpp
void supportPinataScriptAngerGardenPinatas();
int32_t supportPinataScriptGetNothingHappens();
void supportPinataScriptUnlockStuff();
void supportPinataScriptUnlockBasics();
uint32_t supportPinataScriptTutorialPreventsResidency();
int32_t supportPinataScriptTutorialPreventsSickness(int32_t tag, app::appScene_s* scene);
void supportPinataScriptUnlockAllHowTos();
uint32_t supportPinataScript_meQueryStorePair(uint32_t base, player::playerInst_s* player, uint32_t* first, uint32_t* second);
int32_t supportPinataScript_meIsStatSet();
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);
void supportPinataScript_meUnlockForTag(int32_t tag);
uint32_t supportPinataScriptIsEventAllowed(int32_t event, const supportPinataScriptItem_s* item);
uint32_t supportPinataScriptIsShopTagAllowed(int32_t tag);
uint32_t supportPinataScriptCanStoryAct();
uint32_t supportPinataScriptHasAnyTagStat();
uint32_t supportPinataScript_meIsTagUnlocked(int32_t tag);
uint32_t supportPinataScriptGetShopOrShopReqsUnlocked(const supportPinataCrate_s* crate);

// support_pinata/support_pinata_stage.cpp
supportPinataStage_s* supportPinataStageAlloc(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t useActorScale);
avatar::avatarInst_s* supportPinataStageGetActor(const supportPinataStage_s* stage, uint32_t slot);
void supportPinataStageSetActor(supportPinataStage_s* stage, uint32_t slot, avatar::avatarInst_s* avatar);
uint32_t supportPinataStageGetSize();
void supportPinataStageRebuildPath(supportPinataStage_s* stage);
void supportPinataStageFree(supportPinataStage_s* stage, uint32_t data);
int32_t supportPinataStageTickBuild(supportPinataStage_s* stage);
void supportPinataStageDoExclusionZone(supportPinataStage_s* stage, uint32_t solid, uint32_t on, uint32_t data);
int32_t supportPinataStageSide_Serialise(serialise::serialiseStream_s* stream, supportPinataStageSide_s* side);
int32_t supportPinataStageGenerateGetTicket(supportPinataStage_s* stage, float range, ml::mlVec* out, avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar);
void supportPinataStage_meGetAudiencePos(ml::mlVec* out, const supportPinataStage_s* stage, float yaw, float unused, float distance, float arc, float least, float share, float offset);
uint32_t supportPinataStage_meTestGetUnoccupied(supportPinataStage_s* stage, float yaw, float distance, ml::mlVec* out, float range, int32_t side, const ml::mlVec* pos, const astar::aStarSurfaceTable_s* bounds);
uint32_t supportPinataStageGenerateStandWps(supportPinataStage_s* stage, const ml::mlVec* centre, uint32_t useActorScale);
void supportPinataStageReadjustStage(supportPinataStage_s* stage);
uint32_t supportPinataStage_meFindClearWpNearWpForActor(avatar::avatarInst_s* actor, ml::mlVec* out, const ml::mlVec* wp, float distance, scene::sceneAStarWorkspace_s* sceneAStar, uint32_t multipleRegions, int32_t region);
int32_t supportPinataStage_Serialise(serialise::serialiseStream_s* stream, supportPinataStage_s* stage);

// support_pinata/support_pinata_fight.cpp
avatar::avatarInst_s* supportPinataFightCreateProjectile(avatar::avatarInst_s* fighter, uint32_t kind, avatar::avatarInst_s* target);
avatar::avatarInst_s* supportPinataFightCreateProjectileRemote(avatar::avatarInst_s* fighter, live::liveMsg_s* msg, uint32_t offset);
void supportPinataFightFireNetProjectile(avatar::avatarInst_s* projectile, avatar::avatarInst_s* owner, avatar::avatarInst_s* target);
void supportPinataFightGetVelocity(avatar::avatarInst_s* thrower, const ml::mlVec* from, avatar::avatarInst_s* target, float gravity, float time, ml::mlVec* velocity);
float supportPinataFightAbilityPercentage(avatar::avatarInst_s* attacker, avatar::avatarInst_s* defender);
void meSendFightSkillAlert(avatar::avatarInst_s* avatar, uint32_t alert);
void meAmmendFightSkill(avatar::avatarInst_s* avatar, uint32_t won, const supportPinataFightGlobal_s* fight);
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);
float supportPinataFightGetStandApartDistance(avatar::avatarInst_s* avatar);
uint32_t supportPinataFightGetBreakAtemptsForObject(uint32_t* attempts, avatar::avatarInst_s* attacker, avatar::avatarInst_s* object);
const db::dbLocatorUnit_s* supportPinataFightGetProjectileLocator(avatar::avatarInst_s* avatar, uint32_t id);
uint32_t supportPinataFightSetAnim(avatar::avatarInst_s* avatar, uint32_t anim);
void meGetTargetSphere(avatar::avatarInst_s* avatar, ml::mlVec* centre, float* radius);

// support_pinata/support_pinata_cursor.cpp
uint32_t supportPinataCursorCanBePlaced(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t useModel);
void supportPinataCursorMoveCursorOutOfSubGarden(cursor::cursorInst_s* cursor);
void meSetCursorCameraTowards(cursor::cursorInst_s* cursor, const ml::mlVec* pos);
void meGetSubGardenExitPos(cursor::cursorInst_s* cursor, ml::mlVec* pos, uint32_t toExit, uint32_t toEntrance);

// support_pinata/support_pinata_cutscene.cpp
void meAddBaitableTrapUnderCursor(cursor::cursorInst_s* cursor, ds::dsList2_s* traps);
uint32_t meIsHolderIdle(avatar::avatarInst_s* avatar);
uint32_t supportPinataCutsceneGetFlags(const uint8_t* aid);
int32_t supportPinataCutsceneAvatarShouldBeHidden(avatar::avatarInst_s* avatar);
void meFlattenDiggableSurfaceAroundAvatar(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar);

// support_pinata/support_pinata_create.cpp
void supportPinataCreateSetAvatarParamsModelForTag(avatar::avatarParams_s* params, int32_t tag);
avatar::avatarInst_s* supportPinataCreateSpecificPinata(app::appScene_s* scene, int32_t tag, uint32_t resident, uint32_t a, uint32_t b, uint32_t c, uint32_t flags);
void meSupportPinataCreateTweakTheParametersToTakeIntoAccountIfTheAvatarIsRemote(avatar::avatarParams_s* params, uint32_t remote, const obj::gameIdComplete_s* gameId);
const char* supportPinataCreate_meGetActorAidFormat(int32_t tag);
// Native only: the class (objDefId_e) the creators make a tag's things of; 0 for a tag they make nothing of.
uint32_t supportPinataCreateGetDefId(int32_t tag);
void meCreateAvatar(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, int32_t owner, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, uint32_t remote, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream);
avatar::avatarInst_s* supportPinataCreateGeneralForNet(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, int32_t owner, const obj::gameIdComplete_s* gameId);
void meCreatePinataAvatar(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, int32_t owner, uint32_t remote, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream);

// support_pinata/support_pinata_savegame.cpp (the slots, the content record, the photo submit and the photo request are
// native only: the guest's constant data and statics at 0x82BA4838, 0x82BA4C30, 0x82BF7170 and 0x83E9C590)
supportPinataSaveGameSlot_s* supportPinataSaveGameGetSlots();
supportPinataSaveGameSlot_s* supportPinataSaveGameGetContent();
supportPinataPhotoSubmit_s* supportPinataPhotoGetSubmit();
supportPinataPhotoRequest_s* supportPinataPhotoGetRequest();
void supportPinataSaveGameCopyHeader(supportPinataSaveGameContentHeader_s* dst, const platform::ContentData_s* src);
uint32_t supportPinataSaveGame_meCountUnlockedTags();
uint32_t supportPinataSaveGameHasSpecies(int32_t tag);
uint32_t supportPinataSaveGame_meAllTagsUnlocked();
int32_t supportPinataSaveGameGetCollectionTag(int32_t tag);
uint32_t supportPinataSaveGameSetCursorPhoto(supportPinataPhotoCapture_s* summary);
uint32_t supportPinataSaveGame_meCreateContent(const void* data, uint32_t size, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile, uint32_t flags);
void supportPinataSaveGameCreateContentData(uint32_t slot, platform::ContentData_s* content, const char16_t* name, int32_t number);
supportPinataPhotoThumbnail_s* supportPinataSaveGame_meAllocThumbnail();
const uint8_t* supportPinataSaveGame_meGetDataEnd(const supportPinataPhotoThumbnail_s* thumbnail);
void* meSupportPinataSaveGameGetGardenEmpty();
uint32_t supportPinataSaveGame_meGetFirstWord(const void* data);
void supportPinataSaveGameLoadThumbnail(void* thumbnail);
uint32_t supportPinataSaveGameCreateNew(uint32_t slot, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile);
uint32_t supportPinataSaveGameBeginLoad(uint32_t slot, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile);
void* supportPinataSaveGameBuildProfileData();
void supportPinataSaveGameGetEntryPair(const supportPinataSaveGameImage_s* list, int32_t index, uint8_t* first, uint8_t* second);
void supportPinataSaveGameUnlockAllCollectionTags();
void supportPinataSaveGameUnlockCollectionTag(int32_t tag);
void supportPinataSaveGame_meBuildContentNames(platform::ContentData_s* content, int32_t number);
uint32_t supportPinataSaveGameIsAValidSaveGameSlot(uint32_t slot, const char* name, uint32_t exact);
int32_t supportPinataSaveGameGetSaveGameSlot(uint32_t unused, const char* name);
uint32_t supportPinataSaveGameSetupHeader(supportPinataSaveGameHeader_s* header, uint32_t empty);
uint32_t meSupportPinataSaveGameGameSaveSaveSaveGame(uint32_t slot, const void* data, uint32_t size, uint32_t unused, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile);
void meSupportPinataSaveGameConstructNames(uint32_t slot, int32_t number, char* fileName, char16_t* displayName);
uint32_t meSupportPinataSaveGameCanSaveGarden(uint32_t* gardenOk, uint32_t* gardenWait);
uint32_t supportPinataSaveGameCanSaveDataSafely(uint32_t* gardenOk, uint32_t* profileOk, uint32_t* gardenWait, uint32_t* profileWait);
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t garden, uint32_t profile, uint32_t flags, uint32_t force);
void supportPinataSaveGamePhotoStatsFromGarden(const supportPinataPhotoSource_s* source, supportPinataPhotoStats_s* stats);
void supportPinataSaveGamePhotoStatsFromEntry(const supportPinataPhotoSource_s* source, uint64_t packed, supportPinataPhotoStats_s* stats);
void supportPinataSaveGamePhotoSubmitStart();
void supportPinataSaveGamePhotoSubmitTick(float seconds);
void supportPinataPhoto_meServiceRequest();
void supportPinataPhoto_meSaveToJpeg();
void supportPinataSaveGame_meBuildUnlockedImageList(supportPinataSaveGameImageList_s* list);

}  // namespace detip::native::support
