#pragma once

// entity_scenecontrol_pinata_achievements, native: the pinata achievements scene controller's functions (each marked
// with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataAchievementsClassFuncGet();
int32_t entitySceneControlPinataAchievementsFindEarned(avatar::avatarInst_s* actor, uint32_t* sound, int32_t* bonus, uint32_t* index);
int32_t entitySceneControlPinataAchievementsWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAchievementsWorkspace_s* workspace);
int32_t entitySceneControlPinataAchievementsInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAchievementsInst_s* inst);

// The accessory achievements the controller copies from its table asset (the guest's 15 records at 0x83A58840), made
// cleared on first use (native only, unmarked).
entitySceneControlPinataAccessoryAchievement_s* entitySceneControlPinataAchievementsGetTable();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataAchievementsInstall();

}  // namespace detip::native::entity::scenecontrol
