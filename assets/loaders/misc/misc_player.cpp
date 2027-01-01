// The misc loader's kinds of the player's tables (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/player/player_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool PlayerParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  player::playerParams_s params;
  fields.Read("levelTitles", params.levelTitles);
  fields.Read("levelPoints", params.levelPoints);
  fields.Read("awardPoints", params.awardPoints);
  fields.Read("experienceBar", params.experienceBar);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool PlayerLevelPoints(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  player::playerLevelTable_s table;
  table.levels.resize(fields.Count("levels"));
  for (uint32_t i = 0; i < table.levels.size(); ++i) {
    fields.Read(Fields::Item("levels", i, "points"), table.levels[i].points);
    fields.Read(Fields::Item("levels", i, "category"), table.levels[i].category);
  }
  if (table.levels.size() <= static_cast<size_t>(player::kPlayerTableLevels)) {
    fields.Refuse(std::format("it has {} levels, the game reads {}", table.levels.size(), player::kPlayerTableLevels + 1));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.levels);
  return fields.Give(std::move(table), bytes, out, problem);
}

bool PlayerAwardPoints(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  player::playerAwardPoints_s points{};
  fields.Read("byKind", points.byKind);
  fields.Read("hour", points.hour);
  fields.Read("day", points.day);
  return fields.Give(std::move(points), sizeof(points), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"player params", PlayerParams},
    {"player level points", PlayerLevelPoints},
    {"player award points", PlayerAwardPoints},
};

}  // namespace

std::span<const MiscKind> MiscKindsPlayer() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
