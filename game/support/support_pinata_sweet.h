#pragma once

// support_pinata_sweet, native: the functions of the sweet support files (a sweet's modes, messages, ticks and net
// sync), the mate mini game's maze and Loathers, the happy and sweet and sour meters, the booty, the wishing well, the
// pickup and the crates that have native versions, by the source file they mirror (stage 1
// game/support/support_pinata). Each is marked with its guest symbol where it is defined.
//
// Left out: nothing. The meters' tables and the Loathers keep the guest's quirks (missing rows read low memory there),
// written where they happen.

#include <cstdint>

#include "game/support/support_pinata_sweet_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct dbOpCodeRunTime_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggableSurfaceField_s;
struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataMateMiniGamePlay_s;
struct entitySceneControlPinataMateMiniGameSettings_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

using MateMiniGamePlay = entity::scenecontrol::entitySceneControlPinataMateMiniGamePlay_s;
using MateMiniGameSettings = entity::scenecontrol::entitySceneControlPinataMateMiniGameSettings_s;

// support_pinata_avatar/support_pinata_avatar_sweet.cpp
void supportPinataAvatarSweetRePosIfGiven(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
void supportPinataAvatarSweetInit(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetInitData_s* data, float healthyTime, float rottingTime, float bounce, float hiddenFromAiTimer, uint32_t smelly, float smellRadius, int32_t restored);
void supportPinataAvatarSweetDestruct(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweetSetGolfShot(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
int32_t meIgnoreHitsForGolfShotCallback(void* data, avatar::avatarInst_s* avatar);
void supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t flag, uint32_t value);
void supportPinataAvatarSweetSetThrownAt(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint32_t unused, const ml::mlVec* from, const ml::mlVec* to);
float supportPinataAvatarSweetCommonStatsGetHealthyTime(const supportPinataAvatarSweetCommonStats_s* stats);
float supportPinataAvatarSweetCommonStatsGetRottingTime(const supportPinataAvatarSweetCommonStats_s* stats);
void supportPinataSweetCreateSmellyEmitter(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweetUnSquash(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweetApplyColour(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweet_meSetEggAbilities(avatar::avatarInst_s* avatar, uint32_t on);
void meSetEggAbilities(avatar::avatarInst_s* avatar, uint32_t on, uint32_t extra);
void supportPinataAvatarSweetSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, int32_t mode);
int32_t supportPinataAvatarSweet_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSweet_s* sweet);

// support_pinata_avatar/support_pinata_avatar_sweet/support_pinata_avatar_sweet_donetsync.cpp
uint32_t _entityAvatarPinataProduceNetSyncGetCreateParamsSize();
void supportPinataAvatarSweetDOV1NetSyncPackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetDOV1NetSyncUnpackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweetDOV1CreateParams_s* params, const uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetDOV1NetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetDOV1CreateParams_s* params);

// support_pinata_avatar/support_pinata_avatar_sweet/support_pinata_avatar_sweet_dov2netsync.cpp
void supportPinataAvatarSweetDOV2NetSyncPackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetDOV2NetSyncUnpackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweetDOV2CreateParams_s* params, const uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetDOV2NetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetDOV2CreateParams_s* params);

// support_pinata_avatar/support_pinata_avatar_sweet/support_pinata_avatar_sweet_message.cpp
uint32_t supportPinataAvatarSweetMessage(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg);
void meGetFlickVelocity(avatar::avatarInst_s* avatar, avatar::avatarInst_s* fromCursor, const ml::mlVec* direction, ml::mlVec* velocity, uint32_t* lifted);
void supportPinataAvatarSweet_meHandleSceneInsertMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg);
void supportPinataAvatarSweet_meHandleSetOwnerMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg);
void supportPinataAvatarSweet_meHandleImpactMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg);
void meFlickSweet(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity);
void supportPinataAvatarSweet_meTellNearbyAnimalsAboutSweetDropped(avatar::avatarInst_s* avatar);
void supportPinataAvatarSweet_meKilledBySpade(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* from);
void supportPinataAvatarSweet_meAvatarRemoved(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, avatar::avatarInst_s* removed);

// support_pinata_avatar/support_pinata_avatar_sweet/support_pinata_avatar_sweet_netsync.cpp
uint32_t _entityAvatarPinataProduceDOV1NetSyncGetCreateParamsSize();
void supportPinataAvatarSweetNetSyncPackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetNetSyncUnpackCreate(avatar::avatarInst_s* avatar, supportPinataAvatarSweetCreateParams_s* params, const uint8_t* buffer, uint32_t* bit);
void supportPinataAvatarSweetNetSyncCreateExecute(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetCreateParams_s* params);
void supportPinataAvatarSweetNetSyncSendFlick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t sessionKey, uint32_t lifted);
void supportPinataAvatarSweetNetSyncHandleGolfShot(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, live::liveMsg_s* msg, uint32_t offset);
void supportPinataAvatarSweetNetSyncSendColour(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweetNetSyncSendFlickMove(avatar::avatarInst_s* avatar);
void supportPinataAvatarSweetNetSyncHandleFlick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, live::liveMsg_s* msg, uint32_t offset);

// support_pinata_avatar/support_pinata_avatar_sweet/support_pinata_avatar_sweet_tick.cpp
uint32_t meCheckGolfHits(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint32_t checkDistance);
void meVelocityTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, float step);
void supportPinataAvatarSweetTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
void supportPinataAvatarSweet_meRotationTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, float step);
void meBadSmellTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet);
uint32_t meTestHitVolumes(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, scene::sceneObjHitWorkspace_s* hits, int32_t count);

// support_pinata_mateminigame/support_pinata_mateminigame_loather.cpp
supportPinataMateMiniGameCircleBlock_s* supportPinataMateMiniGameLoatherGetMoveCircle(supportPinataMateMiniGameLoather_s* loather);
void supportPinataMateMiniGameLoatherSetCoinRot(supportPinataMateMiniGameLoather_s* loather, uint32_t upright);
void supportPinataMateMiniGameLoatherSetupAnim(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, uint32_t altMode);
void supportPinataMateMiniGameLoatherLaugh(supportPinataMateMiniGameLoather_s* loather, const uint8_t* aid, float cycleTime);
void supportPinataMateMiniGameLoatherSetupAppearance(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings);
void supportPinataMateMiniGameLoatherInitUnit(supportPinataMateMiniGameLoather_s* loather, app::appScene_s* scene, MateMiniGamePlay* game, const uint8_t* strategyAid, uint32_t circleGrowth);
void supportPinataMateMiniGameLoatherDelete(supportPinataMateMiniGameLoather_s* loather);
void supportPinataMateMiniGameLoatherTickMovement(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, float step, uint32_t altMode);
void supportPinataMateMiniGameLoatherTick(supportPinataMateMiniGameLoather_s* loather, uint32_t visible, avatar::avatarInst_s* player, MateMiniGamePlay* game, float step);
supportPinataMateMiniGameLoather_s* supportPinataMateMiniGameLoatherFindNearest(ds::dsList2_s* loathers, const ml::mlVec* position, float* distanceSq, uint32_t mask, uint32_t anyKind);
void supportPinataMateMiniGameLoatherSetState(supportPinataMateMiniGameLoather_s* loather, int32_t state, MateMiniGamePlay* game);
void supportPinataMateMiniGameLoatherFaceTarget(supportPinataMateMiniGameLoather_s* loather, MateMiniGamePlay* game, const ml::mlVec* target, const ml::mlVec* facing);
void supportPinataMateMiniGameLoatherResetMatrix(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings);
void supportPinataMateMiniGameLoatherGetModel(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, const uint8_t** aidOut, float* scaleOut);
void supportPinataMateMiniGameLoatherCreateUnitAvatar(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, const uint8_t* const* aid, const float* scale, const uint8_t* strategyAid, app::appScene_s* scene, uint32_t mirror);
avatar::avatarInst_s* supportPinataMateMiniGameCreateAvatar(app::appScene_s* scene, const uint8_t* aid, const uint8_t* strategyAid, const ml::mlVec* position);
void supportPinataMateMiniGameLoatherResetAnimSpeed(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings);
void supportPinataMateMiniGameLoatherSetAnimSpeed(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings);
void supportPinataMateMiniGameLoatherSetCorrectPosition(supportPinataMateMiniGameLoather_s* loather);
void supportPinataMateMiniGameLoatherUpdateAvatarPosition(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings);
void beamEffectCreate(MateMiniGamePlay* game, supportPinataMateMiniGameLoather_s* loather, ml::mlVec* position, uint32_t locator);

// support_pinata_mateminigame/support_pinata_mateminigame_readwrite.cpp
diggablesurface::diggablesurfaceInst_s* MateMiniGameGardenSurface(app::appScene_s* scene);  // native only: the lookup both files inline
void supportPinataMateMiniGameCreateObject(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* model, avatar::avatarInst_s* avatar, avatar::avatarInst_s* loather);
void supportPinataMateMiniGame_meReadObject(app::appScene_s* scene, supportPinataMateMiniGame_s* maze, supportPinataMateMiniGameObject_s* object, MateMiniGamePlay* game, const uint8_t* strategyAid);
uint32_t* supportPinataMateMiniGame_mePickRandomSlots(int32_t count, int32_t total);
supportPinataMateMiniGame_s* supportPinataMateMiniGameLoadMiniGame(app::appScene_s* scene, const uint8_t* aid, MateMiniGamePlay* game, const uint8_t* strategyAid, int32_t level);

// support_pinata_mateminigame/support_pinata_mateminigame_surface.cpp
void meSetSurfaceSegmentTypeAtFieldPos(diggablesurface::diggableSurfaceField_s* field, int32_t x, int32_t z, uint32_t type);
void supportPinataMateMiniGameSurfaceRead(diggablesurface::diggablesurfaceInst_s* surface, const uint8_t* data, int32_t flip);
void supportPinataMateMiniGameApplyAllDigBrushes(app::appScene_s* scene, const supportPinataMateMiniGameBrushBlock_s* block);

// support_pinata_happymeter.cpp
supportPinataHappyMeterWorkspace_s* supportPinataHappyMeterGetWorkspace();  // native only: the meter at 0x83D1BE60
void supportPinataHappyMeterInit();
int32_t supportPinataHappyMeterGetEventValue(int32_t tag, uint32_t event);
void meAddTagRange(ds::dsList_s* rows, int32_t first, int32_t end);
int32_t supportPinataHappyMeter_RuntimeRow_Serialise(serialise::serialiseStream_s* stream, supportPinataHappyMeter_RuntimeRow_s* row);

// support_pinata_sweetnsourmeter.cpp
supportPinataSweetNSourMeter_s* supportPinataSweetNSourMeterGet();  // native only: the meter at 0x83D1DD08
int32_t supportPinataSweetNSourMeterGetEventValue(int32_t tag, uint32_t event);
void supportPinataSweetNSourMeter_meAddTagRange(ds::dsList_s* source, int32_t first, int32_t end);
void supportPinataSweetNSourMeterInit();

// support_pinata_booty.cpp
void meGetRandomPosInSphereAboveGround(const ml::mlVec* centre, float radius, ml::mlVec* pos);
void supportPinataBootyCreateForAvatar(avatar::avatarInst_s* avatar);
uint32_t supportPinataBootyCreateMoneyAtPos(app::appScene_s* scene, const ml::mlVec* pos, uint32_t amount, float radius);
uint32_t meCreateBootyAtPos(app::appScene_s* scene, const ml::mlVec* pos, float radius, const int32_t* tags, uint32_t count, uint32_t perItem, uint32_t launch);

// support_pinata_wishingwell.cpp
void supportPinataWishingWellChooseBonusItems(avatar::avatarInst_s* well, int32_t amount);
void supportPinataWishingWellOutputBonusItems(avatar::avatarInst_s* well);
void meChooseItemsForRow(avatar::avatarInst_s* well, const supportPinataWishingWellParams_s* params, const supportPinataWishingWellRow_s* row);

// support_pinata_pickup.cpp
uint32_t supportPinataPickUpCanBePickedUp(avatar::avatarInst_s* avatar);
void supportPinataPickUpPickingUp(avatar::avatarInst_s* carrier, avatar::avatarInst_s* carried, float time, uint32_t held);
void supportPinataPickUpPuttingDown(avatar::avatarInst_s* carrier);
void supportPinataPickUpPutMeDownBoth(avatar::avatarInst_s* carried, const void* onto);

// support_pinata_crate.cpp
avatar::avatarInst_s* supportPinataCrateCreateRegular(app::appScene_s* scene, int32_t item);
void supportPinataCrateCashInCredits(avatar::avatarInst_s* crate, void* parent);
void supportPinataCrateSendInstantly(app::appScene_s* scene, uint32_t a, uint32_t b, uint32_t sceneId, uint32_t crateTag, int32_t content, uint32_t count, int32_t accessoryTag, uint32_t accessoryColour, int32_t transmutedFrom, const char16_t* note, uint64_t receiver, const char16_t* receiverName, uint32_t unused, uint32_t surpriseType, uint32_t resident, uint32_t gift);
void meOpenCrateCashInScene(uint32_t cash, void* parent, const char16_t* from);
void supportPinataCrateUpdateLog(const char16_t* title, const char16_t* text);
uint32_t supportPinataCrateIsCrateInGarden(int32_t tag, int32_t sceneId);
uint32_t meIsAnyCrateInGarden(int32_t sceneId);
int32_t meGetCrateContentTag(avatar::avatarInst_s* crate);
bool supportPinataTagCanGoInCrate(int32_t tag, uint32_t tagClass);  // native only
int32_t meCanAvatarGoInCrate(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player);
uint32_t meIsCrateUnlocked(uint32_t crate);
uint32_t meHasFreeCrateSlot();
void supportPinataCrateBeginSend(avatar::avatarInst_s* crate, void* parent, void* owner);
void meCreateActor(avatar::avatarInst_s** out, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, int32_t owner, float creationPlayedTime, float age, float modelScale, avatar::avatarInst_s* creator, uint32_t basicMind, const obj::gameIdComplete_s* gameId, const uint8_t* modelAid, serialise::serialiseStream_s* stream);

}  // namespace detip::native::support
