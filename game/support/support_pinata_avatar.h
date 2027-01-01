#pragma once

// support, native: the pinata avatar support functions (stage 1 game/support/support_pinata/support_pinata_avatar.cpp
// and every file of its folder but the sweets'), by the source file they mirror. Each is marked with its guest symbol
// where it is defined.
//
// Not native: nothing of these files is left out. The net sync files pack and unpack guest network bits through the
// net and live modules' packers (pending), as the other native net sync files do.

#include <cstdint>

#include "game/fx/fx_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food or drink source (game/scene)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// support_pinata_avatar.cpp
const ml::mlVec* supportPinataGetCursorOffsets();  // native only: g_supportPinataCursorOffsets (0x820E6260)
uint32_t supportPinataAvatarCanBreakThroughObstruction(avatar::avatarInst_s* actor, avatar::avatarInst_s* obstruction);
void meAddLifeSweetToVolume(avatar::avatarInst_s* avatar, const ml::mlVec* sphere);
uint32_t supportPinataAvatarTickFall(avatar::avatarInst_s* avatar, float step, float gravity, uint32_t pitch, float* height, float* pitchAngle, float* roll, float bounce, float drag, void* hitData, int32_t mayBounce, int32_t keepInGarden, int32_t keepOnSurface);
avatar::avatarInst_s* supportPinataAvatarTransmute(avatar::avatarInst_s* avatar, int32_t tag);
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);
uint32_t supportPinataAvatarIsObstruction(avatar::avatarInst_s* avatar);
void supportPinataAvatarLogPlayerEvent(avatar::avatarInst_s* avatar, uint32_t event);
int32_t supportPinataAvatarGetInteractPosAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* pos, float* radius, uint32_t useCursor);
int32_t supportPinataAvatarGetInteractOffsetAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* offset, float* radius, uint32_t a);
void supportPinataAvatarApplyInteractOffsetToPos(avatar::avatarInst_s* avatar, ml::mlVec* pos);
void supportPinataAvatarSetPosAndApplyInteractOffset(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
void supportPinataAvatarAdjustPitch(avatar::avatarInst_s* avatar, float amount, float blend, float* height, float* pitch, float* roll);
void supportPinataAvatarFadeOut(avatar::avatarInst_s* avatar, float time, float duration);
void supportPinataAvatarCreateGoodSweetsAndLifeSweet(avatar::avatarInst_s* avatar);
void supportPinataAvatarSetupAvailability(avatar::avatarInst_s* avatar, uint32_t available);
void supportPinataAvatarSendAvatarDroppedToNearestAnimal(avatar::avatarInst_s* avatar);
void meTellNearbyAnimalsAboutSweetExplosion(avatar::avatarInst_s* avatar, uint32_t count);
void meCreateItemsInsideAvatar(avatar::avatarInst_s* avatar, uint32_t lifeSweet, uint32_t seedFromGarden, const ds::dsList2_s* tags, uint32_t count);
void meAddItemsToVolume(avatar::avatarInst_s* avatar, const ml::mlVec* sphere, float radius, uint32_t seedFromGarden, const ds::dsList2_s* tags, uint32_t count, float minSpeed, float maxSpeed);
uint32_t meUpdateVelocityForGardenBoundaries(avatar::avatarInst_s* avatar, const ml::mlVec* pos, ml::mlVec* velocity, float* bounced);

// support_pinata_avatar_deflect.cpp
uint32_t supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(avatar::avatarInst_s* avatar);

// support_pinata_avatar_drink.cpp
void supportPinataAvatarDrinkGenerateDrinkSources(avatar::avatarInst_s* avatar);
void supportPinataAvatarDrinkRemoveDrinkSources(avatar::avatarInst_s* avatar);
void supportPinataAvatarDrinkDisableDrinkSources(avatar::avatarInst_s* avatar);
scene::scenePinataFoodSource_s* supportPinataAvatarDrinkGetClosestDrinkSourceFromAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* owner);

// support_pinata_avatar_eat.cpp
void supportPinataAvatarEatRelease(supportPinataAvatarEatData_s* eat);
void supportPinataAvatarEatTick(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food);
void supportPinataAvatarEatMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, obj::objMsg_s* msg);
void meFindMouthLocator(avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits);
void supportPinataAvatarEatGetMouthWp(avatar::avatarInst_s* avatar, ml::mlVec* pos);
void supportPinataAvatarEat_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, int32_t mode);
uint32_t meBitsBeingEaten(avatar::avatarInst_s* avatar, avatar::avatarInst_s* explosion, avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits, float* timer);
uint32_t meAvatarBeingEaten(avatar::avatarInst_s* avatar, avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits, float* timer);
void meGetMouthPos(const supportPinataAvatarEatFoodBits_s* bits, avatar::avatarInst_s* eater, ml::mlVec* pos);
int32_t supportPinataAvatarEatIndividualBit_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatFoodBit_s* bit);
int32_t supportPinataAvatarEatFoodBits_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatFoodBits_s* bits);
int32_t supportPinataAvatarEatData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatData_s* eat);

// support_pinata_avatar_eat/support_pinata_avatar_eat_netsync.cpp
void supportPinataAvatarEatNetSyncSendEat(avatar::avatarInst_s* eater, avatar::avatarInst_s* food);
void supportPinataAvatarEatNetSyncHandleEat(avatar::avatarInst_s* eater, const live::liveMsg_s* msg, uint32_t offset);

// support_pinata_avatar_explode.cpp
void supportPinataAvatarExplode_meSetMode(supportPinataAvatarExplodeReform_s* reform, int32_t mode);
uint32_t meSpawnParticleEffect(supportPinataAvatarExplodeReform_s* reform, const char* name, const ml::mlVec* pos);
int32_t supportPinataAvatarExplodeSpinBitData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarExplodeSpinBitData_s* bit);
int32_t supportPinataAvatarExplodeReform_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarExplodeReform_s* reform);
int32_t supportPinataAvatarExplodeReformTick(supportPinataAvatarExplodeReform_s* reform);

// support_pinata_avatar_front.cpp
float supportPinataAvatarFrontGetDistanceForActor(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, uint32_t useFrontDistance);
void supportPinataAvatarFrontGetPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, ml::mlVec* pos, uint32_t unused, uint32_t useAvatarYaw);
void supportPinataAvatarFrontGetApproachPositionUsingYaw(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, float yaw, ml::mlVec* pos, float* outDist);

// support_pinata_avatar_harvest.cpp
void supportPinataAvatarHarvestInit(avatar::avatarInst_s* avatar, avatar::avatarInst_s* plant, supportPinataAvatarHarvest_s* harvest, uint32_t locator);
void supportPinataAvatarHarvestMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest, obj::objMsg_s* msg);
void supportPinataAvatarHarvestTick(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest);
uint32_t meCanHarvestAvatar(avatar::avatarInst_s* gardenOwner, avatar::avatarInst_s* avatar);
void supportPinataAvatarHarvest_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarHarvest_s* harvest, int32_t mode);
int32_t supportPinataAvatarHarvest_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarHarvest_s* harvest);

// support_pinata_avatar_harvest_netsync.cpp
void supportPinataAvatarHarvestNetSyncSendHarvest(avatar::avatarInst_s* harvester, avatar::avatarInst_s* avatar);
void supportPinataAvatarHarvestNetSyncHandleHarvest(avatar::avatarInst_s* harvester, const live::liveMsg_s* msg, uint32_t offset);

// support_pinata_avatar_hide.cpp
void supportPinataAvatarHideRemove(avatar::avatarInst_s* avatar, uint32_t flags);
void supportPinataAvatarHideReturn(avatar::avatarInst_s* avatar, uint32_t flags);
void supportPinataAvatarHideRemoveToParty(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t effect, fx::effectDisintegrateCallback callback, avatar::avatarInst_s* callbackAvatar, void* callbackData);
void meSupportPinataAvatarHideSendMessage(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t toParty, uint32_t flags);
void supportPinataAvatarHideHandleMessage(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);

// support_pinata_avatar_netsync.cpp
void supportPinataAvatarNetSyncSendForcePositionAndLand(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t land);
void supportPinataAvatarNetSyncHandleForcePositionAndLand(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout);
void supportPinataAvatarNetSyncHandleCalloutExec(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void meSendSwitchState(avatar::avatarInst_s* avatar, uint32_t switchId, uint32_t on);
void meHandleSwitchState(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void meSendAvatarToHost(avatar::avatarInst_s* avatar);
void supportPinataAvatarNetSyncCalcNewPos(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t onSurface);

// support_pinata_avatar_path.cpp
void supportPinataAvatarPathLevelDiggableSurface(avatar::avatarInst_s* avatar);
uint32_t supportPinataAvatarPathHandleCanBePlacedMsg(avatar::avatarInst_s* avatar, obj::objMsg_s* msg, avatar::avatarInst_s* extra);
uint32_t supportPinataAvatarPathAreGuardVolumesClear(avatar::avatarInst_s* avatar, ds::dsList2_s* blockers, const ds::dsList2_s* ignore);

// support_pinata_avatar_place.cpp
avatar::avatarInst_s* supportPinataAvatarPlace(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
avatar::avatarInst_s* supportPinataAvatarPlaceEx(avatar::avatarInst_s* avatar, float a, float b, const ml::mlVec* pos);
avatar::avatarInst_s* meCreateNewInst(avatar::avatarInst_s* avatar, float a, float b, const ml::mlVec* pos, uint32_t c, uint32_t flags);
avatar::avatarInst_s* meCreateNewInstFromTag(int32_t tag, uint32_t a, uint32_t b, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t c, app::appScene_s* scene);
avatar::avatarInst_s* meSupportAvatarPlaceCreateAvatarCommon(app::appScene_s* scene, int32_t tag, int32_t tagClass, float age, const ml::mlVec* pos, ml::mlRot_s* rot, float scale, uint32_t flags);
void supportPinataAvatarPlaceApplyDefaults(avatar::avatarInst_s* avatar, app::appScene_s* scene);

// support_pinata_avatar_pos.cpp
void supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
void supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(avatar::avatarInst_s* avatar, float scaleY);
uint32_t supportPinataAvatarPosIsMoving(avatar::avatarInst_s* avatar, const supportPinataAvatarPosMove_s* move);
uint32_t supportPinataAvatarPos_meGetSolidHitVolWPandRadius(avatar::avatarInst_s* avatar, ml::mlVec* wp, float* radius);
void supportPinataAvatarPos_meGetGroundHeight(avatar::avatarInst_s* avatar, const ml::mlVec* wp, float* height);
void meShakeThatAss(avatar::avatarInst_s* avatar, const supportPinataAvatarPosWobble_s* wobble);
int32_t supportPinataAvatarPosMove_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarPosMove_s* move);
int32_t supportPinataAvatarPosWobble_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarPosWobble_s* wobble);

// support_pinata_avatar_producepoint.cpp
supportPinataAvatarProducePoint_s* supportPinataAvatarProducePointAlloc(avatar::avatarInst_s* avatar, int32_t tag, uint32_t locatorId);
int32_t supportPinataAvatarProducePointTick(supportPinataAvatarProducePoint_s* point);
void supportPinataAvatarProducePointOneRemoved(supportPinataAvatarProducePoint_s* point, avatar::avatarInst_s* item);
void supportPinataAvatarProducePointSetPause(supportPinataAvatarProducePoint_s* point, obj::objMsg_s* msg, uint32_t pause);
void supportPinataAvatarProducePointPutItemInEmptySlot(supportPinataAvatarProducePoint_s* point, avatar::avatarInst_s* item, uint32_t slot);
avatar::avatarInst_s* supportPinataAvatarProducePointCreate(supportPinataAvatarProducePoint_s* point, uint32_t slot, app::appScene_s* scene, uint32_t flags);
uint32_t supportPinataAvatarProducePoint_meGetEmptyProduceSlot(supportPinataAvatarProducePoint_s* point, uint32_t* slot);
uint32_t meMakeProduceItem(supportPinataAvatarProducePoint_s* point, uint32_t slot);
int32_t supportPinataAvatarProducePt_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarProducePt_s* pt);
int32_t supportPinataAvatarProducePoint_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarProducePoint_s* point);

// support_pinata_avatar_producepoint/support_pinata_avatar_producepoint_state.cpp
void supportPinataAvatarProducePointStateDump(supportPinataAvatarProducePointState_s* state, const supportPinataAvatarProducePoint_s* point);
void supportPinataAvatarProducePointStateRestore(supportPinataAvatarProducePoint_s* point, const supportPinataAvatarProducePointState_s* state);
void supportPinataAvatarProducePointStatePatchUpProdPointCallback(avatar::avatarInst_s* item, const obj::gameIdComplete_s* result, void* point);

// support_pinata_avatar_seed.cpp
// (meGetTargetPos and meCheckEdgeTrgPos are the file's own, in its anonymous namespace.)
uint32_t supportPinataAvatarSeedCanLaunch(app::appScene_s* scene, const ml::mlVec* origin, float* yaw, const supportPinataAvatarSeedLaunchData_s* launch, uint32_t tries, ml::mlVec* pos, ml::mlVec* dir);
uint32_t supportPinataAvatarSeedCreateFromHelper(int32_t tag, avatar::avatarInst_s* helper);
void supportPinataAvatarSeedThrowIntoGarden(int32_t tag, avatar::avatarInst_s* parent);
void supportPinataAvatarSeedGenerateSeeds(avatar::avatarInst_s* avatar, int32_t tag, const ml::mlVec* pos, const ml::mlVec* target, uint32_t count);
int32_t supportPinataAvatarSeedLaunchData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSeedLaunchData_s* launch);

// support_pinata_avatar_squash.cpp
void supportPinataAvatarSquashInitSquashEffect(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash, const char* asset);
uint32_t supportPinataAvatarSquashUpdateSquashEffect(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash);
void supportPinataAvatarSquashUndoSquash(supportPinataAvatarSquashScaleEffect_s* squash, avatar::avatarInst_s* avatar);
void supportPinataAvatarSquash_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash, int32_t mode);
void supportPinataAvatarSquash_meSquashEffectApply(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash);
uint32_t supportPinataAvatarSquash_meSquashEffectGet(int32_t mode, supportPinataAvatarSquashScaleEffect_s* squash);
uint32_t supportPinataAvatarSquash_meSquashEffectIsAtEnd(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash);
int32_t supportPinataAvatarSquashScaleEffect_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSquashScaleEffect_s* squash);

// support_pinata_avatar_triggervolume.cpp
uint32_t supportPinataAvatarTriggerVolumeIsEmpty(avatar::avatarInst_s* avatar, const ds::dsList2_s* tags);

}  // namespace detip::native::support
