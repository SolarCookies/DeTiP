#include "game/modding/things/thing_class.h"

#include <algorithm>
#include <array>
#include <format>

#include "assets/asset_made.h"
#include "game/modding/things/thing_names.h"
#include "game/stats/stats_members.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding::things {

namespace {

constexpr std::string_view kActorKind = "actor_";
constexpr std::string_view kCommonMember = "common";

// The values of a body every record has, from its common part.
constexpr std::array<std::string_view, 8> kCommonBody = {
    "name",
    "assetModel",
    "assetFilters.animFilter",
    "assetFilters.animEventsFilter",
    "assetFilters.defaultModel",
    "useOwnModel",
    "drawnScale",
    "aStarVolumeMask",
};

// Those of every avatar that is no actor, from its common part: how it is in the way of others, and what is seen and heard
// when it breaks, which is made for one model. An actor's are its pinata's own.
constexpr std::array<std::string_view, 6> kAvatarBody = {
    "callout",
    "hasPathObjectButNoAStarOccupancy",
    "hasAStarOccupancy",
    "aStarOccupancyModel",
    "canConstrainAStarFreeSpace",
    "aStarRepresentation",
};

// Those of one kind of record alone, by their whole paths.
struct OwnBody {
  std::string_view kind;
  std::string_view path;
};
constexpr std::array kOwnBody = {
    OwnBody{"actor_animal", "actorCommon.assetFilters.turningCircleFilter"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.sleepFxEmitter"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.entryPoint"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.projectileStatsAid"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.mateHouseScriptAid"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.mateHouseMarkerAid"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.viewHouseScriptAid"},
    OwnBody{"actor_animal", "actorCommon.assetFilters.viewHouseMarkerAid"},
    OwnBody{"actor_animal", "actorCommon.movement"},
    OwnBody{"actor_animal", "actorCommon.attributes.logicalSize"},
    OwnBody{"actor_animal", "actorCommon.attributes.fightData"},
    OwnBody{"actor_animal", "actorCommon.attributes.walkIntoHomeSize"},
    OwnBody{"actor_animal", "actorCommon.attributes.walkIntoHomeScale"},
    OwnBody{"actor_animal", "actorCommon.attributes.requiredFreeNodes"},
    OwnBody{"actor_animal", "actorCommon.attributes.bodyWidthScale"},
    OwnBody{"actor_animal", "actorCommon.attributes._bodyRadius"},
    OwnBody{"actor_animal", "actorCommon.fxScale"},
    OwnBody{"actor_animal", "actorCommon.floatIconHeight"},
    OwnBody{"actor_animal", "actorCommon.hitTriangle"},
    OwnBody{"actor_animal", "actorCommon.waterLevel"},
    OwnBody{"actor_animal", "model"},
    OwnBody{"actor_animal", "firstSightingId"},
    OwnBody{"actor_animal", "mateAid"},
    OwnBody{"actor_animal", "bedroomPropsAid"},
    OwnBody{"actor_animal", "racerScale"},
    OwnBody{"actor_animal", "standScale"},
    OwnBody{"actor_animal", "perchable"},
    OwnBody{"avatar_home", "soilSkirtRadius"},
    OwnBody{"avatar_home", "viewInteriorAid"},
    OwnBody{"avatar_home", "interiorAudioCue"},
    OwnBody{"avatar_home", "locatorEmitterAid"},
    OwnBody{"avatar_zztoy", "kind"},
    OwnBody{"avatar_zztoy", "hasActions"},
    OwnBody{"avatar_zztoy", "canBeSquashed"},
    OwnBody{"avatar_zztoy", "snapsToSurface"},
    OwnBody{"avatar_zztoy", "maxUserSize"},
    OwnBody{"avatar_zztoy", "squashSize"},
    OwnBody{"avatar_zztoy", "engineCue"},
};

// What a sweet does to who eats it.
constexpr std::string_view kSweetKind = "avatar_sweet";
constexpr std::array<std::string_view, 16> kSweetEffects = {"dizzy", "sick", "poison", "angry", "scared", "cheered", "whacked", "becomeResident", "becomeNonResident", "growUp", "becomeYoung", "explode", "sleep", "eat", "makeExit", "priceIncrease"};

// The scales beside the one every record has.
constexpr std::array kOwnScales = {OwnBody{"actor_animal", "racerScale"}, OwnBody{"actor_animal", "standScale"}};

// Where a record keeps its common part: the bases before it, each with a dot. Empty for a record that starts with it, and for
// one without.
std::string SharedPath(const stats::StatsPart& part) {
  for (const stats::StatsBase& base : part.bases) {
    if (base.member == kCommonMember) {
      return {};
    }
    return std::format("{}.{}", base.member, SharedPath(*base.part));
  }
  return {};
}

ThingClass Described(int32_t tagClass) {
  const std::string name = support::supportPinataTagClassName(tagClass);
  const std::string lowered = Lowered(name);
  ThingClass described{.tagClass = tagClass, .word = tagClass == kClassAnimal ? "pinata" : std::string(WithoutPrefix(lowered, "zz"))};
  described.kind = std::format("{}_{}", Lowered(support::supportPinataTagClassifyGetClassObjType(tagClass)), lowered);
  described.tagPrefix = name + "_";
  described.textPrefix = lowered + "__";
  if (const stats::StatsKind* const kind = stats::FindStatsKind(described.kind)) {
    described.part = kind->part;
    described.shared = SharedPath(*kind->part);
  }
  for (const std::string_view path : kCommonBody) {
    described.body.push_back(described.Common(path));
  }
  if (!described.kind.starts_with(kActorKind)) {
    for (const std::string_view path : kAvatarBody) {
      described.body.push_back(described.Common(path));
    }
  }
  described.body.push_back(described.shared + "avatarViewerOverrides");
  described.scales.push_back(described.Common("drawnScale"));
  for (const OwnBody& own : kOwnBody) {
    if (own.kind == described.kind) {
      described.body.emplace_back(own.path);
    }
  }
  if (described.kind == kSweetKind) {
    for (const std::string_view effect : kSweetEffects) {
      described.effects.push_back(std::format("{}.effectValue", effect));
    }
  }
  for (const OwnBody& own : kOwnScales) {
    if (own.kind == described.kind) {
      described.scales.emplace_back(own.path);
    }
  }
  return described;
}

const std::vector<ThingClass>& Classes() {
  static const std::vector<ThingClass> classes = [] {
    std::vector<ThingClass> all;
    for (int32_t tagClass = 0; tagClass < kClassCount; ++tagClass) {
      all.push_back(Described(tagClass));
    }
    return all;
  }();
  return classes;
}

}  // namespace

std::string ThingClass::Common(std::string_view path) const {
  return std::format("{}{}.{}", shared, kCommonMember, path);
}

std::string ThingClass::Asset(std::string_view type, std::string_view id) const {
  return std::format("aid_{}_{}_{}", type, kind, id);
}

std::string ThingClass::StatsAsset(std::string_view id) const {
  return Asset("statspinata_pinata", id);
}

std::string ThingClass::TextsAsset(std::string_view id) const {
  return Asset("loctext_pinata_text", id);
}

const ThingClass& ClassOf(int32_t tagClass) {
  return Classes()[static_cast<size_t>(tagClass)];
}

const ThingClass* ClassOfKind(std::string_view kind) {
  const auto found = std::ranges::find(Classes(), kind, &ThingClass::kind);
  return found != Classes().end() && found->part != nullptr ? &*found : nullptr;
}

const ThingClass* ClassOfTagName(std::string_view tag) {
  const auto found = std::ranges::find_if(Classes(), [tag](const ThingClass& each) { return tag.starts_with(each.tagPrefix); });
  return found != Classes().end() ? &*found : nullptr;
}

// Not from the registry, which the first question freezes: a mod's files are looked at before.
std::vector<int32_t> GameTagsOf(int32_t tagClass) {
  std::vector<int32_t> tags;
  for (int32_t tag = support::supportPinataTagClassFirstTag(tagClass) + 1; tag < support::supportPinataTagClassLastTag(tagClass); ++tag) {
    tags.push_back(tag);
  }
  return tags;
}

std::string AssetIdOf(int32_t tag) {
  if (tag >= tags::kFirstModTag) {
    return tags::Token(tag);
  }
  return std::to_string(tag - support::supportPinataTagClassFirstTag(support::supportPinataTagClassify(tag)));
}

std::string StatsAssetOf(int32_t tag) {
  return ClassOf(support::supportPinataTagClassify(tag)).StatsAsset(AssetIdOf(tag));
}

std::string TextsAssetOf(int32_t tag) {
  return ClassOf(support::supportPinataTagClassify(tag)).TextsAsset(AssetIdOf(tag));
}

bool HasRecord(int32_t tag) {
  return assets::HasAsset(StatsAssetOf(tag));
}

}  // namespace detip::native::modding::things
