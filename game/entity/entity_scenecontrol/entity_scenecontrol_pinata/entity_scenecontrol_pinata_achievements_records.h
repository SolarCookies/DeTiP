#pragma once

// entity_scenecontrol_pinata_achievements_records, native: the accessory achievements' table record
// (docs/native_install.md 10.4, Misc as native records), apart from entity_scenecontrol_pinata_achievements_types.h so
// the misc loader can fill it without the scene controller's other headers.

#include <cstdint>
#include <vector>

namespace detip::native::entity::scenecontrol {

// An accessory achievement of the table asset (the json's achievements[i], 20 bytes on the console): up to three
// accessory tags (1 for none) and the two words it gives.
inline constexpr uint32_t kAccessoryAchievements = 15;
struct entitySceneControlPinataAccessoryAchievement_s {
  int32_t requirements[3];
  uint32_t sound;
  int32_t bonus;
};

// entitySceneControlPinataAccessoryAchievementTable_s: the accessory achievements' table asset
// (aid_misc_pinata_achievements_costumes), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records): kAccessoryAchievements achievements.
struct entitySceneControlPinataAccessoryAchievementTable_s {
  std::vector<entitySceneControlPinataAccessoryAchievement_s> achievements;
};

}  // namespace detip::native::entity::scenecontrol
