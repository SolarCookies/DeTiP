#pragma once

// pinatajuice, native: the functions of a pinata's juice that have native versions, by the source file they mirror.
// Each is marked with its guest symbol where it is defined.
//
// The serialisers are native on the native serialise stream; what they call of other modules (the game id, food source,
// label data and action table serialisers) is pending.
//
// The net sync packers, unpackers and live message sends and handlers are in pinatajuice_netsync.h; the fields other
// modules read and write in place are in pinatajuice_inst_fields.h.

#include <cstdint>

#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::asset {

struct assetMiscRecord_s;

}  // namespace detip::native::asset

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarParams_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataSpeechPhrase_s;

}  // namespace detip::native::support

namespace detip::native::pinatajuice {

// pinatajuice_donetsync.cpp, pinatajuice_dov2netsync.cpp and pinatajuice_netsync.cpp
void pinatajuiceDOV1NetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceDOV1CreateData_s* data);
void pinatajuiceDOV2NetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceDOV2CreateData_s* data);
void pinatajuiceNetSyncExtraValueExecute(pinatajuiceInst_s* juice, const pinatajuiceCreateData_s* data);

// pinatajuice_expression.cpp
const pinatajuiceExpressionParams_s* pinatajuiceExpressionGetParams(int32_t owner, int32_t tag);
void pinatajuiceExpressionSetupParams(avatar::avatarParams_s* params, int32_t owner, int32_t tag);

// pinatajuice_floaticons.cpp
void pinatajuiceFloatIcons_meGetRequirementIconAid(const pinatajuiceInst_s* juice, uint8_t* aid, uint32_t requirementId);
uint32_t pinatajuiceFloatIcons_meGetGameTimeIcon(const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid);
uint32_t pinatajuiceFloatIcons_meGetImageFromTagGroupA(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image);
uint32_t pinatajuiceFloatIcons_meGetPlayerStateIcon(const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid);
uint32_t pinatajuiceFloatIcons_meGetPlayerAwardsIcon(const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid);
uint32_t pinatajuiceFloatIcons_meGetImageFromTagGroupB(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image);
uint32_t pinatajuiceFloatIcons_meGetImageFromTagA(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image);
uint32_t pinatajuiceFloatIcons_meGetImageFromTagB(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image);
uint32_t pinatajuiceFloatIcons_meGetImageFromTagC(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image);
void pinatajuiceFloatIconsConstruct(const pinatajuiceInst_s* juice, pinatajuiceFloatIcons_s* icons);
void pinatajuiceFloatIconsDestruct(pinatajuiceFloatIcons_s* icons);
uint32_t pinatajuiceFloatIconsTick(pinatajuiceFloatIcons_s* icons, float step, float rate);
void pinatajuiceFloatIconsDraw(const pinatajuiceFloatIcons_s* icons, const ml::mlVec* pos, float size);
void pinatajuiceFloatIconsSetIcon(pinatajuiceFloatIcons_s* icons, uint32_t icon, const uint8_t* aid);
void pinatajuiceFloatIconsGetPos(const pinatajuiceFloatIcons_s* icons, avatar::avatarInst_s* avatar, ml::mlVec* pos);
int32_t pinatajuiceFloatIcons_Serialise(serialise::serialiseStream_s* stream, pinatajuiceFloatIcons_s* icons);

// pinatajuice_inst.cpp
// Native only: whether the juice's pinata counts in the garden budget (its owner is not one of those the budget leaves
// out), as PlaceNew and the destruct decide when they add and remove its tag. For the budget's view (game/budget).
bool pinatajuiceCountsInGardenBudget(const pinatajuiceInst_s* juice);
void pinatajuiceInstConstruct(pinatajuiceInst_s* juice, const app::appScene_s* scene, const pinatajuiceCreateParams_s* params, avatar::avatarInst_s* avatar, uint32_t restoring);
void pinatajuiceInstDestruct(pinatajuiceInst_s* juice);
void pinatajuiceInstTick(pinatajuiceInst_s* juice);
void pinatajuiceTeamDataDestruct(avatar::avatarInst_s* avatar);
avatar::avatarInst_s* pinatajuiceGetPickingUp(pinatajuiceInst_s* juice);
void pinatajuiceSetOwner(pinatajuiceInst_s* juice, int32_t owner);
void pinatajuiceSetGameScale(pinatajuiceInst_s* juice, double gameScale);
void pinatajuiceSetProperties(pinatajuiceInst_s* juice, uint32_t props);
void pinatajuiceClearProperties(pinatajuiceInst_s* juice, uint32_t props);
void pinatajuiceSetBasicValue(pinatajuiceInst_s* juice, int32_t basicValue);
void pinatajuiceSetValueBonus(pinatajuiceInst_s* juice, uint32_t type, int32_t value);
void pinatajuiceSetValueMultiplier(pinatajuiceInst_s* juice, uint32_t type, double value);
void pinatajuice_meSyncDirtyRelations(pinatajuiceInst_s* juice);
void pinatajuiceSetOpponent(pinatajuiceInst_s* juice, const avatar::avatarInst_s* opponent);
void pinatajuiceInstOnSceneInsert(pinatajuiceInst_s* juice);
void pinatajuiceAffectDiggableSurface(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint32_t affect);
int32_t pinatajuiceGetValue(const pinatajuiceInst_s* juice);
void pinatajuiceColourApply(pinatajuiceInst_s* juice);
void pinatajuiceSetPickedUpByAvatar(pinatajuiceInst_s* juice, avatar::avatarInst_s* picker);
void pinatajuiceClearPickedUp(pinatajuiceInst_s* juice);
void pinatajuiceAddMemory(pinatajuiceInst_s* juice, uint32_t event, avatar::avatarInst_s* avatar, uint32_t a);
avatar::avatarInst_s* pinatajuiceGetActorFromRelationship(const pinatajuiceInst_s* juice, uint32_t a, int32_t index);
void pinatajuiceAddRelationship(pinatajuiceInst_s* juice, uint32_t type, avatar::avatarInst_s* owner, avatar::avatarInst_s* relative);
float meGetFixedUpAxisAngle(const pinatajuiceInst_s* juice, float current);
int32_t meGetAxisClosestToCurrentAngle(const pinatajuiceInst_s* juice);
uint32_t pinatajuiceGetLastDirectedByIsLocal(const pinatajuiceInst_s* juice);
void pinatajuiceSetIsFlagged(pinatajuiceInst_s* juice, uint32_t flagged);
void meTickFlagged(pinatajuiceInst_s* juice);
uint32_t pinatajuiceScaleToCode(float scale);
float pinatajuiceScaleFromCode(uint32_t code);
int32_t pinatajuiceSetModelVersion(const char* name);
void pinatajuice_meTickRotate(pinatajuiceInst_s* juice);
uint32_t pinatajuiceGetFloatIconsAlpha(const pinatajuiceInst_s* juice, uint32_t properties, int32_t* icon);
void pinatajuiceSetUserDefinedName(pinatajuiceInst_s* juice, const char16_t* name);
uint32_t pinatajuiceRenameAvatar(avatar::avatarInst_s* actor, const char16_t* name);
int32_t pinatajuiceUserDefinedName_Serialise(serialise::serialiseStream_s* stream, char16_t* name);
int32_t pinatajuiceImpacts_Serialise(serialise::serialiseStream_s* stream, pinatajuiceImpacts_s* impacts);
int32_t pinatajuiceValueExtra_Serialise(serialise::serialiseStream_s* stream, pinatajuiceValueExtra_s* extra);
int32_t pinatajuiceRotate_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRotate_s* rotate);
int32_t pinatajuiceColour_Serialise(serialise::serialiseStream_s* stream, pinatajuiceColour_s* colour);
int32_t pinatajuiceInst_Serialise(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice);

// pinatajuice_message_handler.cpp
void pinatajuiceInstMessageHandler(pinatajuiceInst_s* juice, obj::objMsg_s* msg);

// pinatajuice_message.cpp
uint32_t pinatajuiceGetIsIntersectingOtherAvatars(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t notify, ds::dsList2_s* blockers, const ds::dsList2_s* ignore);
uint32_t meDoesAvatarStopPlacement(const avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);
uint32_t meCheckHits(const avatar::avatarInst_s* avatar, const scene::sceneObjHitWorkspace_s* hit, int32_t count, uint32_t notify, ds::dsList2_s* blockers);
void meModifyActions(avatar::avatarInst_s* avatar, cursor::cursorInst_s* cursor, uint32_t a, uint32_t enable);

// pinatajuice_relations.cpp
void pinatajuice_meDropToGround(avatar::avatarInst_s* avatar);
void pinatajuiceRelationsResolveGameIdRelationsData(pinatajuiceInst_s* juice, pinatajuiceRelations_s* relations);
void pinatajuiceRelationsAvatarRemoved(pinatajuiceInst_s* juice, pinatajuiceRelations_s* relations, avatar::avatarInst_s* avatar, uint32_t react);
void meCountById(void* block, void* data);
void meGetDistressedMaskForAllBabies(void* block, void* data);
void meCountFollowingBabies(void* block, void* data);
void meEggRemoved(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* egg);
void meBabyAdded(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* baby, avatar::avatarInst_s* owner);
void meBabyRemoved(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* avatar);
void meTwinRemoved(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* avatar);
void meParentRemoved(pinatajuiceInst_s* juice, pinatajuiceRelationsUnit_s* unit, avatar::avatarInst_s* avatar);
void meUnrelatedRemoved(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar);
int32_t pinatajuiceRelationsSaveUnit_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRelationsSaveUnit_s* unit);
int32_t pinatajuiceRelations_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRelations_s* relations);

// pinatajuice_runtime.cpp
void meSetupHasFlags(const pinatajuiceInst_s* juice, pinatajuiceRuntime_s* runtime);
uint32_t meCanPinataFight(const stats::statsCommon_s* stats, const char* name);
void meSetupAnimDistances(const pinatajuiceInst_s* juice, pinatajuiceRuntime_s* runtime);

// pinatajuice_speechevents.cpp
void pinatajuiceSpeechEventsStart(pinatajuiceInst_s* juice, const support::supportPinataSpeechPhrase_s* speaker);
void pinatajuiceSpeechEventsStop(pinatajuiceInst_s* juice);
void pinatajuiceSpeechEventsTick(pinatajuiceInst_s* juice);

// pinatajuice_status.cpp
float pinatajuiceSpeechEventsGetInterval(const pinatajuiceInst_s* juice);
int32_t pinatajuiceStatusGetStatus(const pinatajuiceInst_s* juice);
int32_t* pinatajuiceStatusGetParamsLoaded();
void pinatajuiceStatusSetParams(const asset::assetMiscRecord_s& record);
void pinatajuiceStatusCheck(pinatajuiceInst_s* juice);
const char16_t* pinatajuiceStatusGetUserDefinedNameAndStatus(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice
