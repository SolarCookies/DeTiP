#pragma once

// entity_scenecontrol_pinata_achievements, native: the pinata achievements scene controller's instance (1512 bytes on
// the guest) and parameters (856 bytes), its workspace (4 bytes, entitySceneControlPinataAchievementsWorkspace_s in the
// beta) and the achievement records it copies from its table asset.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements_records.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement (game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::entity::scenecontrol {

// The Live achievements the controller watches, and the bytes of an aid string of its params.
inline constexpr uint32_t kAchievementCount = 50;
inline constexpr uint32_t kAchievementNameSize = 128;
inline constexpr uint32_t kAchievementTextureLists = 4;

// entitySceneControlPinataAchievementsMode_e.
inline constexpr uint32_t kAchievementsModeIdle = 0;
inline constexpr uint32_t kAchievementsModeSetup = 1;        // the first save's file check runs
inline constexpr uint32_t kAchievementsModeCheckFirst = 2;   // the second save's file check runs
inline constexpr uint32_t kAchievementsModeCheckSecond = 3;  // waiting before awarding
inline constexpr uint32_t kAchievementsModeAward = 4;        // awarding the achievements earned
inline constexpr uint32_t kAchievementsModeDone = 5;         // the save is not this user's: nothing to award

// The achievements (208 bytes, saved as the "achievements" sub structure): the requirement asset of each of the 50
// (its runtime), the wait before awarding and the next one to check.
struct entitySceneControlPinataAchievementsList_s {
  Ptr<const requirements::reqAnimal_Structure_s> runtime[kAchievementCount];
  float wait;
  uint32_t currentCheckCount;
};

// entitySceneControlPinataAchievementsInst_s.
struct entitySceneControlPinataAchievementsInst_s {
  scene::sceneControlObjInst_s base;
  uint8_t unknown_A0[0x134 - 0xA0];
  uint32_t mode;                                                         // +0x134 entitySceneControlPinataAchievementsMode_e
  platform::XOverlapped_s overlapped;                                    // +0x138
  uint32_t result;                                                       // +0x154 the overlapped call's result
  platform::ContentData_s content;                                       // +0x158 the save checked
  uint32_t isCreator;                                                    // +0x28C the save was made by this user
  entitySceneControlPinataAchievementsList_s achievements;               // +0x290
  char textureList[kAchievementTextureLists][kAchievementNameSize];      // +0x360 aid strings of the requirement lists
  uint32_t achievementsCount;                                            // +0x560
  char achievementsTable[kAchievementNameSize];                          // +0x564 aid string of the achievements table
  uint8_t unknown_5E4[4];
};

// entitySceneControlPinataAchievementsParams_s.
struct entitySceneControlPinataAchievementsParams_s {
  scene::sceneControlObjParams_s base;
  char textureList[kAchievementTextureLists][kAchievementNameSize];  // +0xD0
  uint32_t achievementsCount;                                        // +0x2D0
  char achievementsTable[kAchievementNameSize];                      // +0x2D4
  uint8_t unknown_354[4];
};

// entitySceneControlPinataAchievementsWorkspace_s: the slot controller.
struct entitySceneControlPinataAchievementsWorkspace_s {
  Ptr<scene::sceneControlObjInst_s> slotController;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataAchievementsList_s) == 208);
static_assert(sizeof(entitySceneControlPinataAchievementsInst_s) == 1512 && offsetof(entitySceneControlPinataAchievementsInst_s, mode) == 0x134 && offsetof(entitySceneControlPinataAchievementsInst_s, content) == 0x158);
static_assert(offsetof(entitySceneControlPinataAchievementsInst_s, isCreator) == 0x28C && offsetof(entitySceneControlPinataAchievementsInst_s, achievements) == 0x290 && offsetof(entitySceneControlPinataAchievementsInst_s, achievementsTable) == 0x564);
static_assert(sizeof(entitySceneControlPinataAchievementsParams_s) == 856 && offsetof(entitySceneControlPinataAchievementsParams_s, achievementsTable) == 0x2D4);
static_assert(sizeof(entitySceneControlPinataAccessoryAchievement_s) == 20);
#endif

}  // namespace detip::native::entity::scenecontrol
