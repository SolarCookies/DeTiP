#pragma once

// scene, native: the functions of the pinata food source and search area of the scene module that have native
// versions, by the source file they mirror: the food and drink sources of the garden (inserting, eating, removing and
// saving them, their net pack, the closest source searches) and the pinata searches for avatars (by tag, class and
// state, the flag tests, the fight, group and ruffian target searches). Each is marked with its guest symbol where it
// is defined.
//
// A food source is a block of one of the food source workspace's page lists, filed in the scene's partition under the
// list mask 64 (128 for the drinks, type 9). meFindClose walks the partition's avatars around a point through
// meFindCloseAvatarIterator; the searches built on it pass a match on the candidate's tag (meMatchPinataTag and the
// rest), the search flags scenePinataSearchFlagsTestAvatarAgainst tests, and an extra test of their own.

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

// scene_pinata_foodsource.cpp
void scenePinataFoodSourceUpdate(scenePinataFoodSource_s* source, const ml::mlVec* pos, app::appScene_s* scene);  // the partition shape at pos
scenePinataFoodSource_s* scenePinataFoodSourceInsert(scenePinataFoodSourceWorkspace_s* manager, avatar::avatarInst_s* target, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t type, uint32_t flag);
scenePinataFoodSource_s* scenePinataFoodSourceInsertBlankX(scenePinataFoodSourceWorkspace_s* manager, int32_t type);  // a cleared source of the type's list
void scenePinataFoodSource_meRemove(scenePinataFoodSource_s* source);  // out of the partition and back to its list
int32_t meTryRemove(scenePinataFoodSource_s* source);                  // removed when neither valid nor referenced
int32_t scenePinataFoodSourceGetValid(scenePinataFoodSource_s* source);
void scenePinataFoodSource_meGetMouth(avatar::avatarInst_s* avatar, ml::mlVec* pos);  // the avatar's mouth locator
void scenePinataFoodSourceStartEating(scenePinataFoodSource_s* source, avatar::avatarInst_s* avatar);
void scenePinataFoodSourceSetEaten(scenePinataFoodSource_s* source, avatar::avatarInst_s* avatar);
void scenePinataFoodSourceRemove(scenePinataFoodSource_s* source);
int32_t scenePinataFoodSourceCloseRef(scenePinataFoodSource_s* source);  // one reference dropped
int32_t scenePinataFoodSourceWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataFoodSourceWorkspace_s* workspace);
int32_t scenePinataFoodSource_Serialise(serialise::serialiseStream_s* stream, scenePinataFoodSource_s* source);

// scene_pinata_foodsource.cpp: the fields other modules read inline, unmarked (native only).
uint32_t scenePinataFoodSourceSize();                                                              // the page lists' block size
app::appScene_s* scenePinataFoodSourceWorkspaceGetScene(const scenePinataFoodSourceWorkspace_s* manager);  // +0x00
scenePinataFoodSourceWorkspace_s* scenePinataFoodSourceGetManager(const scenePinataFoodSource_s* source);  // +0x00
Ptr<avatar::avatarInst_s>* scenePinataFoodSourceGetOwner(scenePinataFoodSource_s* source);         // +0x04
Ptr<avatar::avatarInst_s>* scenePinataFoodSourceGetAvatar(scenePinataFoodSource_s* source);        // +0x08
uint32_t* scenePinataFoodSourceGetFlags(scenePinataFoodSource_s* source);                          // +0x10
scenePartitionInst_s* scenePinataFoodSourceGetPartition(scenePinataFoodSource_s* source);          // +0x18
ml::mlIntVec_s* scenePinataFoodSourceGetOccupancyA(scenePinataFoodSource_s* source);               // +0x3C, occupiedMin
ml::mlIntVec_s* scenePinataFoodSourceGetOccupancyB(scenePinataFoodSource_s* source);               // +0x48, occupiedMax

// scene_pinata_foodsource/scene_pinata_foodsource_netsync.cpp
void scenePinataFoodSourceNetSyncCompressTo(uint8_t* buffer, uint32_t* offset, uint32_t first, uint32_t second);

// scene_pinata_foodsource/scene_pinata_foodsource_search.cpp: the partition filters, and the closest source searches.
int32_t meCustomCallback(scenePartitionInst_s* entry, void* data);
int32_t meCheckTypeCallback(scenePartitionInst_s* entry, void* data);
scenePinataFoodSource_s* scenePinataFoodSourceSearchFindClosestCustom(avatar::avatarInst_s* avatar, const ml::mlVec* pos, float* distanceOut, float radius, const requirements::reqAnimal_Structure_s* requirements, uint32_t requirementsData, int32_t type, avatar::avatarInst_s* attachedTo, uint32_t unused, scenePinataFoodSourceSearchFunc callback, void* callbackData);
scenePinataFoodSource_s* scenePinataFoodSourceSearchFindClosestSimpleByType(app::appScene_s* scene, const ml::mlVec* pos, float* distanceOut, uint32_t unused3, uint32_t unused4, int32_t exclusive, int32_t rejectAnswer);

// scene_pinata_search.cpp: the tests the searches are given, meFindClose and the searches on it.
int32_t scenePinataSearchIsFree(void* context, avatar::avatarInst_s* avatar);
int32_t scenePinataSearchExcludeListCallback(void* context, avatar::avatarInst_s* candidateAvatar);
int32_t meMatchPinataTag(const void* context, int32_t candidateTag);
int32_t meMatchPinataClass(const void* context, int32_t candidateTag);
int32_t meMatchPinataClassType(const void* context, int32_t candidateTag);
int32_t meMatchPinataState(void* context, avatar::avatarInst_s* avatar);
int32_t meFindCloseAvatarIteratorCallback(scenePartitionInst_s* partitionInstance, void* context);
int32_t meFindCloseAvatarIterator(avatar::avatarInst_s* avatar, scenePinataSearchClose_s* context);
avatar::avatarInst_s* meFindClose(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t typeOne, scenePinataSearchMatchFunc match, const void* matchValue, const scenePinataSearchFlags_s* flags, uint32_t unused, float radius, float* distance, uint32_t closest, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list);
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTag(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, uint32_t unused2, float radius);
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTagCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, float radius, void* extraValue);
avatar::avatarInst_s* scenePinataSearchFindClosestInClassCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tagClass, uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, float radius, void* extraValue);
int32_t _scenePinataSearchFindAllInRangeCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, int32_t tagClass, uint32_t classType, uint32_t unused, float* distance, float radius, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list, uint32_t keepList);
int32_t _scenePinataSearchFindAllInClassWithPinataStatusFlags(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t unused3, int32_t tagClass, uint32_t unused5, uint32_t unused6, const scenePinataSearchFlags_s* flags, float radius, int32_t size, int32_t residency, uint32_t unused10, ds::dsList2_s* list);

// scene_pinata_search/scene_pinata_search_actor.cpp
avatar::avatarInst_s* sceneSearchPinataActorFindBestValueWhoCanFight(app::appScene_s* scene, avatar::avatarInst_s* actor, const ml::mlVec* pos, int32_t tagClass, uint32_t unused4, uint32_t unused5, const scenePinataSearchFlags_s* flags);
int32_t meIsCanFightCallback(void* context, avatar::avatarInst_s* candidate);  // context: the searching avatar

// scene_pinata_search/scene_pinata_search_flags.cpp
uint32_t scenePinataSearchFlagsGetPathState(void* context, avatar::avatarInst_s* avatar);
int32_t meCanBeSelected(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player);
int32_t meCanBeSold(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player);
uint32_t scenePinataSearchFlagsTestAvatarAgainst(avatar::avatarInst_s* avatar, const scenePinataSearchFlags_s* search, uint32_t a, player::playerInst_s* player);

// scene_pinata_search/scene_pinata_search_group.cpp
int32_t meIsFightAbilityWithinRange(void* context, avatar::avatarInst_s* avatar);   // context: a scenePinataSearchRange_s
int32_t meIsInsideLogicalSizeRange(void* context, avatar::avatarInst_s* avatar);    // context: a scenePinataSearchRange_s
int32_t scenePinataSearchGroupFindActorsInRangeWithRelativeLogicalSize(app::appScene_s* scene, avatar::avatarInst_s* avatar, uint32_t unused2, uint32_t unused3, uint32_t unused4, uint32_t unused5, int32_t smaller, int32_t larger, float radius, uint32_t unused8, ds::dsList2_s* list);
int32_t scenePinataSearchGroupFindActorsInRangeWithFightAbilityBetween(app::appScene_s* scene, uint32_t unused1, const ml::mlVec* pos, uint32_t unused3, float* distance, uint32_t unused5, uint32_t unused6, int32_t most, float radius, ds::dsList2_s* list);
int32_t scenePinataSearchGroupFindAnimalsInRange(app::appScene_s* scene, uint32_t unused1, uint32_t unused2, uint32_t unused3, uint32_t unused4, uint32_t unused5, ds::dsList2_s* list);
int32_t scenePinataSearchGroupFindAllGroundAnimals(ds::dsList2_s* list);

// scene_pinata_search/scene_pinata_search_item.cpp
int32_t scenePinataSearchItemTestCandidate(scenePartitionInst_s* candidate, void* context);  // context: the obstruction
uint32_t scenePinataSearch_meIsObstructionBreakableByActor(void* context, avatar::avatarInst_s* avatar);  // context: the actor's slot
int32_t meCanRuffianTargetCallback(void* context, avatar::avatarInst_s* avatar);
int32_t meCanRuffianAttackCallback(void* context, avatar::avatarInst_s* avatar);  // context: the ruffian
void scenePinataSearchItemFindAnyRuffianTarget(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t unused3, uint32_t unused4, avatar::avatarInst_s** target, avatar::avatarInst_s** produce, uint32_t unused7, float radius);
avatar::avatarInst_s* scenePinataSearchItemFindMostValuableRuffianTarget(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t unused3, uint32_t unused4, float* distance);

}  // namespace detip::native::scene
