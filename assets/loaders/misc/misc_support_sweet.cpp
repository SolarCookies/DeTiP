// The misc loader's kinds of the meter speeds, the wishing well and the romance mazes (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_sweet_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool MeterSpeeds(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataHappyMeterSpeedTable_s table;
  table.entries.resize(fields.Count("entries"));
  for (uint32_t i = 0; i < table.entries.size(); ++i) {
    fields.Read(Fields::Item("entries", i, "valid"), table.entries[i].valid);
    fields.Read(Fields::Item("entries", i, "speed"), table.entries[i].speed);
    fields.Read(Fields::Item("entries", i, "value"), table.entries[i].value);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.entries);
  return fields.Give(std::move(table), bytes, out, problem);
}

bool WishingWell(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataWishingWellParams_s params{};
  for (uint32_t i = 0; i < support::kWishingWellTables; ++i) {
    fields.Read(Fields::Item("tables", i, "money"), params.tables[i].money);
    fields.Read(Fields::Item("tables", i, "pattern"), params.tables[i].pattern);
  }
  for (uint32_t i = 0; i < support::kWishingWellRows; ++i) {
    fields.Read(Fields::Item("rows", i, "lowest"), params.rows[i].lowest);
    fields.Read(Fields::Item("rows", i, "highest"), params.rows[i].highest);
    fields.Read(Fields::Item("rows", i, "weights"), params.rows[i].weights);
  }
  fields.Read("leastItems", params.leastItems);
  fields.Read("mostItems", params.mostItems);
  fields.Read("speechDelayMin", params.speechDelayMin);
  fields.Read("speechDelayMax", params.speechDelayMax);
  fields.Read("bonusCue", params.bonusCue);
  for (uint32_t i = 0; i < support::kWishingWellOutputReactions; ++i) {
    fields.Read(Fields::Item("outputReactions", i, "cue"), params.outputReactionCues[i]);
  }
  for (uint32_t i = 0; i < support::kWishingWellRandomPhrases; ++i) {
    fields.Read(Fields::Item("randomPhrases", i, "cue"), params.randomPhraseCues[i]);
  }
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool RomanceMaze(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataMateMiniGameLayout_s layout{};
  support::supportPinataMateMiniGameLevel_s& level = layout.level;
  for (uint32_t i = 0; i < 5; ++i) {
    fields.Read(Fields::Item("starts", i, "x"), level.starts[i].x);
    fields.Read(Fields::Item("starts", i, "z"), level.starts[i].z);
    fields.Read(Fields::Item("starts", i, "yaw"), level.starts[i].yaw);
  }
  fields.Read("mateX", level.mateX);
  fields.Read("mateZ", level.mateZ);
  fields.Read("pointX", level.pointX);
  fields.Read("pointY", level.pointY);
  fields.Read("scale", level.scale);
  fields.Read("pickupReach", level.pickupReach);
  fields.Read("chaseReach", level.chaseReach);
  fields.Read("mateReach", level.mateReach);
  fields.Read("totalTime", level.totalTime);
  fields.Read("minimumTime", level.minimumTime);
  fields.Read("baseLevel", level.baseLevel);
  fields.Read("timePerLevel", level.timePerLevel);
  fields.Read("heartLevels", level.heartLevels);
  fields.Read("hurryTime", level.hurryTime);
  fields.Read("nearMate", level.nearMate);
  fields.Read("noCharge", level.noCharge);
  fields.Read("canTurn", level.canTurn);
  fields.Read("animSpeed", level.animSpeed);
  fields.Read("objectCount", level.objectCount);
  fields.Read("brushCount", level.brushCount);
  fields.Read("hasSurface", level.hasSurface);
  fields.Read("levelOffset", level.levelOffset);
  fields.Read("levelValues", level.levelValues);
  fields.Read("fastTime", level.fastTime);
  fields.Read("optionalBase", level.optionalBase);
  fields.Read("optionalTotal", level.optionalTotal);
  fields.Read("optionalPerLevel", level.optionalPerLevel);
  fields.Read("maxSpeed", level.maxSpeed);
  fields.Read("requiredLevel", level.requiredLevel);
  layout.objects.resize(fields.Count("objects"));
  for (uint32_t i = 0; i < layout.objects.size(); ++i) {
    support::supportPinataMateMiniGameObject_s& object = layout.objects[i];
    fields.Read(Fields::Item("objects", i, "flags"), object.unit.flags);
    fields.Read(Fields::Item("objects", i, "homeX"), object.unit.homeX);
    fields.Read(Fields::Item("objects", i, "homeZ"), object.unit.homeZ);
    fields.Read(Fields::Item("objects", i, "speed"), object.unit.speed);
    const std::string circles = std::format("objects[{}].circles", i);
    object.circles.resize(fields.Count(circles));
    object.unit.circleCount = static_cast<int32_t>(object.circles.size());
    for (uint32_t c = 0; c < object.circles.size(); ++c) {
      support::supportPinataMateMiniGameCircle_s& circle = object.circles[c];
      fields.Read(Fields::Item(circles, c, "setsSpeed"), circle.setsSpeed);
      fields.Read(Fields::Item(circles, c, "speed"), circle.speed);
      fields.Read(Fields::Item(circles, c, "centreX"), circle.centreX);
      fields.Read(Fields::Item(circles, c, "centreZ"), circle.centreZ);
      fields.Read(Fields::Item(circles, c, "kind"), circle.kind);
    }
  }
  if (layout.objects.size() != static_cast<size_t>(level.objectCount)) {
    fields.Refuse(std::format("it has {} objects, its objectCount says {}", layout.objects.size(), level.objectCount));
  }
  if (level.hasSurface != 0) {
    fields.Bytes("surface", layout.surface);
  } else if (level.brushCount > 0) {
    fields.Refuse("it has dig brushes and no surface");
  }
  size_t bytes = sizeof(layout) + layout.surface.size();
  for (const support::supportPinataMateMiniGameObject_s& object : layout.objects) {
    bytes += sizeof(object) + object.circles.size() * sizeof(support::supportPinataMateMiniGameCircle_s);
  }
  return fields.Give(std::move(layout), static_cast<uint32_t>(bytes), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"meter speeds", MeterSpeeds},
    {"wishing well", WishingWell},
    {"romance maze", RomanceMaze},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportSweet() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
