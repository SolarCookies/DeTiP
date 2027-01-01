#pragma once

// award, native: the functions of the award module that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined. The category workspace and the id generator's workspace are arena
// objects built on first use.
//
// Not native, and why:
// - meLiveSystemsTickCallback and meLiveSystemsCallLastSlot (award_category.cpp) run the Xbox Live systems' passes and
//   their callbacks.

#include <cstdint>

#include "game/award/award_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::award {

// The structure types the award serialisers save their sub structures under.
inline constexpr uint32_t kAwardCategoryIdTypeId = 9014;
inline constexpr uint32_t kAwardIdTypeId = 9016;
inline constexpr uint32_t kLinkedListNodeTypeId = 1003;  // dsLinkedListNode_s

// award_category.cpp
awardCategoryWorkspace_s* awardCategoryGetWorkspace();
void meSceneLoadCallback(app::appScene_s* scene);
void meSceneKillCallback(const char* sceneName);
const awardCategory_Insert_Structure_s* awardCategoryGetRosetteTexture(const char* catId);
int32_t awardCategoryWorkspace_Serialise(serialise::serialiseStream_s* stream, awardCategoryWorkspace_s* workspace);
int32_t awardCategoryId_Serialise(serialise::serialiseStream_s* stream, awardCategoryId_s* catId);

// award_id.cpp
void awardIdSetFromReqAid(awardId_s* id, const char* reqAid);
void awardIdCopy(awardId_s* dst, const awardId_s* src);
void awardIdStripValueDivisionFromReqsAid(char* out, const char* reqsAid);
int32_t awardId_Serialise(serialise::serialiseStream_s* stream, awardId_s* id);

// award_id/award_id_generator.cpp
awardIdGeneratorWorkspace_s* awardIdGeneratorGetWorkspace();
void meSetNewCategory();
int32_t awardIdGeneratorGetNext(awardId_s* id);

// award_inst.cpp
awardInst_s* awardInstAlloc(const awardId_s* id);
int32_t awardInst_Serialise(serialise::serialiseStream_s* stream, awardInst_s* award);

// award_manager.cpp
void awardManagerReset(awardManager_s* awMan);
void meRemoveAward(awardManager_s* awMan, awardInst_s* awInst);
void meTestAward(awardManager_s* awMan, player::playerInst_s* player, awardInst_s* awInst);
int32_t awardManager_Serialise(serialise::serialiseStream_s* stream, awardManager_s* awMan);

}  // namespace detip::native::award
