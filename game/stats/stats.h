#pragma once

// stats, native: the stats assets of the pinata tags: loading them by tag, building aids from them, and the getters of
// each kind. An aid text is a buffer of kAidTextSize bytes an aid string is printed into; an aid is an assetId_s of
// kAidSize bytes.

#include <cstdint>

#include "game/stats/stats_members_read.h"  // the members other modules read through accessors of their own
#include "game/stats/stats_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::stats {

// stats_common
void statsCommonGetStatsAidFromTag(int32_t tag, char* aid);
int32_t statsCommonGetIsUsingOwnModel(const statsCommon_s* stats);
void meBuildAidFromStats(const statsCommon_s* stats, char* aid, const char* format);
int32_t statsCommonGetAid(const statsCommon_s* stats, char* aid, const char* format);
int32_t statsCommonGetAidFromStats(const statsCommon_s* stats, uint8_t* aid, const char* format);
int32_t statsCommonGetDefaultModelAid(int32_t tag, uint8_t* aid);
int32_t statsCommonGetAidFromTag(int32_t tag, char* aid, const char* format);
int32_t statsCommonGetReactionAssetId(const statsCommon_s* stats, uint8_t* aid);
void statsCommonGetIconAid(const statsCommon_s* stats, uint8_t* aid);
void statsCommonGetJournalEntryLoctextAid(const statsCommon_s* stats, char* aid);
uint32_t statsCommonGetExcludeFromJournal(const statsCommon_s* stats);

// stats_common_avatarviewer
const statsCommonAvatarViewer_s* statsCommonAvatarViewerGetAvatarViewerStats(const avatar::avatarInst_s* object, int32_t tag);

// stats_manager
statsManager_s* statsManagerGetWorkspace();
void statsManagerInit();
statsManagerUnit_s* meLoadStats(int32_t tag);
// Native only: the lookup's slots (one a tag id, tags::End()) and the lookup emptied, as the app's init does when the
// stats are let go (docs/native_tags.md 3.3).
uint32_t statsManagerLookupEntries();
void statsManagerClearLookup();

// stats_actor_animal
const statsActorAnimal_MateData_s* statsActorAnimalGetMateData(const statsActorAnimal_s* stats, int32_t tag);
void statsActorAnimalGetMateAid(const statsActorAnimal_s* stats, uint8_t* aid, int32_t tag);
int32_t statsActorAnimalIsSpecialTag(const statsActorAnimal_s* stats);
int32_t statsActorAnimalGetReqLoctextAid(const statsActorAnimal_s* stats, uint32_t req, uint8_t* aid, uint32_t justForFun);
int32_t statsActorAnimalGetReqLoctextAidForMode(const statsActorAnimal_s* stats, uint32_t req, uint8_t* aid);

// stats_actor_movement
void statsActorMovementOpen(statsActorMovement_s* movement, const statsCommon_s* stats);
float statsActorMovementGetTurnRate(const statsActorMovement_s* movement, int32_t type, uint32_t playerControlled);
float statsActorMovementGetRuntimeSpeed(const statsActorMovement_s* movement, int32_t type, uint32_t unused, uint32_t kind, float fallback);
float statsActorMovementGetMeander(const statsActorMovement_s* movement, float* timeMin, float* timeMax);
uint32_t supportPinataTagClassifyGetOffsetFromStartOfClass(const uint32_t* table, int32_t tag);
float statsActorMovementGetAcceleration(const statsActorCommon_s* stats, int32_t type, uint32_t playerControlled);

// stats_actor_movement_runtime_speeds
void statsActorMovementGetRandomPause(const statsActorCommon_s* stats, float* timeMin, float* timeMax);
void _statsActorMovementRuntimeCalculateWalkSpeeds(statsActorMovement_s* movement, const statsCommon_s* stats, const char* className);
void _statsActorMovementRuntimeCalculateSwimSpeeds(statsActorMovement_s* movement, const statsCommon_s* stats, const char* className);

// stats_avatar
int32_t statsAvatarAccessoryGetModelAid(const statsAvatarAccessory_s* stats, int32_t tag, char* aid);
int32_t statsAvatarAccessoryGetBonus(const statsAvatarAccessory_s* stats, uint32_t bonus);
float statsAvatarBifCommonGetCatalystScaleValue(const statsAvatarBifCommon_s* stats, uint32_t catalyst);
void statsAvatarBifPlantGetSpecAid(const statsAvatarBifPlant_s* stats, uint8_t* aid);
int32_t statsAvatarBifPlantWeedGetNumSeed(const statsAvatarBifPlant_s* stats, uint32_t weed);
int32_t statsAvatarBifTreeRollChance(const statsAvatarBifTreeChance_s* table, int32_t low, int32_t high, int32_t key, int32_t index);
void statsAvatarBifTreeGetSpecAid(const statsAvatarBifTree_s* stats, uint8_t* aid);
uint32_t statsAvatarHomeGetType(const statsCommon_s* stats);
int32_t statsAvatarPropGetEmitterAid(const statsAvatarProp_s* stats, int32_t kind, uint8_t* aid);
float statsAvatarSeedGetStandTime(const statsAvatarSeed_s* stats);
float statsAvatarSeedGetPlantTime(const statsAvatarSeed_s* stats);

}  // namespace detip::native::stats
