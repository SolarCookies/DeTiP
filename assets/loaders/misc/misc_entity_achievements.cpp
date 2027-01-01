// The misc loader's kinds of the accessory achievements (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements_records.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;
namespace scenecontrol = entity::scenecontrol;

bool AchievementsTable(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  scenecontrol::entitySceneControlPinataAccessoryAchievementTable_s table;
  table.achievements.resize(fields.Count("achievements"));
  for (uint32_t i = 0; i < table.achievements.size(); ++i) {
    scenecontrol::entitySceneControlPinataAccessoryAchievement_s& achievement = table.achievements[i];
    fields.Read(Fields::Item("achievements", i, "requirements"), achievement.requirements);
    fields.Read(Fields::Item("achievements", i, "sound"), achievement.sound);
    fields.Read(Fields::Item("achievements", i, "bonus"), achievement.bonus);
  }
  if (table.achievements.size() < scenecontrol::kAccessoryAchievements) {
    fields.Refuse(std::format("it has {} achievements, the game reads {}", table.achievements.size(), scenecontrol::kAccessoryAchievements));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.achievements);
  return fields.Give(std::move(table), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"achievements table", AchievementsTable},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityAchievements() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
