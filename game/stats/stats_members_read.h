#pragma once

// stats_members_read, native: the stats members other modules read through accessors of their own, because the
// original read them inline from the asset. Each reads the named member of the record of the kind its callers hold
// (game/stats/stats_types.h); the comment of each gives the record's member and, where the original reads the same
// place of several kinds' records, which kind holds what there. They are defined in stats_members_read.cpp. A pointer
// taking accessor answers a pointer into the record (the callers read and write through it as the original did).
//
// The names are the earlier waves' (from what the callers do with the value); the members are the beta PDB's, so the
// two can disagree (statsActorAnimalGetGossipPattern reads a helper's gossip filter: the original's class 2 is the
// helpers). An accessor of the stats of a tag of no stats reads null: the callers test the record first, or the
// original read guest memory near 0 there (zeros), which the accessors that take null give back as 0.

#include <cstdint>

#include "game/stats/stats_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::stats {

// ---------------------------------------------------------------------------------------------------------------------
// statsCommon_s: every kind's common part
// ---------------------------------------------------------------------------------------------------------------------

int32_t statsCommonGetPartTagA(const statsCommon_s* stats);
int32_t statsCommonGetPartTagB(const statsCommon_s* stats);
uint32_t statsCommonGetIsTotemPiece(const statsCommon_s* stats);
int32_t statsCommonGetPartTag(const statsCommon_s* stats);

const uint8_t* statsCommonGetCalloutAid(const statsCommon_s* stats);
const uint8_t* statsCommonGetHitGroupAid(const statsCommon_s* stats);
const uint8_t* statsCommonGetAbilitiesAid(const statsCommon_s* stats);
const uint8_t* statsCommonGetActionGroupsAid(const statsCommon_s* stats);
const uint8_t* statsCommonGetExpressionAid(const statsCommon_s* stats);
uint32_t statsCommonGetJournalModel(const statsCommon_s* stats);
int32_t statsCommonGetRuffianTargetable(const statsCommon_s* stats);
int32_t statsCommonGetBasicValue(const statsCommon_s* stats);
int32_t statsAnimalGetBasicCost(const statsCommon_s* stats);
int32_t statsCommonGetHelperWage(const statsCommon_s* stats);
uint32_t statsCommonGetShopPrice(const statsCommon_s* stats);
uint32_t statsCommonGetBooty(const statsCommon_s* stats);
float statsCommonGetHelperWageScale(const statsCommon_s* stats);
float statsCommonGetShopBuyRate(const statsCommon_s* stats);
uint32_t statsCommonGetFixedScale(const statsCommon_s* stats);
int32_t statsCommonGetTakesProducerScale(const statsCommon_s* stats);
uint32_t statsGetUseGameScale(const statsCommon_s* stats);
float statsCommonGetScale(const statsCommon_s* stats);
float statsAnimalGetScale(const statsCommon_s* stats);
float statsCommonGetAvatarViewerScale(const statsCommon_s* stats);
float statsCommonGetMoveScale(const statsCommon_s* stats);
float statsCommonGetPodiumSize(const statsCommon_s* record);
float statsActorAnimalGetMateScale(const statsCommon_s* stats);
float statsGetGameScale(const statsCommon_s* stats);
int32_t statsCommonGetGoodSweetCount(const statsCommon_s* stats);
uint32_t statsCommonGetSizeClass(const statsCommon_s* stats);
uint32_t statsAnimalGetWord668(const statsCommon_s* stats);
uint32_t statsGetAnimalLevelWord(const statsCommon_s* stats);
uint32_t statsActorAnimalGetLevelWord(const statsCommon_s* stats);
uint32_t statsCommonGetStatValue(const statsCommon_s* common);
uint32_t statsCommonGetSortRank(const statsCommon_s* stats);
uint32_t statsCommonGetSweetCountIndex(const statsCommon_s* stats);
uint32_t statsCommonGetVisitCount(const statsCommon_s* stats);
uint32_t statsCommonGetDrainKind(const statsCommon_s* stats);
uint32_t statsCommonGetSortOrder(const statsCommon_s* stats);
uint32_t statsCommonGetBreakSize(const statsCommon_s* stats);
float statsCommonGetWakeHour(const statsCommon_s* stats);
uint32_t statsCommonGetStaysHidden(const statsCommon_s* stats);
uint32_t statsCommonGetPathOccupancyModel(const statsCommon_s* stats);
uint32_t statsCommonGetPathVolumeMask(const statsCommon_s* stats);
uint32_t statsGetAStarRepresentation(const statsCommon_s* stats);
int32_t statsCommonGetTrigger(const statsCommon_s* stats);
float statsCommonGetTriggerRadius(const statsCommon_s* stats);
int32_t statsCommonGetTriggerAvatar(const statsCommon_s* stats);
float statsCommonGetTriggerAvatarRadius(const statsCommon_s* stats);
void statsCommonLowerWord8(statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// statsActorCommon_s: an animal's or a helper's actor part
// ---------------------------------------------------------------------------------------------------------------------

const uint8_t* statsCommonGetTurningCircleAid(const statsCommon_s* stats);
const uint8_t* statsActorCommonGetSleepAid(const statsCommon_s* stats);
const uint8_t* statsCommonGetEntryPointAid(const statsCommon_s* stats);
const uint8_t* statsActorAnimalGetAbilityAid(const statsCommon_s* stats);
const uint8_t* statsActorCommonGetSpecialAbilityAid(const statsActorCommon_s* stats);
const uint8_t* statsCommonGetDistractionAid(const statsCommon_s* stats);
const uint8_t* statsGetSpecialParamsAid(const statsCommon_s* stats);
uint64_t statsAnimalGetSpecialAbilityAid(const statsCommon_s* stats);
uint32_t statsAnimalGetSpecialAbilityUnlimited(const statsCommon_s* stats);
uint8_t statsAnimalGetSpecialAbilityUses(const statsCommon_s* stats);
uint32_t statsAnimalGetSpecialAbilityAutomatic(const statsCommon_s* stats);
int32_t statsAnimalGetAutoAbilityId(const statsCommon_s* stats);

// The movement.
float statsCommonGetPlayerWalkRunAnimSpeedMax(const statsCommon_s* stats);
float statsCommonGetRunDefaultSpeed(const statsCommon_s* stats);
float statsCommonGetFlyTakeOffDistance(const statsCommon_s* stats);
float statsCommonGetMeanderSpeed(const statsCommon_s* stats);
float* statsActorAnimalGetWanderRadius(statsActorAnimal_s* stats);
float* statsActorCommonGetMeanderArriveRadius(statsActorCommon_s* stats);
float statsActorMovementGetMeanderStep(const statsActorMovement_s* movement);
float statsActorMovementGetMeanderMin(const statsActorMovement_s* movement);
float statsActorMovementGetMeanderMax(const statsActorMovement_s* movement);
int32_t statsCommonGetHomeTargetsWalk(const statsCommon_s* stats);
int32_t statsCommonGetHomeTargetsKind3(const statsCommon_s* stats);
int32_t statsCommonGetHomeTargetsFly(const statsCommon_s* stats);
int32_t statsCommonGetItemTag(const statsCommon_s* stats);
int32_t statsCommonGetClimbTag(const statsCommon_s* stats);
int32_t statsCommonGetFlyTag(const statsCommon_s* stats);
int32_t statsCommonGetClimbKind(const statsCommon_s* stats);
int32_t* statsActorCommonGetClimbKind(statsActorCommon_s* stats);
int32_t statsPinataGetClimbKind(const statsCommon_s* stats);
int32_t* statsActorCommonGetPerchLevel(statsActorCommon_s* stats);
float statsCommonGetRunSpeedScale(const statsCommon_s* stats);
int32_t statsPinataGetPerchKind(const statsCommon_s* stats);
int32_t statsCommonGetFlightTargetSize(const statsCommon_s* stats);
float statsCommonGetFlightPerchAhead(const statsCommon_s* stats);
int32_t statsActorCommonGetCanFly(const statsActorCommon_s* stats);
int32_t statsPinataGetCanPerch(const statsCommon_s* stats);
const statsActorMovementFlightModel_s* statsActorMovementGetFlightModel(const statsActorCommon_s* stats);

// The senses, the trample and the attributes.
float statsActorGetEyesightRange(const statsActorCommon_s* stats);
const float* statsActorCommonGetRange(const statsActorCommon_s* stats);
float* statsActorCommonGetSearchRadius(statsActorCommon_s* stats);
float statsCommonGetSearchRadius(const statsCommon_s* stats);
float* statsCommonGetSearchRadius(statsCommon_s* stats);
float* statsActorAnimalGetSearchRadius(statsCommon_s* stats);
float* statsActorAnimalGetSearchRange(statsActorAnimal_s* stats);
float statsCommonGetInterestRange(const statsCommon_s* stats);
float statsCommonGetFoodSearchRadius(const statsCommon_s* stats);
float statsAnimalGetFarmReach(const statsCommon_s* stats);
float statsActorGetPathSpeed(const statsActorCommon_s* stats);
const uint32_t* statsActorCommonGetTrampleMask(const statsActorCommon_s* stats);
uint32_t* statsActorCommonGetRestTimer(statsActorCommon_s* stats);
uint32_t statsCommonGetHomeRetryWord(const statsCommon_s* stats);
uint8_t statsAnimalGetByte1312(const statsCommon_s* stats);
uint8_t statsCommonGetParamsCount(const statsCommon_s* stats);
float statsAnimalGetSickTimeMin(const statsCommon_s* stats);
float statsAnimalGetSickTimeMax(const statsCommon_s* stats);
uint32_t statsAnimalGetNeverSick(const statsCommon_s* stats);
int32_t statsCommonGetFightLossDisappoints(const statsCommon_s* stats);
int32_t statsCommonGetProjectileTag(const statsCommon_s* stats);
int32_t statsCommonGetFightTag(const statsCommon_s* stats);
int32_t statsActorGetFightBundleTag(const statsActorCommon_s* stats);
int32_t statsCommonGetFightBundleTag(const statsCommon_s* stats);
float statsCommonGetPounceRange(const statsCommon_s* stats);
float statsCommonGetFightAudienceDistance(const statsCommon_s* stats);
float statsCommonGetProjectileTime(const statsCommon_s* stats);
float statsCommonGetProjectileGravity(const statsCommon_s* stats);
float statsActorGetBlockChance(const statsActorCommon_s* stats);
uint8_t statsCommonGetFightAbility(const statsCommon_s* stats);
uint8_t statsCommonGetAggression(const statsCommon_s* stats);
int32_t statsCommonGetFightKnockReaction(const statsCommon_s* stats);
int32_t statsCommonGetWateredResponse(const statsCommon_s* stats);
uint32_t statsActorAnimalGetWateringCanReaction(const statsCommon_s* stats);
int32_t statsCommonGetHitByFallingResponse(const statsCommon_s* stats);
float statsActorGetPathScaleMin(const statsActorCommon_s* stats);
float statsActorGetPathScaleReach(const statsActorCommon_s* stats);
float statsCommonGetPathScale(const statsCommon_s* stats);
int32_t statsActorGetCanTalk(const statsActorCommon_s* stats);
uint16_t statsActorGetRequiredFreeSurfaceUnits(const statsActorCommon_s* stats);
float statsAnimalGetLikesDistance(const statsCommon_s* stats);
float statsCommonGetHeightScale(const statsCommon_s* stats);
uint32_t statsCommonGetBodyRadiusSwitchMask(const statsCommon_s* stats);
float statsCommonGetBodyRadiusScale(const statsCommon_s* stats);
uint32_t statsCommonGetHappyMeterWildcardDefault(const statsCommon_s* stats);
uint32_t statsCommonGetNoHappyMeterRecalc(const statsCommon_s* stats);
int32_t statsCommonGetNoResidency(const statsCommon_s* stats);
float statsCommonGetHaloScale(const statsCommon_s* stats);
float statsGetFxScale(const statsCommon_s* stats);
float statsCommonGetFloatIconHeight(const statsCommon_s* stats);
const statsActorCommonHitTriangle_s* statsCommonGetHitResolverEdit(const statsCommon_s* stats);

// The cursor abilities, the wander, the scale and the time line.
uint32_t statsCommonGetResidentWalkAbility(const statsCommon_s* stats);
uint32_t statsCommonGetResidentRomanceAbility(const statsCommon_s* stats);
uint32_t statsCommonGetVisitorWalkAbility(const statsCommon_s* stats);
uint32_t statsCommonGetVisitorRomanceAbility(const statsCommon_s* stats);
float statsCommonGetMoveRadius(const statsCommon_s* stats);
float* statsActorCommonGetWanderRangeMin(statsActorCommon_s* stats);
float* statsActorCommonGetWanderRangeMax(statsActorCommon_s* stats);
float statsActorCommonGetRoamCloseScale(const statsActorCommon_s* stats);
float statsActorCommonGetRoamFarScale(const statsActorCommon_s* stats);
float statsPinataGetWanderNear(const statsCommon_s* stats);
float statsPinataGetWanderFar(const statsCommon_s* stats);
float* statsActorCommonGetRetryRangeMin(statsActorCommon_s* stats);
float* statsActorCommonGetRetryRangeMax(statsActorCommon_s* stats);
float* statsActorCommonGetWanderRange(statsActorCommon_s* stats);
int32_t* statsActorCommonGetSlowWander(statsActorCommon_s* stats);
float statsCommonGetActorScale(const statsCommon_s* stats);
float statsCommonGetTimeLineEarliestHour(const statsCommon_s* stats);
float statsCommonGetTimeLineLatestHour(const statsCommon_s* stats);
uint32_t statsAnimalGetHasGrowth(const statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// The places past the actor part, where an animal's and a helper's records hold different members
// ---------------------------------------------------------------------------------------------------------------------

uint32_t statsCommonGetUsesGatePaths(const statsCommon_s* stats);
int32_t statsActorAnimalGetPathsThroughGates(const statsCommon_s* stats);
int32_t statsCommonGetGateTimeout(const statsCommon_s* stats);
int32_t statsCommonGetOpensGates(const statsCommon_s* stats);
float statsCommonGetAngrySpeedModifier(const statsCommon_s* stats);
float statsCommonGetOvertimeSpeedModifier(const statsCommon_s* stats);
int32_t statsActorGetCashLevel(const statsActorCommon_s* stats, uint32_t level);
int32_t statsAnimalGetMoneyMin(const statsCommon_s* stats);
int32_t statsAnimalGetMoneyMax(const statsCommon_s* stats);
int32_t* statsActorAnimalGetHelpersMayInteract(statsActorAnimal_s* stats);
uint32_t statsActorAnimalGetDiet(const statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// statsActorHelper_s
// ---------------------------------------------------------------------------------------------------------------------

float statsCommonGetSeedLaunchYaw(const statsCommon_s* stats);
uint32_t statsCommonGetSeedLaunchKind(const statsCommon_s* stats);
float statsCommonGetSeedExclusionRadius(const statsCommon_s* stats);
const char* statsActorAnimalGetGossipPattern(const statsCommon_s* stats);
const char* statsCommonGetSpeechPattern(const statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// statsActorAnimal_s
// ---------------------------------------------------------------------------------------------------------------------

int32_t statsActorAnimalMateDataGetOffspringTag(const statsActorAnimal_MateData_s* mate);
int32_t statsActorAnimalMateDataGetHomeTag(const statsActorAnimal_MateData_s* mate);
uint32_t statsActorAnimalMateDataGetRomanceCue(const statsActorAnimal_MateData_s* mate);
int32_t statsActorAnimalMateDataGetHomeSpecies(const statsActorAnimal_MateData_s* mate);
float statsActorAnimalMateDataGetHeartbreak(const statsActorAnimal_MateData_s* mate);
float statsActorAnimalMateDataGetDistanceScale(const statsActorAnimal_MateData_s* mate);
int32_t statsActorAnimalGetEvolveTag(const statsCommon_s* stats);
int32_t* statsActorAnimalGetEvolveTag(statsActorAnimal_s* stats);
int32_t statsActorAnimalGetProduceTag(const statsCommon_s* stats);
int32_t statsActorAnimalGetShedTag(const statsCommon_s* stats);
int32_t statsCommonGetProduceShedTag(const statsCommon_s* stats);
uint32_t statsAnimalGetCanProduce(const statsCommon_s* stats);
uint32_t statsActorAnimalGetProducerUsesPartSwitch(const statsCommon_s* stats);
uint32_t statsActorAnimalGetProduceSwitch(const statsCommon_s* stats);
float statsActorAnimalGetProduceNotReadyWeight(const statsCommon_s* stats);
float statsActorAnimalGetProduceReadyWeight(const statsCommon_s* stats);
uint32_t statsAnimalGetShowsDisplacements(const statsCommon_s* stats);
float statsActorAnimalGetProduceHours(const statsCommon_s* stats);
float statsAnimalGetDizzyTime(const statsCommon_s* stats);
float statsAnimalGetAngryTime(const statsCommon_s* stats);
float* statsActorAnimalGetChildCircuitRange(statsActorAnimal_s* stats);
float* statsActorAnimalGetParentHearingRange(statsCommon_s* stats);
float statsAnimalGetInteractionDelay(const statsCommon_s* stats);
float statsGetCocoonGrowTime(const statsCommon_s* stats);
float statsGetCocoonBreakTime(const statsCommon_s* stats);
int32_t statsGetCocoonReplacement(const statsCommon_s* stats);
float statsAnimalGetValuePerDay(const statsCommon_s* stats);
float statsActorAnimalGetBabyUrgency(const statsActorAnimal_s* stats);
float statsActorAnimalGetImapInfluenceFood(const statsActorAnimal_s* stats);
float statsActorAnimalGetImapInfluenceFriend(const statsActorAnimal_s* stats);
float statsActorAnimalGetImapInfluenceFoe(const statsActorAnimal_s* stats);
float* statsActorAnimalGetExploreRange(statsActorAnimal_s* stats);
float statsActorAnimalGetGroundLow(const statsCommon_s* stats);
float statsActorAnimalGetGroundFreshness(const statsCommon_s* stats);
const statsActorAnimal_ImapStrategies_ImapFeedingGround_s* statsActorAnimalGetFeedingGround(const statsCommon_s* stats);
const statsActorAnimal_ImapStrategies_ImapSleepingGround_s* statsActorAnimalGetSleepingGround(const statsCommon_s* stats);
float statsActorAnimalGetAvoidanceDistance(const statsCommon_s* stats);
float* statsActorAnimalGetInvestigateExperience(statsActorAnimal_s* stats);
int32_t statsActorAnimalGetInvestigateExperienceKept(const statsActorAnimal_s* stats);
const statsActorAnimal_Hunter_s* statsCommonGetHuntHunter(const statsCommon_s* stats);
const statsActorAnimal_Prey_s* statsCommonGetHuntPrey(const statsCommon_s* stats);
float* statsActorCommonGetTrappedWait(statsActorCommon_s* stats);
int32_t* statsCommonGetGroomsAtSurface(statsCommon_s* stats);
float statsCommonGetDrinkTime(const statsCommon_s* stats);
float* statsActorAnimalGetEvolveTime(statsActorAnimal_s* stats);
int32_t* statsActorAnimalGetFrogCalls(statsActorAnimal_s* stats);
float* statsActorAnimalGetEvolveChance(statsActorAnimal_s* stats);
int32_t statsAnimalGetVariantCost(const statsCommon_s* stats, uint32_t index);
uint32_t statsActorAnimalGetVariantColour(const statsCommon_s* stats, uint32_t index);
int32_t statsCommonGetTotemPoleTag(const statsCommon_s* stats);
int32_t statsGetTotemHead(const statsCommon_s* stats);
float statsCommonGetPestBadBehaviourDelay(const statsCommon_s* stats);
float* statsActorAnimalGetPestHarmDelay(statsCommon_s* stats);
float statsActorAnimalGetPestHarmDelay(const statsActorAnimal_s* stats);
float statsCommonGetPestStartFightsBlockTime(const statsCommon_s* stats);
int32_t* statsActorAnimalGetPestMaxCoughs(statsCommon_s* stats);
int32_t statsActorAnimalGetPestMaxCoughs(const statsActorAnimal_s* stats);
int32_t* statsActorAnimalGetPestMaxBadBehaviours(statsCommon_s* stats);
int32_t statsActorAnimalGetPestMaxBadBehaviours(const statsActorAnimal_s* stats);
int32_t* statsActorAnimalGetPestMaxSecondaryBehaviours(statsCommon_s* stats);
int32_t statsActorAnimalGetPestMaxSecondaryBehaviours(const statsActorAnimal_s* stats);
int32_t statsActorAnimalGetPestSoilCount(const statsActorAnimal_s* stats);
int32_t statsActorAnimalGetPestSurfaceCount(const statsActorAnimal_s* stats);
const uint8_t* statsCommonGetFirstSightingCutsceneAid(const statsCommon_s* common);
const char* statsCommonGetFirstSightingAudioCue(const statsCommon_s* stats);
const uint8_t* statsActorAnimalGetRoomPropsAid(const statsCommon_s* stats);
uint32_t statsAnimalGetAbilityFlag(const statsCommon_s* stats, uint32_t index);
uint32_t statsAnimalGetKeepsVisitors(const statsCommon_s* stats);
int32_t statsCommonGetAnimalCanDo(const statsCommon_s* common);
int32_t statsCommonGetAppearsWithoutRequirement(const statsCommon_s* stats);
float statsAnimalGetHappiestValue(const statsCommon_s* stats);
int32_t statsActorCommonGetKindFights(const statsActorCommon_s* stats);
int32_t statsCommonGetDislikesBadSmells(const statsCommon_s* stats);
float statsActorCommonGetCaughtScale(const statsActorCommon_s* stats);
uint32_t statsCommonGetAccessoryHatMarksBody(const statsCommon_s* stats);
uint32_t statsCommonGetAccessoryHeadMarksBody(const statsCommon_s* stats);
const char* statsCommonGetClassName(const statsCommon_s* stats);
const char* statsActorCommonGetTagName(statsActorCommon_s* stats);
const uint8_t* statsActorCommonGetAid(statsActorCommon_s* stats);
uint64_t statsActorCommonGetAidAsXuid(statsActorCommon_s* stats);
const uint8_t* statsGetOwnerLineAid(const statsCommon_s* stats);
uint32_t statsAnimalGetTextureVariant(const statsCommon_s* stats);
uint32_t statsActorAnimalGetTextureVariants(const statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// The avatar kinds
// ---------------------------------------------------------------------------------------------------------------------

int32_t statsCommonGetAccessoryPos(const statsCommon_s* stats);
int32_t statsAvatarAccessoryGetPos(const statsAvatarAccessory_s* stats);
const uint8_t* statsAvatarAccessoryGetAppearParticleAid(const statsAvatarAccessory_s* stats);
uint32_t statsCommonGetBifFlags(const statsCommon_s* common);
uint32_t* statsCommonGetBifPlantFlags(statsCommon_s* stats);
uint32_t statsCommonGetCastsShadow(const statsCommon_s* stats);
int32_t statsCommonGetPlantTag(const statsCommon_s* stats);
int32_t statsCommonGetObjectProjectileTag(const statsCommon_s* stats);
int32_t statsCommonGetProduceTag(const statsCommon_s* common);
float statsCommonGetObjectFloatIconHeight(const statsCommon_s* stats);
const bifColourDispStats_s& statsAvatarFlowerHeadGetColourDispSpec(const statsCommon_s* stats);
float statsAvatarFlowerHeadGetTimer(const statsCommon_s* stats);
const uint8_t* statsHouseGetInteriorAid(const statsCommon_s* stats);
uint32_t* statsAvatarHomeGetLullabyCue(statsCommon_s* stats);
uint32_t statsCommonGetMoneyValue(const statsCommon_s* stats);
const uint8_t* statsCommonGetProjectileHitFxAid(const statsCommon_s* stats);
float statsCommonGetProjectileHitFxScale(const statsCommon_s* stats);
const uint8_t* statsCommonGetLineAid(const statsCommon_s* stats);
int32_t statsGetHasLocName(const statsCommon_s* stats);
int32_t statsGetLocNameTag(const statsCommon_s* stats);
uint32_t statsSeedGetIsWeed(const statsCommon_s* stats);
int32_t statsSeedGetPlayerPoints(const statsCommon_s* stats);
const char* statsActorHelperGetGossipPattern(const statsCommon_s* stats);
const char* statsShopkeeperGetSpeechPhrasePattern(const statsCommon_s* stats);
const uint8_t* statsCommonGetShopKeeperReqTextAid(const statsCommon_s* common);
uint32_t statsCommonGetToolLevel(const statsCommon_s* common);
const supportPinataAvatarSweetCommonStats_s* statsCommonGetSweetCommon(const statsCommon_s* stats);
int32_t statsCommonGetStaysForObject(const statsCommon_s* stats);
int32_t* statsCommonGetToyPodReady(statsCommon_s* stats);
uint32_t statsCommonGetViewerAnimSet(const statsCommon_s* stats);

// ---------------------------------------------------------------------------------------------------------------------
// The units
// ---------------------------------------------------------------------------------------------------------------------

statsCommon_s* statsInstGetData(const avatar::avatarInst_s* inst);
statsManagerUnit_s* statsOpenForTag(int32_t tag);
statsCommon_s* statsUnitGetData(const statsManagerUnit_s* unit);
void statsCloseUnit(statsManagerUnit_s* unit);

}  // namespace detip::native::stats
