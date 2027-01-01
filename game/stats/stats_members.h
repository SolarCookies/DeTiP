#pragma once

// stats, native: every member of the stats records (stats_types.h) a statspinata asset's json gives, by record, for the
// statspinata loader to fill a record by member name and for its check to compare each member with the console's
// asset (docs/native_install.md 10.4, Statspinata).
//
// A record's part lists its own members (path, scalar, count, where it is in the record, where the console's asset
// holds it) and its bases (the member holding a base record and that base's part). The json nests as the record does:
// a member's path is its place in the json object of its record, a base's member names the object its part reads.
//
//   {"asset": "aid_statspinata_pinata_actor_animal_1", "aid": "...", "kind": "actor_animal",
//    "record": {"actorCommon": {"common": {"ownTag": 0, "name": "ant", ...}, "movement": {...}, ...},
//               "mateData": {"eggTag": 311, ...}, "evolve": {...}, ...},
//    "unnamed": {"+0x2c4": "00000000...", ...}}
//
// A member of count N is a json array of N; a char member is text of at most its count; an aid is the name of an asset
// of the install (or 16 hex digits for an aid none has, empty for none). Written by tools/detip/stats_records with the records.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/stats/stats_types.h"

namespace detip::native::stats {

enum class StatsScalar_e : uint8_t { kF32, kI32, kU32, kI16, kU16, kI8, kU8, kChar, kAid };

// One member of a record's own: where its value is in the json, the record and the console's asset.
struct StatsMember {
  std::string_view path;  // in the json object of its record ("attributes.wait.minTime")
  StatsScalar_e scalar;
  uint32_t count;   // values (characters for kChar)
  size_t offset;    // in the record
  uint32_t guest;   // in the console's asset (the whole asset's offset, as stage 1 reads it)
  bool unnamed = false;  // a number the converter leaves in the json's unnamed runs, where the loader finds it
};

struct StatsPart;

// A base record a record starts with or holds: the member and the base's part.
struct StatsBase {
  std::string_view member;
  const StatsPart* part;
  size_t offset;
};

struct StatsPart {
  std::string_view record;
  size_t size;  // sizeof the record
  std::span<const StatsMember> members;
  std::span<const StatsBase> bases;
};

// clang-format off
// The kinds of statspinata asset, by the name the converter gives them ("aid_statspinata_pinata_<kind>_<n>"), and the
// record each is read into.
struct StatsKind {
  std::string_view name;
  const StatsPart* part;
};

// ---- generated: begin ----
// statsCommon_s
inline constexpr StatsMember kStatsCommonMembers[] = {
    {"ownTag", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, ownTag), 0},
    {"name", StatsScalar_e::kChar, 32, offsetof(statsCommon_s, name), 4},
    {"assetModel", StatsScalar_e::kChar, 32, offsetof(statsCommon_s, assetModel), 36},
    {"assetFilters.animFilter", StatsScalar_e::kChar, 128, offsetof(statsCommon_s, assetFilters.animFilter), 72},
    {"assetFilters.animEventsFilter", StatsScalar_e::kChar, 128, offsetof(statsCommon_s, assetFilters.animEventsFilter), 200},
    {"assetFilters.requirementsFilter", StatsScalar_e::kChar, 128, offsetof(statsCommon_s, assetFilters.requirementsFilter), 328},
    {"assetFilters.defaultModel", StatsScalar_e::kChar, 128, offsetof(statsCommon_s, assetFilters.defaultModel), 456},
    {"icon", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, icon), 584},
    {"callout", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, callout), 592},
    {"actionAbilities", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, actionAbilities), 600},
    {"actionInterface", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, actionInterface), 608},
    {"expression", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, expression), 616},
    {"useOwnModel", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, useOwnModel), 624},
    {"canBeAttackedByRuffian", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, canBeAttackedByRuffian), 628},
    {"pricing.price", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, pricing.price), 632},
    {"pricing.booty", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, pricing.booty), 636},
    {"pricing.buyRate", StatsScalar_e::kF32, 1, offsetof(statsCommon_s, pricing.buyRate), 640},
    {"inheritParentModelScale", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, inheritParentModelScale), 648},
    {"drawnScale", StatsScalar_e::kF32, 1, offsetof(statsCommon_s, drawnScale), 652},
    {"reactionAid", StatsScalar_e::kAid, 1, offsetof(statsCommon_s, reactionAid), 656},
    {"numberSweets", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, numberSweets), 664},
    {"gameLevel", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, gameLevel), 668},
    {"objectStrength", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, objectStrength), 672},
    {"noveltyTime", StatsScalar_e::kF32, 1, offsetof(statsCommon_s, noveltyTime), 676},
    {"hasPathObjectButNoAStarOccupancy", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, hasPathObjectButNoAStarOccupancy), 680},
    {"hasAStarOccupancy", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, hasAStarOccupancy), 684},
    {"aStarOccupancyModel", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, aStarOccupancyModel), 688},
    {"aStarVolumeMask", StatsScalar_e::kU32, 1, offsetof(statsCommon_s, aStarVolumeMask), 692},
    {"canConstrainAStarFreeSpace", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, canConstrainAStarFreeSpace), 696},
    {"aStarRepresentation", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, aStarRepresentation), 700},
    {"food", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, food), 704},
    {"trading", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, trading), 708},
    {"hasTrigger", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, hasTrigger), 712},
    {"triggerRange", StatsScalar_e::kF32, 1, offsetof(statsCommon_s, triggerRange), 716},
    {"activateTriggers", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, activateTriggers), 720},
    {"activateTriggerRange", StatsScalar_e::kF32, 1, offsetof(statsCommon_s, activateTriggerRange), 724},
    {"effectsAStarWhenPickedUp", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, effectsAStarWhenPickedUp), 728},
    {"excludeFromJournal", StatsScalar_e::kI32, 1, offsetof(statsCommon_s, excludeFromJournal), 736},
};
inline constexpr StatsPart kStatsCommonPart{"statsCommon_s", sizeof(statsCommon_s), kStatsCommonMembers, {}};

// statsAvatarCommon_s
inline constexpr StatsBase kStatsAvatarCommonBases[] = {{"common", &kStatsCommonPart, offsetof(statsAvatarCommon_s, common)}};
inline constexpr StatsMember kStatsAvatarCommonMembers[] = {
    {"assetFilters.objParamsFilter", StatsScalar_e::kAid, 1, offsetof(statsAvatarCommon_s, assetFilters.objParamsFilter), 744},
    {"avatarViewerOverrides.viewportOffsetParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.viewportOffsetParams.overrideX), 752},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetX", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetX), 756},
    {"avatarViewerOverrides.viewportOffsetParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.viewportOffsetParams.overrideY), 760},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetY", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetY), 764},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideX), 768},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX), 772},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideY), 776},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY), 780},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ), 784},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ), 788},
    {"avatarViewerOverrides.rotationParams.overridePitch", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.overridePitch), 792},
    {"avatarViewerOverrides.rotationParams.pitch", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.pitch), 796},
    {"avatarViewerOverrides.rotationParams.overrideYaw", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.overrideYaw), 800},
    {"avatarViewerOverrides.rotationParams.yaw", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.yaw), 804},
    {"avatarViewerOverrides.rotationParams.overrideRoll", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.overrideRoll), 808},
    {"avatarViewerOverrides.rotationParams.roll", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.rotationParams.roll), 812},
    {"avatarViewerOverrides.scaleParams.overrideScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.scaleParams.overrideScale), 816},
    {"avatarViewerOverrides.scaleParams.scale", StatsScalar_e::kF32, 1, offsetof(statsAvatarCommon_s, avatarViewerOverrides.scaleParams.scale), 820},
};
inline constexpr StatsPart kStatsAvatarCommonPart{"statsAvatarCommon_s", sizeof(statsAvatarCommon_s), kStatsAvatarCommonMembers, kStatsAvatarCommonBases};

// statsAvatarBifCommon_s
inline constexpr StatsBase kStatsAvatarBifCommonBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarBifCommon_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarBifCommonMembers[] = {
    {"groundPatch.scale", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, groundPatch.scale), 840},
    {"groundPatch.scaleJointRef", StatsScalar_e::kI16, 1, offsetof(statsAvatarBifCommon_s, groundPatch.scaleJointRef), 844},
    {"value.young", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, value.young), 848},
    {"value.mature", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, value.mature), 852},
    {"value.old", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, value.old), 856},
    {"seedHoleGrowthScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, seedHoleGrowthScale), 860},
    {"waitForWaterTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, waitForWaterTime), 864},
    {"numGrowthStages", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifCommon_s, numGrowthStages), 868},
    {"seedTag", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifCommon_s, seedTag), 872},
    {"miscAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarBifCommon_s, miscAid), 880},
    {"journalAnimCycleDurScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, journalAnimCycleDurScale), 888},
    {"animBlending.nearDist", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.nearDist), 892},
    {"animBlending.midDist", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.midDist), 896},
    {"animBlending.farDist", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.farDist), 900},
    {"animBlending.nearBlendThreshold", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.nearBlendThreshold), 904},
    {"animBlending.midBlendThreshold", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.midBlendThreshold), 908},
    {"animBlending.farBlendThreshold", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.farBlendThreshold), 912},
    {"animBlending.furthestBlendThreshold", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, animBlending.furthestBlendThreshold), 916},
    {"floatIconHeight", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifCommon_s, floatIconHeight), 920},
};
inline constexpr StatsPart kStatsAvatarBifCommonPart{"statsAvatarBifCommon_s", sizeof(statsAvatarBifCommon_s), kStatsAvatarBifCommonMembers, kStatsAvatarBifCommonBases};

// statsActorCommon_s
inline constexpr StatsBase kStatsActorCommonBases[] = {{"common", &kStatsCommonPart, offsetof(statsActorCommon_s, common)}};
inline constexpr StatsMember kStatsActorCommonMembers[] = {
    {"assetFilters.objParamsFilter", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.objParamsFilter), 744},
    {"assetFilters.turningCircleFilter", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.turningCircleFilter), 752},
    {"assetFilters.sleepFxEmitter", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.sleepFxEmitter), 760},
    {"assetFilters.entryPoint", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.entryPoint), 768},
    {"assetFilters.mateHouseScriptAid", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.mateHouseScriptAid), 776},
    {"assetFilters.mateHouseMarkerAid", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.mateHouseMarkerAid), 784},
    {"assetFilters.viewHouseScriptAid", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.viewHouseScriptAid), 792},
    {"assetFilters.viewHouseMarkerAid", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.viewHouseMarkerAid), 800},
    {"assetFilters.projectileStatsAid", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, assetFilters.projectileStatsAid), 808},
    {"movement.db.animSpeeds.walk.tiptoeAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.tiptoeAnimSpeedMin), 816},
    {"movement.db.animSpeeds.walk.tiptoeAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.tiptoeAnimSpeedMax), 820},
    {"movement.db.animSpeeds.walk.walkAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.walkAnimSpeedMin), 824},
    {"movement.db.animSpeeds.walk.walkAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.walkAnimSpeedMax), 828},
    {"movement.db.animSpeeds.walk.runAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.runAnimSpeedMin), 832},
    {"movement.db.animSpeeds.walk.runAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.walk.runAnimSpeedMax), 836},
    {"movement.db.animSpeeds.swim.walkAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.swim.walkAnimSpeedMin), 840},
    {"movement.db.animSpeeds.swim.walkAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.swim.walkAnimSpeedMax), 844},
    {"movement.db.animSpeeds.swim.runAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.swim.runAnimSpeedMin), 848},
    {"movement.db.animSpeeds.swim.runAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.swim.runAnimSpeedMax), 852},
    {"movement.db.animSpeeds.climb.walkAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.climb.walkAnimSpeedMin), 856},
    {"movement.db.animSpeeds.climb.walkAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.climb.walkAnimSpeedMax), 860},
    {"movement.db.animSpeeds.turn.turnAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.turn.turnAnimSpeedMin), 864},
    {"movement.db.animSpeeds.turn.turnAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.animSpeeds.turn.turnAnimSpeedMax), 868},
    {"movement.db.walk.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.walk.acceleration), 872},
    {"movement.db.walk.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.walk.turnRate), 876},
    {"movement.db.walk.minDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.walk.minDistance), 880},
    {"movement.db.walk.maxDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.walk.maxDistance), 884},
    {"movement.db.walk.resetCycle", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.walk.resetCycle), 888},
    {"movement.db.walk.pathSize", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.walk.pathSize), 892},
    {"movement.db.swim.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.swim.acceleration), 896},
    {"movement.db.swim.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.swim.turnRate), 900},
    {"movement.db.climb.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.climb.acceleration), 904},
    {"movement.db.climb.climbSize", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.climb.climbSize), 908},
    {"movement.db.climb.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.climb.turnRate), 912},
    {"movement.db.climb.perchUprightOnly", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.climb.perchUprightOnly), 916},
    {"movement.db.fly.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.acceleration), 920},
    {"movement.db.fly.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.turnRate), 924},
    {"movement.db.fly.walkSpeed", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.walkSpeed), 928},
    {"movement.db.fly.chaseSpeed", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.chaseSpeed), 932},
    {"movement.db.fly.minimumFlyDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.minimumFlyDistance), 936},
    {"movement.db.fly.pathSize", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.fly.pathSize), 940},
    {"movement.db.fly.canPerch", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.fly.canPerch), 944},
    {"movement.db.fly.flightModel.maxPitch", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.maxPitch), 948},
    {"movement.db.fly.flightModel.maxRoll", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.maxRoll), 952},
    {"movement.db.fly.flightModel.rollSpeedFactor", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.rollSpeedFactor), 956},
    {"movement.db.fly.flightModel.rollSlowdown", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.rollSlowdown), 960},
    {"movement.db.fly.flightModel.glideSlowdown", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.glideSlowdown), 964},
    {"movement.db.fly.flightModel.glideTolerance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.glideTolerance), 968},
    {"movement.db.fly.flightModel.glideDropRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.glideDropRate), 972},
    {"movement.db.fly.flightModel.glideMinSpeed", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.glideMinSpeed), 976},
    {"movement.db.fly.flightModel.hoverTolerance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.hoverTolerance), 980},
    {"movement.db.fly.flightModel.flySpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.flySpeedMax), 984},
    {"movement.db.fly.flightModel.glideSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.glideSpeedMax), 988},
    {"movement.db.fly.flightModel.hoverSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.hoverSpeedMax), 992},
    {"movement.db.fly.flightModel.flyAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.flyAnimSpeedMin), 996},
    {"movement.db.fly.flightModel.flyAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.flyAnimSpeedMax), 1000},
    {"movement.db.fly.flightModel.hoverAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flightModel.hoverAnimSpeedMax), 1004},
    {"movement.db.fly.flyAround.maxHeight", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxHeight), 1008},
    {"movement.db.fly.flyAround.maxHeightTolerance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxHeightTolerance), 1012},
    {"movement.db.fly.flyAround.maxYawRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxYawRate), 1016},
    {"movement.db.fly.flyAround.minSpeedTolerance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.minSpeedTolerance), 1020},
    {"movement.db.fly.flyAround.maxSpeedTolerance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxSpeedTolerance), 1024},
    {"movement.db.fly.flyAround.stopHoverProb", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.stopHoverProb), 1028},
    {"movement.db.fly.flyAround.minVertAccel", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.minVertAccel), 1032},
    {"movement.db.fly.flyAround.maxVertAccel", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxVertAccel), 1036},
    {"movement.db.fly.flyAround.maxTimer", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.maxTimer), 1040},
    {"movement.db.fly.flyAround.minAscentSpeed", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.minAscentSpeed), 1044},
    {"movement.db.fly.flyAround.swoopSpeedup", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.flyAround.swoopSpeedup), 1048},
    {"movement.db.fly.noFlyTimerMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.noFlyTimerMin), 1052},
    {"movement.db.fly.noFlyTimerMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.fly.noFlyTimerMax), 1056},
    {"movement.db.playerControlled.walk.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.acceleration), 1060},
    {"movement.db.playerControlled.walk.overrideWalkMinSpeed", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.overrideWalkMinSpeed), 1064},
    {"movement.db.playerControlled.walk.walkAnimSpeedMin", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.walkAnimSpeedMin), 1068},
    {"movement.db.playerControlled.walk.walkAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.walkAnimSpeedMax), 1072},
    {"movement.db.playerControlled.walk.runAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.runAnimSpeedMax), 1076},
    {"movement.db.playerControlled.walk.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.walk.turnRate), 1080},
    {"movement.db.playerControlled.swim.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.swim.acceleration), 1084},
    {"movement.db.playerControlled.swim.walkAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.swim.walkAnimSpeedMax), 1088},
    {"movement.db.playerControlled.swim.runAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.swim.runAnimSpeedMax), 1092},
    {"movement.db.playerControlled.swim.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.swim.turnRate), 1096},
    {"movement.db.playerControlled.fly.acceleration", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.fly.acceleration), 1100},
    {"movement.db.playerControlled.fly.flyAnimSpeedMax", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.fly.flyAnimSpeedMax), 1104},
    {"movement.db.playerControlled.fly.turnRate", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.fly.turnRate), 1108},
    {"movement.db.playerControlled.useRegularWalkValues", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.playerControlled.useRegularWalkValues), 1112},
    {"movement.db.turn.turnSpeedUp", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.turn.turnSpeedUp), 1116},
    {"movement.db.turn.turnInToSpeedUp", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.turn.turnInToSpeedUp), 1120},
    {"movement.db.turn.turnOutOfSpeedUp", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.turn.turnOutOfSpeedUp), 1124},
    {"movement.db.meander.minDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.meander.minDistance), 1128},
    {"movement.db.meander.directionVariation.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.meander.directionVariation.min), 1132},
    {"movement.db.meander.directionVariation.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.meander.directionVariation.max), 1136},
    {"movement.db.meander.waitDuration.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.meander.waitDuration.min), 1140},
    {"movement.db.meander.waitDuration.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.meander.waitDuration.max), 1144},
    {"movement.db.directionVariation.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.directionVariation.min), 1148},
    {"movement.db.directionVariation.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.db.directionVariation.max), 1152},
    {"movement.db.speedVariation._tiptoe.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._tiptoe.percentMin), 1156},
    {"movement.db.speedVariation._tiptoe.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._tiptoe.percentMax), 1158},
    {"movement.db.speedVariation._walk.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._walk.percentMin), 1160},
    {"movement.db.speedVariation._walk.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._walk.percentMax), 1162},
    {"movement.db.speedVariation._jog.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._jog.percentMin), 1164},
    {"movement.db.speedVariation._jog.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._jog.percentMax), 1166},
    {"movement.db.speedVariation._run.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._run.percentMin), 1168},
    {"movement.db.speedVariation._run.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._run.percentMax), 1170},
    {"movement.db.speedVariation._old.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._old.percentMin), 1172},
    {"movement.db.speedVariation._old.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._old.percentMax), 1174},
    {"movement.db.speedVariation._baby.percentMin", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._baby.percentMin), 1176},
    {"movement.db.speedVariation._baby.percentMax", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, movement.db.speedVariation._baby.percentMax), 1178},
    {"movement.db.surfacePreferences.data[0].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[0].preference), 1180},
    {"movement.db.surfacePreferences.data[1].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[1].preference), 1184},
    {"movement.db.surfacePreferences.data[2].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[2].preference), 1188},
    {"movement.db.surfacePreferences.data[3].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[3].preference), 1192},
    {"movement.db.surfacePreferences.data[4].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[4].preference), 1196},
    {"movement.db.surfacePreferences.data[5].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[5].preference), 1200},
    {"movement.db.surfacePreferences.data[6].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[6].preference), 1204},
    {"movement.db.surfacePreferences.data[7].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[7].preference), 1208},
    {"movement.db.surfacePreferences.data[8].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[8].preference), 1212},
    {"movement.db.surfacePreferences.data[9].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[9].preference), 1216},
    {"movement.db.surfacePreferences.data[10].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[10].preference), 1220},
    {"movement.db.surfacePreferences.data[11].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[11].preference), 1224},
    {"movement.db.surfacePreferences.data[12].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[12].preference), 1228},
    {"movement.db.surfacePreferences.data[13].preference", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.data[13].preference), 1232},
    {"movement.db.surfacePreferences.tiptoeOnReluctantSurfaces", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.db.surfacePreferences.tiptoeOnReluctantSurfaces), 1236},
    {"movement.runTime.initialised", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.runTime.initialised), 1240},
    {"movement.runTime.speeds.walk.defaultTiptoe", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.walk.defaultTiptoe), 1244},
    {"movement.runTime.speeds.walk.defaultWalk", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.walk.defaultWalk), 1248},
    {"movement.runTime.speeds.walk.defaultJog", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.walk.defaultJog), 1252},
    {"movement.runTime.speeds.walk.defaultRun", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.walk.defaultRun), 1256},
    {"movement.runTime.speeds.walk.hasJogAnim", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.walk.hasJogAnim), 1260},
    {"movement.runTime.speeds.swim.defaultWalk", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.swim.defaultWalk), 1264},
    {"movement.runTime.speeds.swim.defaultRun", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.swim.defaultRun), 1268},
    {"movement.runTime.speeds.climb.defaultWalk", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.speeds.climb.defaultWalk), 1272},
    {"movement.runTime.fly.takeOffDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.fly.takeOffDistance), 1276},
    {"movement.runTime.fly.landingHeight", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.fly.landingHeight), 1280},
    {"movement.runTime.fly.landingDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.fly.landingDistance), 1284},
    {"movement.runTime.fly.turningCircleRadius", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, movement.runTime.fly.turningCircleRadius), 1288},
    {"movement.runTime.fly.isSet", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, movement.runTime.fly.isSet), 1292},
    {"senses.eyesight.range", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, senses.eyesight.range), 1296},
    {"senses.hearing.range", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, senses.hearing.range), 1300},
    {"senses.pathMovement.personalSpaceRadius", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, senses.pathMovement.personalSpaceRadius), 1304},
    {"trample.optionMask", StatsScalar_e::kU32, 1, offsetof(statsActorCommon_s, trample.optionMask), 1308},
    {"attributes.logicalSize", StatsScalar_e::kU8, 1, offsetof(statsActorCommon_s, attributes.logicalSize), 1312},
    {"attributes.illness.minRecoveryTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.illness.minRecoveryTime), 1316},
    {"attributes.illness.maxRecoveryTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.illness.maxRecoveryTime), 1320},
    {"attributes.illness.recoveryValue", StatsScalar_e::kU8, 1, offsetof(statsActorCommon_s, attributes.illness.recoveryValue), 1324},
    {"attributes.illness.neverGetsSick", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.illness.neverGetsSick), 1328},
    {"attributes.wait.minTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.wait.minTime), 1332},
    {"attributes.wait.maxTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.wait.maxTime), 1336},
    {"attributes.wait.longer.probability", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.wait.longer.probability), 1340},
    {"attributes.wait.longer.minTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.wait.longer.minTime), 1344},
    {"attributes.wait.longer.maxTime", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.wait.longer.maxTime), 1348},
    {"attributes.fightData.projectileTag", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.fightData.projectileTag), 1352},
    {"attributes.fightData.standApart", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.fightData.standApart), 1356},
    {"attributes.fightData.audienceDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.fightData.audienceDistance), 1360},
    {"attributes.fightData.attackTimePeriod", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.fightData.attackTimePeriod), 1364},
    {"attributes.fightData.gravityValue", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.fightData.gravityValue), 1368},
    {"attributes.fightData.blockProbability", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.fightData.blockProbability), 1372},
    {"attributes.fightData.fightAbility", StatsScalar_e::kU8, 1, offsetof(statsActorCommon_s, attributes.fightData.fightAbility), 1376},
    {"attributes.fightData.aggression", StatsScalar_e::kU8, 1, offsetof(statsActorCommon_s, attributes.fightData.aggression), 1377},
    {"attributes.watered.response", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.watered.response), 1380},
    {"attributes.hitByFallingAvatar.response", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.hitByFallingAvatar.response), 1384},
    {"attributes.walkIntoHomeSize", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.walkIntoHomeSize), 1388},
    {"attributes.walkIntoHomeScale", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.walkIntoHomeScale), 1392},
    {"attributes.canTalkToPlayer", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.canTalkToPlayer), 1396},
    {"attributes.requiredFreeNodes", StatsScalar_e::kU16, 1, offsetof(statsActorCommon_s, attributes.requiredFreeNodes), 1400},
    {"attributes.eggReactionDistance", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.eggReactionDistance), 1404},
    {"attributes.bodyWidthScale", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes.bodyWidthScale), 1408},
    {"attributes._bodyRadius.volumeLabelMask", StatsScalar_e::kU32, 1, offsetof(statsActorCommon_s, attributes._bodyRadius.volumeLabelMask), 1412},
    {"attributes._bodyRadius.volumeScaleFactor", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, attributes._bodyRadius.volumeScaleFactor), 1416},
    {"attributes.disableHappyMeter", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, attributes.disableHappyMeter), 1420},
    {"fxScale", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, fxScale), 1424},
    {"floatIconHeight", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, floatIconHeight), 1428},
    {"hitTriangle.width", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.width), 1432},
    {"hitTriangle.length", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.length), 1436},
    {"hitTriangle.forwardsOffset", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.forwardsOffset), 1440},
    {"hitTriangle.frontSphereRadius", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.frontSphereRadius), 1444},
    {"hitTriangle.backSphereRadius", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.backSphereRadius), 1448},
    {"hitTriangle.pitchMaxRange", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.pitchMaxRange), 1452},
    {"hitTriangle.rollMaxRange", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, hitTriangle.rollMaxRange), 1456},
    {"specialAbility.abilityParamsAID", StatsScalar_e::kAid, 1, offsetof(statsActorCommon_s, specialAbility.abilityParamsAID), 1464},
    {"specialAbility.hasUnlimitedUses", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, specialAbility.hasUnlimitedUses), 1472},
    {"specialAbility.usesPerDay", StatsScalar_e::kU8, 1, offsetof(statsActorCommon_s, specialAbility.usesPerDay), 1476},
    {"specialAbility.automaticAbility", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, specialAbility.automaticAbility), 1480},
    {"specialAbility.automaticAbilityId", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, specialAbility.automaticAbilityId), 1484},
    {"cursorAbilities.resident.selectedByCursor", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, cursorAbilities.resident.selectedByCursor), 1488},
    {"cursorAbilities.resident.direct", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, cursorAbilities.resident.direct), 1492},
    {"cursorAbilities.nonResident.selectedByCursor", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, cursorAbilities.nonResident.selectedByCursor), 1496},
    {"cursorAbilities.nonResident.direct", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, cursorAbilities.nonResident.direct), 1500},
    {"wander.destinationRange.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, wander.destinationRange.min), 1504},
    {"wander.destinationRange.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, wander.destinationRange.max), 1508},
    {"wander.retryRange.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, wander.retryRange.min), 1512},
    {"wander.retryRange.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, wander.retryRange.max), 1516},
    {"wander.neverUseRunAnim", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, wander.neverUseRunAnim), 1520},
    {"waterLevel", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, waterLevel), 1524},
    {"cycleOffset.min", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, cycleOffset.min), 1528},
    {"cycleOffset.max", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, cycleOffset.max), 1532},
    {"canBurn", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, canBurn), 1536},
    {"avatarViewerOverrides.viewportOffsetParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.viewportOffsetParams.overrideX), 1540},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetX", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetX), 1544},
    {"avatarViewerOverrides.viewportOffsetParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.viewportOffsetParams.overrideY), 1548},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetY", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetY), 1552},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideX), 1556},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX), 1560},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideY), 1564},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY), 1568},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ), 1572},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ), 1576},
    {"avatarViewerOverrides.rotationParams.overridePitch", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.overridePitch), 1580},
    {"avatarViewerOverrides.rotationParams.pitch", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.pitch), 1584},
    {"avatarViewerOverrides.rotationParams.overrideYaw", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.overrideYaw), 1588},
    {"avatarViewerOverrides.rotationParams.yaw", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.yaw), 1592},
    {"avatarViewerOverrides.rotationParams.overrideRoll", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.overrideRoll), 1596},
    {"avatarViewerOverrides.rotationParams.roll", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.rotationParams.roll), 1600},
    {"avatarViewerOverrides.scaleParams.overrideScale", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.scaleParams.overrideScale), 1604},
    {"avatarViewerOverrides.scaleParams.scale", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.scaleParams.scale), 1608},
    {"avatarViewerOverrides.accessoryViewportOffsetParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.accessoryViewportOffsetParams.overrideX), 1612, true},
    {"avatarViewerOverrides.accessoryViewportOffsetParams.viewportOffsetX", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.accessoryViewportOffsetParams.viewportOffsetX), 1616, true},
    {"avatarViewerOverrides.accessoryViewportOffsetParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.accessoryViewportOffsetParams.overrideY), 1620, true},
    {"avatarViewerOverrides.accessoryViewportOffsetParams.viewportOffsetY", StatsScalar_e::kF32, 1, offsetof(statsActorCommon_s, avatarViewerOverrides.accessoryViewportOffsetParams.viewportOffsetY), 1624, true},
};
inline constexpr StatsPart kStatsActorCommonPart{"statsActorCommon_s", sizeof(statsActorCommon_s), kStatsActorCommonMembers, kStatsActorCommonBases};

// statsActorAnimal_s
inline constexpr StatsBase kStatsActorAnimalBases[] = {{"actorCommon", &kStatsActorCommonPart, offsetof(statsActorAnimal_s, actorCommon)}};
inline constexpr StatsMember kStatsActorAnimalMembers[] = {
    {"model.aStarRadius", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, model.aStarRadius), 1632},
    {"mateData.eggTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateData.eggTag), 1640},
    {"mateData.homeTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateData.homeTag), 1644},
    {"mateData.mateTune", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, mateData.mateTune), 1648},
    {"mateData.transformToTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateData.transformToTag), 1652},
    {"mateData.miniGameData", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, mateData.miniGameData), 1656},
    {"mateData.heartBrokenDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, mateData.heartBrokenDuration), 1664},
    {"mateData.distanceScale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, mateData.distanceScale), 1668},
    {"mateDataSpecials[0].partnerTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].partnerTag), 1672},
    {"mateDataSpecials[0].mateAid", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateAid), 1680},
    {"mateDataSpecials[0].mateData.eggTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.eggTag), 1688},
    {"mateDataSpecials[0].mateData.homeTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.homeTag), 1692},
    {"mateDataSpecials[0].mateData.mateTune", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.mateTune), 1696},
    {"mateDataSpecials[0].mateData.transformToTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.transformToTag), 1700},
    {"mateDataSpecials[0].mateData.miniGameData", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.miniGameData), 1704},
    {"mateDataSpecials[0].mateData.heartBrokenDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.heartBrokenDuration), 1712},
    {"mateDataSpecials[0].mateData.distanceScale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, mateDataSpecials[0].mateData.distanceScale), 1716},
    {"evolutionTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, evolutionTag), 1720},
    {"evolutionSuccessProb", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, evolutionSuccessProb), 1724},
    {"produceTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, produceTag), 1728},
    {"produceShedTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, produceShedTag), 1732},
    {"producers.canProduceByDefault", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, producers.canProduceByDefault), 1736},
    {"producers.usesPartSwitch", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, producers.usesPartSwitch), 1740},
    {"producers.startBlendShapeValue", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, producers.startBlendShapeValue), 1744},
    {"producers.endBlendShapeValue", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, producers.endBlendShapeValue), 1748},
    {"producers.flashes", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, producers.flashes), 1752},
    {"producers.delayTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, producers.delayTime), 1756},
    {"emotions.dizzyTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, emotions.dizzyTime), 1760},
    {"emotions.angryTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, emotions.angryTime), 1764},
    {"enterProbability", StatsScalar_e::kU8, 1, offsetof(statsActorAnimal_s, enterProbability), 1768},
    {"matingSuccess", StatsScalar_e::kU8, 1, offsetof(statsActorAnimal_s, matingSuccess), 1769},
    {"colourWithFloor", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, colourWithFloor), 1772},
    {"growth.distanceFromParent", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, growth.distanceFromParent), 1776},
    {"growth.timeTakenToGrowUp", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, growth.timeTakenToGrowUp), 1780},
    {"growth.timeTakenForCocoonToGrow", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, growth.timeTakenForCocoonToGrow), 1784},
    {"growth.timeTakenToBreakCocoon", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, growth.timeTakenToBreakCocoon), 1788},
    {"growth.replacementTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, growth.replacementTag), 1792},
    {"lifecycle.neverAges", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, lifecycle.neverAges), 1796},
    {"lifecycle.defaultLifespan", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.defaultLifespan), 1800},
    {"lifecycle.overjoyedDaysAdded", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.overjoyedDaysAdded), 1804},
    {"lifecycle.wretchedDaysSubtracted", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.wretchedDaysSubtracted), 1808},
    {"lifecycle.oldAgeDaysWarning", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.oldAgeDaysWarning), 1812},
    {"lifecycle.oldAgeHoursDeterioration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.oldAgeHoursDeterioration), 1816},
    {"lifecycle.illnessInitialProbability", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.illnessInitialProbability), 1820},
    {"lifecycle.illnessProbabilityIncrement", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.illnessProbabilityIncrement), 1824},
    {"lifecycle.valueAddedPerDay", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, lifecycle.valueAddedPerDay), 1828},
    {"maximumParentUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, maximumParentUrgency), 1832},
    {"imapInfluences.foodPositive", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapInfluences.foodPositive), 1836},
    {"imapInfluences.foodNegative", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapInfluences.foodNegative), 1840},
    {"imapInfluences.friendFoePositive", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapInfluences.friendFoePositive), 1844},
    {"imapInfluences.friendFoeNegative", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapInfluences.friendFoeNegative), 1848},
    {"imapStrategies.imapWander.staleDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.staleDuration), 1852},
    {"imapStrategies.imapWander.donutMin", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.donutMin), 1856},
    {"imapStrategies.imapWander.donutMax", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.donutMax), 1860},
    {"imapStrategies.imapWander.foodWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.foodWeight), 1864},
    {"imapStrategies.imapWander.friendFoeWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.friendFoeWeight), 1868},
    {"imapStrategies.imapWander.freshnessWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapWander.freshnessWeight), 1872},
    {"imapStrategies.imapExplore.staleDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapExplore.staleDuration), 1876},
    {"imapStrategies.imapFeedingGround.suitabilityThreshold", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapFeedingGround.suitabilityThreshold), 1880},
    {"imapStrategies.imapFeedingGround.staleDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapFeedingGround.staleDuration), 1884},
    {"imapStrategies.imapFeedingGround.foodWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapFeedingGround.foodWeight), 1888},
    {"imapStrategies.imapFeedingGround.friendFoeWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapFeedingGround.friendFoeWeight), 1892},
    {"imapStrategies.imapFeedingGround.freshnessWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapFeedingGround.freshnessWeight), 1896},
    {"imapStrategies.imapSleepingGround.suitabilityThreshold", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapSleepingGround.suitabilityThreshold), 1900},
    {"imapStrategies.imapSleepingGround.staleDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapSleepingGround.staleDuration), 1904},
    {"imapStrategies.imapSleepingGround.foodWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapSleepingGround.foodWeight), 1908},
    {"imapStrategies.imapSleepingGround.friendFoeWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapSleepingGround.friendFoeWeight), 1912},
    {"imapStrategies.imapSleepingGround.freshnessWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapSleepingGround.freshnessWeight), 1916},
    {"imapStrategies.imapHerd.canHerd", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.canHerd), 1920},
    {"imapStrategies.imapHerd.params.suitabilityThreshold", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.params.suitabilityThreshold), 1924},
    {"imapStrategies.imapHerd.params.staleDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.params.staleDuration), 1928},
    {"imapStrategies.imapHerd.params.foodWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.params.foodWeight), 1932},
    {"imapStrategies.imapHerd.params.friendFoeWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.params.friendFoeWeight), 1936},
    {"imapStrategies.imapHerd.params.freshnessWeight", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapStrategies.imapHerd.params.freshnessWeight), 1940},
    {"imapAStarOverlay.friendFoeExtraCostThreshold", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, imapAStarOverlay.friendFoeExtraCostThreshold), 1944},
    {"investigationStrategy.memories.memoryDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, investigationStrategy.memories.memoryDuration), 1948},
    {"investigationStrategy.memories.numMemoriesMax", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, investigationStrategy.memories.numMemoriesMax), 1952},
    {"huntStrategy.hunter.successProbability", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.successProbability), 1956},
    {"huntStrategy.hunter.sneak.surfaceMask", StatsScalar_e::kU16, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.surfaceMask), 1960},
    {"huntStrategy.hunter.sneak.badNodeCost", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.badNodeCost), 1964},
    {"huntStrategy.hunter.sneak.hideTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.hideTime), 1968},
    {"huntStrategy.hunter.sneak.tiptoeDist", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.tiptoeDist), 1972},
    {"huntStrategy.hunter.sneak.minRunDist", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.minRunDist), 1976},
    {"huntStrategy.hunter.sneak.maxRunDist", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.maxRunDist), 1980},
    {"huntStrategy.hunter.sneak.maxFailRadius", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.sneak.maxFailRadius), 1984},
    {"huntStrategy.hunter.chase.minTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.minTime), 1988},
    {"huntStrategy.hunter.chase.maxTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.maxTime), 1992},
    {"huntStrategy.hunter.chase.tauntDistance", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.tauntDistance), 1996},
    {"huntStrategy.hunter.chase.approachUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.approachUrgency), 2000},
    {"huntStrategy.hunter.chase.pursueDelayTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.pursueDelayTime), 2004},
    {"huntStrategy.hunter.chase.closeUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.closeUrgency), 2008},
    {"huntStrategy.hunter.chase.closeDistance", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.closeDistance), 2012},
    {"huntStrategy.hunter.chase.farUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.farUrgency), 2016},
    {"huntStrategy.hunter.chase.farDistance", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.hunter.chase.farDistance), 2020},
    {"huntStrategy.prey.chaseProbability", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.prey.chaseProbability), 2024},
    {"huntStrategy.prey.chase.closeUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.prey.chase.closeUrgency), 2028},
    {"huntStrategy.prey.chase.closeDistance", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.prey.chase.closeDistance), 2032},
    {"huntStrategy.prey.chase.farUrgency", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.prey.chase.farUrgency), 2036},
    {"huntStrategy.prey.chase.farDistance", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, huntStrategy.prey.chase.farDistance), 2040},
    {"babyTrappedStrategy.reduceHappyMeterEvery", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, babyTrappedStrategy.reduceHappyMeterEvery), 2044},
    {"groomStrategy.prefersWater", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, groomStrategy.prefersWater), 2048},
    {"eat.treatToadstoolAsPoisonous", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, eat.treatToadstoolAsPoisonous), 2052},
    {"eat.drinkingTime", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, eat.drinkingTime), 2056},
    {"evolve.frogBurpTimer", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, evolve.frogBurpTimer), 2060},
    {"evolve.evolveTimer", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, evolve.evolveTimer), 2064},
    {"evolve.frogNumBurpsNeeded", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, evolve.frogNumBurpsNeeded), 2068},
    {"evolve.chanceOfSuccess", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, evolve.chanceOfSuccess), 2072},
    {"evolve.variant1BasicCost", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant1BasicCost), 2076},
    {"evolve.variant2BasicCost", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant2BasicCost), 2080},
    {"evolve.variant3BasicCost", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant3BasicCost), 2084},
    {"evolve.variant1ColourDisplacement", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant1ColourDisplacement), 2088},
    {"evolve.variant2ColourDisplacement", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant2ColourDisplacement), 2092},
    {"evolve.variant3ColourDisplacement", StatsScalar_e::kU32, 1, offsetof(statsActorAnimal_s, evolve.variant3ColourDisplacement), 2096},
    {"pest.totemHeadTag", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.totemHeadTag), 2100},
    {"pest.badBehaviourInitialDelay", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, pest.badBehaviourInitialDelay), 2104},
    {"pest.badBehaviourLockOutDuration", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, pest.badBehaviourLockOutDuration), 2108},
    {"pest.coughUpLimitPerVisit", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.coughUpLimitPerVisit), 2112},
    {"pest.badBehaviourLimitPerVisit", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.badBehaviourLimitPerVisit), 2116},
    {"pest.secondaryBehaviourLimitPerVisit", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.secondaryBehaviourLimitPerVisit), 2120},
    {"pest.numFillInPondAttempts", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.numFillInPondAttempts), 2124},
    {"pest.numRemoveSurfaceAttempts", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, pest.numRemoveSurfaceAttempts), 2128},
    {"firstSightingId", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, firstSightingId), 2136},
    {"firstSightingAudioCue", StatsScalar_e::kChar, 128, offsetof(statsActorAnimal_s, firstSightingAudioCue), 2144},
    {"bedroomPropsAid", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, bedroomPropsAid), 2272},
    {"mateAid", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, mateAid), 2280},
    {"eggTextureAid", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, eggTextureAid), 2288},
    {"petShopAnimal", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, petShopAnimal), 2296},
    {"evolvedAnimal", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, evolvedAnimal), 2300},
    {"overjoyedValueIncrease", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, overjoyedValueIncrease), 2304},
    {"fightAudienceStrategy.disableStrategy", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, fightAudienceStrategy.disableStrategy), 2308},
    {"tricks.primaryTrickNumLoops", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, tricks.primaryTrickNumLoops), 2312},
    {"happiestValueScale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, happiestValueScale), 2316},
    {"competitionRank", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, competitionRank), 2320},
    {"competitionRankAlt", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, competitionRankAlt), 2324},
    {"racerScale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, racerScale), 2328},
    {"standScale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, standScale), 2332},
    {"fightsOwnKind", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, fightsOwnKind), 2336},
    {"dislikesBadSmells", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, dislikesBadSmells), 2348},
    {"traps.ignoreExtraCost", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, traps.ignoreExtraCost), 2352},
    {"traps.scale", StatsScalar_e::kF32, 1, offsetof(statsActorAnimal_s, traps.scale), 2356},
    {"perchable.perchIsOnHead", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, perchable.perchIsOnHead), 2360},
    {"perchable.perchIsOnBodyBack", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, perchable.perchIsOnBodyBack), 2364},
    {"tagName", StatsScalar_e::kChar, 256, offsetof(statsActorAnimal_s, tagName), 2368},
    {"characterAid", StatsScalar_e::kAid, 1, offsetof(statsActorAnimal_s, characterAid), 2624},
    {"textureVariant", StatsScalar_e::kI32, 1, offsetof(statsActorAnimal_s, textureVariant), 2640},
};
inline constexpr StatsPart kStatsActorAnimalPart{"statsActorAnimal_s", sizeof(statsActorAnimal_s), kStatsActorAnimalMembers, kStatsActorAnimalBases};

// statsActorHelper_s
inline constexpr StatsBase kStatsActorHelperBases[] = {{"actorCommon", &kStatsActorCommonPart, offsetof(statsActorHelper_s, actorCommon)}};
inline constexpr StatsMember kStatsActorHelperMembers[] = {
    {"model.aStarRadius", StatsScalar_e::kF32, 1, offsetof(statsActorHelper_s, model.aStarRadius), 1632},
    {"seed.maxLaunchingYaw", StatsScalar_e::kF32, 1, offsetof(statsActorHelper_s, seed.maxLaunchingYaw), 1636},
    {"seed.numTrgPosToLookFor", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, seed.numTrgPosToLookFor), 1640},
    {"seed.exclusionRadius", StatsScalar_e::kF32, 1, offsetof(statsActorHelper_s, seed.exclusionRadius), 1644},
    {"canPathThroughGates", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, canPathThroughGates), 1648},
    {"closeGateAfterPassing", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, closeGateAfterPassing), 1652},
    {"gossipFilter", StatsScalar_e::kChar, 128, offsetof(statsActorHelper_s, gossipFilter), 1656},
    {"introPip", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, introPip), 1784},
    {"outOfWorkPip", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, outOfWorkPip), 1792},
    {"cantReachWorkPip", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, cantReachWorkPip), 1800},
    {"isTrappedPip", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, isTrappedPip), 1808},
    {"isTrappedExitingPip", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, isTrappedExitingPip), 1816},
    {"speedModification.isAngry", StatsScalar_e::kF32, 1, offsetof(statsActorHelper_s, speedModification.isAngry), 1824},
    {"speedModification.isWorkingOvertime", StatsScalar_e::kF32, 1, offsetof(statsActorHelper_s, speedModification.isWorkingOvertime), 1828},
    {"giveMoney.division0", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, giveMoney.division0), 1832},
    {"giveMoney.division1", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, giveMoney.division1), 1836},
    {"giveMoney.division2", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, giveMoney.division2), 1840},
    {"giveMoney.division3", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, giveMoney.division3), 1844},
    {"droppedCoins.min", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, droppedCoins.min), 1848},
    {"droppedCoins.max", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, droppedCoins.max), 1852},
    {"speechPhraseFilter", StatsScalar_e::kChar, 128, offsetof(statsActorHelper_s, speechPhraseFilter), 1856},
    {"introCutsceneId", StatsScalar_e::kAid, 1, offsetof(statsActorHelper_s, introCutsceneId), 1984},
    {"introCueId", StatsScalar_e::kChar, 128, offsetof(statsActorHelper_s, introCueId), 1992},
    {"canInteractWithAnimals", StatsScalar_e::kI32, 1, offsetof(statsActorHelper_s, canInteractWithAnimals), 2120},
};
inline constexpr StatsPart kStatsActorHelperPart{"statsActorHelper_s", sizeof(statsActorHelper_s), kStatsActorHelperMembers, kStatsActorHelperBases};

// statsAvatarAccessory_s
inline constexpr StatsBase kStatsAvatarAccessoryBases[] = {{"common", &kStatsCommonPart, offsetof(statsAvatarAccessory_s, common)}};
inline constexpr StatsMember kStatsAvatarAccessoryMembers[] = {
    {"lifespanExtendFactor", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, lifespanExtendFactor), 744},
    {"accessoryPos", StatsScalar_e::kU32, 1, offsetof(statsAvatarAccessory_s, accessoryPos), 748},
    {"appearParticle", StatsScalar_e::kAid, 1, offsetof(statsAvatarAccessory_s, appearParticle), 752},
    {"bonuses.fightValue.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.fightValue.effect), 760},
    {"bonuses.fightValue.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.fightValue.value), 764},
    {"bonuses.baseValue.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.baseValue.effect), 768},
    {"bonuses.baseValue.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.baseValue.value), 772},
    {"bonuses.trainingLevel.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.trainingLevel.effect), 776},
    {"bonuses.trainingLevel.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.trainingLevel.value), 780},
    {"bonuses.happyMeter.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.happyMeter.effect), 784},
    {"bonuses.happyMeter.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.happyMeter.value), 788},
    {"bonuses.aggressionValue.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.aggressionValue.effect), 792},
    {"bonuses.aggressionValue.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.aggressionValue.value), 796},
    {"bonuses.lifespan.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.lifespan.effect), 800},
    {"bonuses.lifespan.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.lifespan.value), 804},
    {"bonuses.immortality.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.immortality.value), 808},
    {"bonuses.mateRequirement.effect", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.mateRequirement.effect), 812},
    {"bonuses.mateRequirement.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.mateRequirement.value), 816},
    {"bonuses.healthcare.value", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, bonuses.healthcare.value), 820},
    {"avatarViewerOverrides.viewportOffsetParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.viewportOffsetParams.overrideX), 824},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetX", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetX), 828},
    {"avatarViewerOverrides.viewportOffsetParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.viewportOffsetParams.overrideY), 832},
    {"avatarViewerOverrides.viewportOffsetParams.viewportOffsetY", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.viewportOffsetParams.viewportOffsetY), 836},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideX", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideX), 840},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX), 844},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideY", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideY), 848},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY), 852},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ), 856},
    {"avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ), 860},
    {"avatarViewerOverrides.rotationParams.overridePitch", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.overridePitch), 864},
    {"avatarViewerOverrides.rotationParams.pitch", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.pitch), 868},
    {"avatarViewerOverrides.rotationParams.overrideYaw", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.overrideYaw), 872},
    {"avatarViewerOverrides.rotationParams.yaw", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.yaw), 876},
    {"avatarViewerOverrides.rotationParams.overrideRoll", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.overrideRoll), 880},
    {"avatarViewerOverrides.rotationParams.roll", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.rotationParams.roll), 884},
    {"avatarViewerOverrides.scaleParams.overrideScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.scaleParams.overrideScale), 888},
    {"avatarViewerOverrides.scaleParams.scale", StatsScalar_e::kF32, 1, offsetof(statsAvatarAccessory_s, avatarViewerOverrides.scaleParams.scale), 892},
};
inline constexpr StatsPart kStatsAvatarAccessoryPart{"statsAvatarAccessory_s", sizeof(statsAvatarAccessory_s), kStatsAvatarAccessoryMembers, kStatsAvatarAccessoryBases};

// statsAvatarBifPlant_s
inline constexpr StatsBase kStatsAvatarBifPlantBases[] = {{"bifcommon", &kStatsAvatarBifCommonPart, offsetof(statsAvatarBifPlant_s, bifcommon)}};
inline constexpr StatsMember kStatsAvatarBifPlantMembers[] = {
    {"startGrowingFXDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, startGrowingFXDuration), 928},
    {"specAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarBifPlant_s, specAid), 936},
    {"plantMask", StatsScalar_e::kU32, 1, offsetof(statsAvatarBifPlant_s, plantMask), 944},
    {"startsHappy", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, startsHappy), 948},
    {"lookAtSun", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, lookAtSun), 952},
    {"isBigEnoughToCastShadow", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, isBigEnoughToCastShadow), 956},
    {"waterMeter.waterLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.waterLevel), 960},
    {"waterMeter.waterOutRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.waterOutRate), 964},
    {"waterMeter.doseLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.doseLevel), 968},
    {"waterMeter.dryDeathLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryDeathLevel), 972},
    {"waterMeter.dryDeathWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryDeathWarningLevel), 976},
    {"waterMeter.dryLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryLevel), 980},
    {"waterMeter.dryWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryWarningLevel), 984},
    {"waterMeter.wetWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.wetWarningLevel), 988},
    {"waterMeter.wetLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.wetLevel), 992},
    {"waterMeter.wetDeathWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.wetDeathWarningLevel), 996},
    {"waterMeter.wetDeathLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.wetDeathLevel), 1000},
    {"waterMeter.dryDeathWarningScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryDeathWarningScale), 1004},
    {"waterMeter.dryScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, waterMeter.dryScale), 1008},
    {"lifespan.bestPossibleGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.bestPossibleGrowthTime), 1012},
    {"lifespan.standardGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.standardGrowthTime), 1016},
    {"lifespan.oldAgeTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.oldAgeTime), 1020},
    {"lifespan.dieTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.dieTime), 1024},
    {"lifespan.deadTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.deadTime), 1028},
    {"lifespan.excludedSurfaceTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, lifespan.excludedSurfaceTime), 1032},
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[0].displacementId), 1036},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[0].blendDuration), 1040},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[1].displacementId), 1044},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[1].blendDuration), 1048},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[2].displacementId), 1052},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[2].blendDuration), 1056},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[3].displacementId), 1060},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[3].blendDuration), 1064},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[4].displacementId), 1068},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[4].blendDuration), 1072},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[5].displacementId), 1076},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.reasonArray[5].blendDuration), 1080},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, colourDisp.warningTimer), 1084},
    {"vegetable.tagDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, vegetable.tagDb), 1088},
    {"vegetable.cutOffJoint", StatsScalar_e::kI16, 1, offsetof(statsAvatarBifPlant_s, vegetable.cutOffJoint), 1092},
    {"vegetable.switchId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, vegetable.switchId), 1096},
    {"vegetable.noHead", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, vegetable.noHead), 1100},
    {"weed.matureMin", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.matureMin), 1104},
    {"weed.matureMax", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.matureMax), 1108},
    {"weed.oldMin", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.oldMin), 1112},
    {"weed.oldMax", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.oldMax), 1116},
    {"weed.seedDist", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.seedDist), 1120},
    {"weed.matureRadius", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.matureRadius), 1124},
    {"weed.oldAgeRadius", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.oldAgeRadius), 1128},
    {"weed.specialAbility", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.specialAbility), 1132},
    {"weed.venusflytrap.delayTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.delayTime), 1136},
    {"weed.venusflytrap.headRegrowthAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.headRegrowthAid), 1144},
    {"weed.venusflytrap.tagDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.tagDb), 1152},
    {"weed.venusflytrap.oldAgeNumVolumes", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.oldAgeNumVolumes), 1156},
    {"weed.venusflytrap.matureNumVolumes", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.matureNumVolumes), 1160},
    {"weed.venusflytrap.fightAbility", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.fightAbility), 1164},
    {"weed.venusflytrap.outCome[0].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[0].fightValueComparison), 1168},
    {"weed.venusflytrap.outCome[0].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[0].injureProbability), 1172},
    {"weed.venusflytrap.outCome[1].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[1].fightValueComparison), 1176},
    {"weed.venusflytrap.outCome[1].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[1].injureProbability), 1180},
    {"weed.venusflytrap.outCome[2].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[2].fightValueComparison), 1184},
    {"weed.venusflytrap.outCome[2].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[2].injureProbability), 1188},
    {"weed.venusflytrap.outCome[3].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[3].fightValueComparison), 1192},
    {"weed.venusflytrap.outCome[3].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[3].injureProbability), 1196},
    {"weed.venusflytrap.outCome[4].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[4].fightValueComparison), 1200},
    {"weed.venusflytrap.outCome[4].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[4].injureProbability), 1204},
    {"weed.venusflytrap.outCome[5].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[5].fightValueComparison), 1208},
    {"weed.venusflytrap.outCome[5].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[5].injureProbability), 1212},
    {"weed.venusflytrap.outCome[6].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[6].fightValueComparison), 1216},
    {"weed.venusflytrap.outCome[6].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[6].injureProbability), 1220},
    {"weed.venusflytrap.outCome[7].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[7].fightValueComparison), 1224},
    {"weed.venusflytrap.outCome[7].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[7].injureProbability), 1228},
    {"weed.venusflytrap.outCome[8].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[8].fightValueComparison), 1232},
    {"weed.venusflytrap.outCome[8].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[8].injureProbability), 1236},
    {"weed.venusflytrap.outCome[9].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[9].fightValueComparison), 1240},
    {"weed.venusflytrap.outCome[9].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[9].injureProbability), 1244},
    {"weed.venusflytrap.outCome[10].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[10].fightValueComparison), 1248},
    {"weed.venusflytrap.outCome[10].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[10].injureProbability), 1252},
    {"weed.venusflytrap.outCome[11].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[11].fightValueComparison), 1256},
    {"weed.venusflytrap.outCome[11].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[11].injureProbability), 1260},
    {"weed.venusflytrap.outCome[12].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[12].fightValueComparison), 1264},
    {"weed.venusflytrap.outCome[12].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[12].injureProbability), 1268},
    {"weed.venusflytrap.outCome[13].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[13].fightValueComparison), 1272},
    {"weed.venusflytrap.outCome[13].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[13].injureProbability), 1276},
    {"weed.venusflytrap.outCome[14].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[14].fightValueComparison), 1280},
    {"weed.venusflytrap.outCome[14].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[14].injureProbability), 1284},
    {"weed.venusflytrap.outCome[15].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[15].fightValueComparison), 1288},
    {"weed.venusflytrap.outCome[15].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[15].injureProbability), 1292},
    {"weed.venusflytrap.outCome[16].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[16].fightValueComparison), 1296},
    {"weed.venusflytrap.outCome[16].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[16].injureProbability), 1300},
    {"weed.venusflytrap.outCome[17].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[17].fightValueComparison), 1304},
    {"weed.venusflytrap.outCome[17].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[17].injureProbability), 1308},
    {"weed.venusflytrap.outCome[18].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[18].fightValueComparison), 1312},
    {"weed.venusflytrap.outCome[18].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[18].injureProbability), 1316},
    {"weed.venusflytrap.outCome[19].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[19].fightValueComparison), 1320},
    {"weed.venusflytrap.outCome[19].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[19].injureProbability), 1324},
    {"weed.venusflytrap.outCome[20].fightValueComparison", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[20].fightValueComparison), 1328},
    {"weed.venusflytrap.outCome[20].injureProbability", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, weed.venusflytrap.outCome[20].injureProbability), 1332},
    {"biteStrength", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifPlant_s, biteStrength), 1336},
    {"stingTexture", StatsScalar_e::kAid, 1, offsetof(statsAvatarBifPlant_s, stingTexture), 1344},
    {"tinkeredInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifPlant_s, tinkeredInTo), 1352},
};
inline constexpr StatsPart kStatsAvatarBifPlantPart{"statsAvatarBifPlant_s", sizeof(statsAvatarBifPlant_s), kStatsAvatarBifPlantMembers, kStatsAvatarBifPlantBases};

// statsAvatarBifTree_s
inline constexpr StatsBase kStatsAvatarBifTreeBases[] = {{"bifcommon", &kStatsAvatarBifCommonPart, offsetof(statsAvatarBifTree_s, bifcommon)}};
inline constexpr StatsMember kStatsAvatarBifTreeMembers[] = {
    {"waterMeter.waterLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.waterLevel), 928},
    {"waterMeter.waterOutRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.waterOutRate), 932},
    {"waterMeter.doseLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.doseLevel), 936},
    {"waterMeter.dryDeathLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryDeathLevel), 940},
    {"waterMeter.dryDeathWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryDeathWarningLevel), 944},
    {"waterMeter.dryLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryLevel), 948},
    {"waterMeter.dryWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryWarningLevel), 952},
    {"waterMeter.wetWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.wetWarningLevel), 956},
    {"waterMeter.wetLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.wetLevel), 960},
    {"waterMeter.wetDeathWarningLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.wetDeathWarningLevel), 964},
    {"waterMeter.wetDeathLevel", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, waterMeter.wetDeathLevel), 968},
    {"waterMeter.dryDeathWarningScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryDeathWarningScale), 972},
    {"waterMeter.dryScale", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, waterMeter.dryScale), 976},
    {"lifespan.bestPossibleGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.bestPossibleGrowthTime), 980},
    {"lifespan.standardGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.standardGrowthTime), 984},
    {"lifespan.oldAgeTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.oldAgeTime), 988},
    {"lifespan.dieTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.dieTime), 992},
    {"lifespan.deadTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.deadTime), 996},
    {"lifespan.excludedSurfaceTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, lifespan.excludedSurfaceTime), 1000},
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[0].displacementId), 1004},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[0].blendDuration), 1008},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[1].displacementId), 1012},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[1].blendDuration), 1016},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[2].displacementId), 1020},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[2].blendDuration), 1024},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[3].displacementId), 1028},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[3].blendDuration), 1032},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[4].displacementId), 1036},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[4].blendDuration), 1040},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[5].displacementId), 1044},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.reasonArray[5].blendDuration), 1048},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, colourDisp.warningTimer), 1052},
    {"startGrowingFXDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, startGrowingFXDuration), 1056},
    {"autoGrowthHeight", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, autoGrowthHeight), 1060},
    {"startsHappy", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, startsHappy), 1064},
    {"specAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarBifTree_s, specAid), 1072},
    {"pathObjectUpdateDelay", StatsScalar_e::kF32, 1, offsetof(statsAvatarBifTree_s, pathObjectUpdateDelay), 1080},
    {"produceTagDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, produceTagDb), 1084},
    {"isABush", StatsScalar_e::kI32, 1, offsetof(statsAvatarBifTree_s, isABush), 1088},
};
inline constexpr StatsPart kStatsAvatarBifTreePart{"statsAvatarBifTree_s", sizeof(statsAvatarBifTree_s), kStatsAvatarBifTreeMembers, kStatsAvatarBifTreeBases};

// statsAvatarBud_s
inline constexpr StatsBase kStatsAvatarBudBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarBud_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarBudMembers[] = {
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[0].displacementId), 840},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[0].blendDuration), 844},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[1].displacementId), 848},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[1].blendDuration), 852},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[2].displacementId), 856},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[2].blendDuration), 860},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[3].displacementId), 864},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[3].blendDuration), 868},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[4].displacementId), 872},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[4].blendDuration), 876},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[5].displacementId), 880},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.reasonArray[5].blendDuration), 884},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, colourDisp.warningTimer), 888},
    {"type", StatsScalar_e::kI32, 1, offsetof(statsAvatarBud_s, type), 892},
    {"restTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, restTime), 896},
    {"rotTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, rotTime), 900},
    {"sproutDelayDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, sproutDelayDuration), 904},
    {"damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarBud_s, damping), 908},
};
inline constexpr StatsPart kStatsAvatarBudPart{"statsAvatarBud_s", sizeof(statsAvatarBud_s), kStatsAvatarBudMembers, kStatsAvatarBudBases};

// statsAvatarCrate_s
inline constexpr StatsBase kStatsAvatarCrateBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarCrate_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarCrateMembers[] = {
    {"kind", StatsScalar_e::kI32, 1, offsetof(statsAvatarCrate_s, kind), 840},
};
inline constexpr StatsPart kStatsAvatarCratePart{"statsAvatarCrate_s", sizeof(statsAvatarCrate_s), kStatsAvatarCrateMembers, kStatsAvatarCrateBases};

// statsAvatarCursor_s
inline constexpr StatsBase kStatsAvatarCursorBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarCursor_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarCursorMembers[] = {
    {"texture.aid", StatsScalar_e::kAid, 1, offsetof(statsAvatarCursor_s, texture.aid), 840},
    {"texture.defaultSize", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, texture.defaultSize), 848},
    {"type", StatsScalar_e::kI32, 1, offsetof(statsAvatarCursor_s, type), 856},
    {"alpha.min", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, alpha.min), 860},
    {"alpha.max", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, alpha.max), 864},
    {"alpha.blendRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, alpha.blendRate), 868},
    {"rotRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, rotRate), 872},
    {"scaleRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, scaleRate), 876},
    {"sfxId", StatsScalar_e::kChar, 128, offsetof(statsAvatarCursor_s, sfxId), 880},
    {"emitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarCursor_s, emitterAid), 1008},
    {"height.defaultHeight", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, height.defaultHeight), 1016},
    {"height.rate", StatsScalar_e::kF32, 1, offsetof(statsAvatarCursor_s, height.rate), 1020},
    {"appearanceAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarCursor_s, appearanceAid), 1024},
};
inline constexpr StatsPart kStatsAvatarCursorPart{"statsAvatarCursor_s", sizeof(statsAvatarCursor_s), kStatsAvatarCursorMembers, kStatsAvatarCursorBases};

// statsAvatarEgg_s
inline constexpr StatsBase kStatsAvatarEggBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarEgg_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarEggMembers[] = {
    {"hatch.time", StatsScalar_e::kF32, 1, offsetof(statsAvatarEgg_s, hatch.time), 840},
    {"hatch.noAutoHatch", StatsScalar_e::kI32, 1, offsetof(statsAvatarEgg_s, hatch.noAutoHatch), 844},
    {"hatch.cantBeSmashed", StatsScalar_e::kI32, 1, offsetof(statsAvatarEgg_s, hatch.cantBeSmashed), 848},
    {"produceDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarEgg_s, produceDb), 852},
    {"specialProduceDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarEgg_s, specialProduceDb), 856},
    {"specialProduceProb", StatsScalar_e::kF32, 1, offsetof(statsAvatarEgg_s, specialProduceProb), 860},
    {"specialProduceIdleTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarEgg_s, specialProduceIdleTime), 864},
    {"hasProduceTextureChange", StatsScalar_e::kI32, 1, offsetof(statsAvatarEgg_s, hasProduceTextureChange), 868},
};
inline constexpr StatsPart kStatsAvatarEggPart{"statsAvatarEgg_s", sizeof(statsAvatarEgg_s), kStatsAvatarEggMembers, kStatsAvatarEggBases};

// statsAvatarFence_s
inline constexpr StatsBase kStatsAvatarFenceBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarFence_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarFenceMembers[] = {
    {"isFixed", StatsScalar_e::kI32, 1, offsetof(statsAvatarFence_s, isFixed), 840},
    {"isAGate", StatsScalar_e::kI32, 1, offsetof(statsAvatarFence_s, isAGate), 844},
};
inline constexpr StatsPart kStatsAvatarFencePart{"statsAvatarFence_s", sizeof(statsAvatarFence_s), kStatsAvatarFenceMembers, kStatsAvatarFenceBases};

// statsAvatarFertiliser_s
inline constexpr StatsBase kStatsAvatarFertiliserBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarFertiliser_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarFertiliserMembers[] = {
    {"pourMoveSpeed", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliser_s, pourMoveSpeed), 840},
    {"pourSpeed", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliser_s, pourSpeed), 844},
    {"fertiliserEffectMask", StatsScalar_e::kU32, 1, offsetof(statsAvatarFertiliser_s, fertiliserEffectMask), 848},
    {"catalystMask", StatsScalar_e::kU32, 1, offsetof(statsAvatarFertiliser_s, catalystMask), 852},
    {"switchId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFertiliser_s, switchId), 856},
    {"colour", StatsScalar_e::kI32, 1, offsetof(statsAvatarFertiliser_s, colour), 860},
};
inline constexpr StatsPart kStatsAvatarFertiliserPart{"statsAvatarFertiliser_s", sizeof(statsAvatarFertiliser_s), kStatsAvatarFertiliserMembers, kStatsAvatarFertiliserBases};

// statsAvatarFertiliserPile_s
inline constexpr StatsBase kStatsAvatarFertiliserPileBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarFertiliserPile_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarFertiliserPileMembers[] = {
    {"fertiliserToolLevel", StatsScalar_e::kI32, 1, offsetof(statsAvatarFertiliserPile_s, fertiliserToolLevel), 840},
    {"colourDisp", StatsScalar_e::kI32, 1, offsetof(statsAvatarFertiliserPile_s, colourDisp), 844},
    {"lifeDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliserPile_s, lifeDuration), 848},
    {"rotBlendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliserPile_s, rotBlendDuration), 852},
    {"rotDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliserPile_s, rotDuration), 856},
    {"fadeDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFertiliserPile_s, fadeDuration), 860},
};
inline constexpr StatsPart kStatsAvatarFertiliserPilePart{"statsAvatarFertiliserPile_s", sizeof(statsAvatarFertiliserPile_s), kStatsAvatarFertiliserPileMembers, kStatsAvatarFertiliserPileBases};

// statsAvatarFlowerHead_s
inline constexpr StatsBase kStatsAvatarFlowerHeadBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarFlowerHead_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarFlowerHeadMembers[] = {
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[0].displacementId), 840},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[0].blendDuration), 844},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[1].displacementId), 848},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[1].blendDuration), 852},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[2].displacementId), 856},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[2].blendDuration), 860},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[3].displacementId), 864},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[3].blendDuration), 868},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[4].displacementId), 872},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[4].blendDuration), 876},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[5].displacementId), 880},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.reasonArray[5].blendDuration), 884},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, colourDisp.warningTimer), 888},
    {"restTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, restTimer), 892},
    {"fadeTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, fadeTimer), 896},
    {"damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarFlowerHead_s, damping), 900},
    {"tinkeredInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarFlowerHead_s, tinkeredInTo), 904},
};
inline constexpr StatsPart kStatsAvatarFlowerHeadPart{"statsAvatarFlowerHead_s", sizeof(statsAvatarFlowerHead_s), kStatsAvatarFlowerHeadMembers, kStatsAvatarFlowerHeadBases};

// statsAvatarFruit_s
inline constexpr StatsBase kStatsAvatarFruitBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarFruit_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarFruitMembers[] = {
    {"doesntDrop", StatsScalar_e::kI32, 1, offsetof(statsAvatarFruit_s, doesntDrop), 840},
    {"timers.matureTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.matureTime), 844},
    {"timers.matureVariation.x", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.matureVariation.x), 848},
    {"timers.matureVariation.y", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.matureVariation.y), 852},
    {"timers.standTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.standTime), 856},
    {"timers.rotTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.rotTime), 860},
    {"timers.dieTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.dieTime), 864},
    {"timers.ripenTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.ripenTime), 868},
    {"timers.rottingTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, timers.rottingTime), 872},
    {"velocityScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, velocityScale), 876},
    {"oldAgeScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, oldAgeScale), 880},
    {"tinkeredInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarFruit_s, tinkeredInTo), 884},
    {"acidBreathInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarFruit_s, acidBreathInTo), 888},
    {"damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarFruit_s, damping), 892},
};
inline constexpr StatsPart kStatsAvatarFruitPart{"statsAvatarFruit_s", sizeof(statsAvatarFruit_s), kStatsAvatarFruitMembers, kStatsAvatarFruitBases};

// statsAvatarHome_s
inline constexpr StatsBase kStatsAvatarHomeBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarHome_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarHomeMembers[] = {
    {"soilSkirtRadius", StatsScalar_e::kF32, 1, offsetof(statsAvatarHome_s, soilSkirtRadius), 840},
    {"bedding.beds", StatsScalar_e::kI32, 1, offsetof(statsAvatarHome_s, bedding.beds), 844},
    {"viewInteriorAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarHome_s, viewInteriorAid), 848},
    {"usersAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarHome_s, usersAid), 856},
    {"locatorEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarHome_s, locatorEmitterAid), 864},
    {"produceShed.produceFlyEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarHome_s, produceShed.produceFlyEmitterAid), 872},
    {"produceShed.produceHitEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarHome_s, produceShed.produceHitEmitterAid), 880},
    {"produceShed.initialVelocity", StatsScalar_e::kF32, 1, offsetof(statsAvatarHome_s, produceShed.initialVelocity), 888},
    {"produceShed.maxFXHeight", StatsScalar_e::kF32, 1, offsetof(statsAvatarHome_s, produceShed.maxFXHeight), 892},
    {"interiorAudioCue", StatsScalar_e::kU32, 1, offsetof(statsAvatarHome_s, interiorAudioCue), 896},
};
inline constexpr StatsPart kStatsAvatarHomePart{"statsAvatarHome_s", sizeof(statsAvatarHome_s), kStatsAvatarHomeMembers, kStatsAvatarHomeBases};

// statsAvatarHouseBlock_s
inline constexpr StatsBase kStatsAvatarHouseBlockBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarHouseBlock_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarHouseBlockMembers[] = {
    {"buildingTime", StatsScalar_e::kI32, 1, offsetof(statsAvatarHouseBlock_s, buildingTime), 840},
    {"switchMask", StatsScalar_e::kU32, 1, offsetof(statsAvatarHouseBlock_s, switchMask), 844},
    {"shift.x", StatsScalar_e::kF32, 1, offsetof(statsAvatarHouseBlock_s, shift.x), 848},
    {"shift.y", StatsScalar_e::kF32, 1, offsetof(statsAvatarHouseBlock_s, shift.y), 852},
    {"shift.z", StatsScalar_e::kF32, 1, offsetof(statsAvatarHouseBlock_s, shift.z), 856},
    {"yaw", StatsScalar_e::kF32, 1, offsetof(statsAvatarHouseBlock_s, yaw), 860},
    {"specialBuilding", StatsScalar_e::kI32, 1, offsetof(statsAvatarHouseBlock_s, specialBuilding), 864},
};
inline constexpr StatsPart kStatsAvatarHouseBlockPart{"statsAvatarHouseBlock_s", sizeof(statsAvatarHouseBlock_s), kStatsAvatarHouseBlockMembers, kStatsAvatarHouseBlockBases};

// statsAvatarLifeSweet_s
inline constexpr StatsBase kStatsAvatarLifeSweetBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarLifeSweet_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarLifeSweetMembers[] = {
    {"sweetStats.healthyTimePeriod", StatsScalar_e::kF32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.healthyTimePeriod), 840},
    {"sweetStats.rottenTimePeriod", StatsScalar_e::kF32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.rottenTimePeriod), 844},
    {"sweetStats.hiddenFromAiTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.hiddenFromAiTime), 848},
    {"sweetStats.damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.damping), 852},
    {"sweetStats.useFX", StatsScalar_e::kI32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.useFX), 856},
    {"sweetStats.sweetFX", StatsScalar_e::kChar, 128, offsetof(statsAvatarLifeSweet_s, sweetStats.sweetFX), 860},
    {"sweetStats.sweetCue", StatsScalar_e::kChar, 128, offsetof(statsAvatarLifeSweet_s, sweetStats.sweetCue), 988},
    {"sweetStats.hasBadSmell", StatsScalar_e::kI32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.hasBadSmell), 1116},
    {"sweetStats.badSmellRange", StatsScalar_e::kF32, 1, offsetof(statsAvatarLifeSweet_s, sweetStats.badSmellRange), 1120},
    {"priceIncrease.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarLifeSweet_s, priceIncrease.effectValue), 1124},
    {"priceIncrease.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarLifeSweet_s, priceIncrease.effectPests), 1128},
};
inline constexpr StatsPart kStatsAvatarLifeSweetPart{"statsAvatarLifeSweet_s", sizeof(statsAvatarLifeSweet_s), kStatsAvatarLifeSweetMembers, kStatsAvatarLifeSweetBases};

// statsAvatarMoney_s
inline constexpr StatsBase kStatsAvatarMoneyBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarMoney_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarMoneyMembers[] = {
    {"credits", StatsScalar_e::kU32, 1, offsetof(statsAvatarMoney_s, credits), 840},
};
inline constexpr StatsPart kStatsAvatarMoneyPart{"statsAvatarMoney_s", sizeof(statsAvatarMoney_s), kStatsAvatarMoneyMembers, kStatsAvatarMoneyBases};

// statsAvatarPacket_s
inline constexpr StatsBase kStatsAvatarPacketBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarPacket_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarPacketMembers[] = {
    {"contentsTagDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarPacket_s, contentsTagDb), 840},
    {"uses", StatsScalar_e::kI32, 1, offsetof(statsAvatarPacket_s, uses), 844},
};
inline constexpr StatsPart kStatsAvatarPacketPart{"statsAvatarPacket_s", sizeof(statsAvatarPacket_s), kStatsAvatarPacketMembers, kStatsAvatarPacketBases};

// statsAvatarProduce_s
inline constexpr StatsBase kStatsAvatarProduceBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarProduce_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarProduceMembers[] = {
    {"tinkeredInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarProduce_s, tinkeredInTo), 840},
    {"canBeSquashed", StatsScalar_e::kI32, 1, offsetof(statsAvatarProduce_s, canBeSquashed), 844},
};
inline constexpr StatsPart kStatsAvatarProducePart{"statsAvatarProduce_s", sizeof(statsAvatarProduce_s), kStatsAvatarProduceMembers, kStatsAvatarProduceBases};

// statsAvatarProjectile_s
inline constexpr StatsBase kStatsAvatarProjectileBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarProjectile_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarProjectileMembers[] = {
    {"particleEmitter", StatsScalar_e::kAid, 1, offsetof(statsAvatarProjectile_s, particleEmitter), 840},
    {"hitflashEmitter", StatsScalar_e::kAid, 1, offsetof(statsAvatarProjectile_s, hitflashEmitter), 848},
    {"tailEffectScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, tailEffectScale), 856},
    {"hitFlashEffectScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, hitFlashEffectScale), 860},
    {"projectileHitSfx", StatsScalar_e::kU32, 1, offsetof(statsAvatarProjectile_s, projectileHitSfx), 864},
    {"projectileMovementSfx", StatsScalar_e::kU32, 1, offsetof(statsAvatarProjectile_s, projectileMovementSfx), 868},
    {"explodeProjectileId", StatsScalar_e::kI32, 1, offsetof(statsAvatarProjectile_s, explodeProjectileId), 872},
    {"fadeOutTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, fadeOutTime), 876},
    {"projectileRotationSpeed.p", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, projectileRotationSpeed.p), 880},
    {"projectileRotationSpeed.y", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, projectileRotationSpeed.y), 884},
    {"projectileRotationSpeed.r", StatsScalar_e::kF32, 1, offsetof(statsAvatarProjectile_s, projectileRotationSpeed.r), 888},
};
inline constexpr StatsPart kStatsAvatarProjectilePart{"statsAvatarProjectile_s", sizeof(statsAvatarProjectile_s), kStatsAvatarProjectileMembers, kStatsAvatarProjectileBases};

// statsAvatarProp_s
inline constexpr StatsBase kStatsAvatarPropBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarProp_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarPropMembers[] = {
    {"_whenOn.canWard", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, _whenOn.canWard), 840},
    {"_whenOn.wardAwayAnimalTag", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, _whenOn.wardAwayAnimalTag), 844},
    {"_whenOn.canBeRepositioned", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, _whenOn.canBeRepositioned), 848},
    {"lifespanExtendFactor", StatsScalar_e::kF32, 1, offsetof(statsAvatarProp_s, lifespanExtendFactor), 852},
    {"isGardenJunk", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, isGardenJunk), 856},
    {"isTotemPiece", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, isTotemPiece), 860},
    {"perimeterStone.risingVelocity", StatsScalar_e::kF32, 1, offsetof(statsAvatarProp_s, perimeterStone.risingVelocity), 864},
    {"perimeterStone.appearingEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarProp_s, perimeterStone.appearingEmitterAid), 872},
    {"perimeterStone.movingEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarProp_s, perimeterStone.movingEmitterAid), 880},
    {"globalEffects.effectsMask", StatsScalar_e::kU32, 1, offsetof(statsAvatarProp_s, globalEffects.effectsMask), 888},
    {"canBurn", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, canBurn), 892},
    {"canSwitchOnOff", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, canSwitchOnOff), 896},
    {"isWeatherController", StatsScalar_e::kI32, 1, offsetof(statsAvatarProp_s, isWeatherController), 900},
    {"locatorEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarProp_s, locatorEmitterAid), 904},
    {"sparkEmitterAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarProp_s, sparkEmitterAid), 912},
    {"introPip", StatsScalar_e::kAid, 1, offsetof(statsAvatarProp_s, introPip), 920},
};
inline constexpr StatsPart kStatsAvatarPropPart{"statsAvatarProp_s", sizeof(statsAvatarProp_s), kStatsAvatarPropMembers, kStatsAvatarPropBases};

// statsAvatarSeed_s
inline constexpr StatsBase kStatsAvatarSeedBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSeed_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSeedMembers[] = {
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[0].displacementId), 840},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[0].blendDuration), 844},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[1].displacementId), 848},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[1].blendDuration), 852},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[2].displacementId), 856},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[2].blendDuration), 860},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[3].displacementId), 864},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[3].blendDuration), 868},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[4].displacementId), 872},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[4].blendDuration), 876},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[5].displacementId), 880},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.reasonArray[5].blendDuration), 884},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, colourDisp.warningTimer), 888},
    {"produceDb", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, produceDb), 892},
    {"isWeed", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, isWeed), 896},
    {"selfSeed", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, selfSeed), 900},
    {"timers.stand", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, timers.stand), 904},
    {"timers.plant", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, timers.plant), 908},
    {"timers.rot", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, timers.rot), 912},
    {"timers.die", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, timers.die), 916},
    {"preferredSurfaces", StatsScalar_e::kU32, 1, offsetof(statsAvatarSeed_s, preferredSurfaces), 920},
    {"exclusionRadiusScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, exclusionRadiusScale), 924},
    {"maxNumTrgPosToLookFor", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, maxNumTrgPosToLookFor), 928},
    {"playerPoints", StatsScalar_e::kU32, 1, offsetof(statsAvatarSeed_s, playerPoints), 932},
    {"oldAgeScale", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, oldAgeScale), 936},
    {"damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeed_s, damping), 940},
    {"weed.specialAbility", StatsScalar_e::kI32, 1, offsetof(statsAvatarSeed_s, weed.specialAbility), 944},
};
inline constexpr StatsPart kStatsAvatarSeedPart{"statsAvatarSeed_s", sizeof(statsAvatarSeed_s), kStatsAvatarSeedMembers, kStatsAvatarSeedBases};

// statsAvatarSeedHole_s
inline constexpr StatsBase kStatsAvatarSeedHoleBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSeedHole_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSeedHoleMembers[] = {
    {"fxTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeedHole_s, fxTimer), 840},
    {"delayTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarSeedHole_s, delayTimer), 844},
    {"golfHoleWonAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarSeedHole_s, golfHoleWonAid), 848},
};
inline constexpr StatsPart kStatsAvatarSeedHolePart{"statsAvatarSeedHole_s", sizeof(statsAvatarSeedHole_s), kStatsAvatarSeedHoleMembers, kStatsAvatarSeedHoleBases};

// statsAvatarShopKeeper_s
inline constexpr StatsBase kStatsAvatarShopKeeperBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarShopKeeper_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarShopKeeperMembers[] = {
    {"gossipFilter", StatsScalar_e::kChar, 128, offsetof(statsAvatarShopKeeper_s, gossipFilter), 840},
    {"speechPhraseFilter", StatsScalar_e::kChar, 128, offsetof(statsAvatarShopKeeper_s, speechPhraseFilter), 968},
    {"shopReqsLoctext", StatsScalar_e::kAid, 1, offsetof(statsAvatarShopKeeper_s, shopReqsLoctext), 1096},
    {"introCutsceneId", StatsScalar_e::kAid, 1, offsetof(statsAvatarShopKeeper_s, introCutsceneId), 1104},
    {"introCueId", StatsScalar_e::kChar, 128, offsetof(statsAvatarShopKeeper_s, introCueId), 1112},
};
inline constexpr StatsPart kStatsAvatarShopKeeperPart{"statsAvatarShopKeeper_s", sizeof(statsAvatarShopKeeper_s), kStatsAvatarShopKeeperMembers, kStatsAvatarShopKeeperBases};

// statsAvatarSlotMachine_s
inline constexpr StatsBase kStatsAvatarSlotMachineBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSlotMachine_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSlotMachineMembers[] = {
    {"shopType", StatsScalar_e::kI32, 1, offsetof(statsAvatarSlotMachine_s, shopType), 840},
};
inline constexpr StatsPart kStatsAvatarSlotMachinePart{"statsAvatarSlotMachine_s", sizeof(statsAvatarSlotMachine_s), kStatsAvatarSlotMachineMembers, kStatsAvatarSlotMachineBases};

// statsAvatarSpade_s
inline constexpr StatsBase kStatsAvatarSpadeBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSpade_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSpadeMembers[] = {
    {"pondHole.depth", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, pondHole.depth), 840},
    {"pondHole.radius", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, pondHole.radius), 844},
    {"seedHole.depth", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, seedHole.depth), 848},
    {"seedHole.radius", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, seedHole.radius), 852},
    {"seedHole.preferredSurfaces", StatsScalar_e::kU32, 1, offsetof(statsAvatarSpade_s, seedHole.preferredSurfaces), 856},
    {"hitHoldDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, hitHoldDuration), 860},
    {"multiSpankMoveSpeed", StatsScalar_e::kF32, 1, offsetof(statsAvatarSpade_s, multiSpankMoveSpeed), 864},
};
inline constexpr StatsPart kStatsAvatarSpadePart{"statsAvatarSpade_s", sizeof(statsAvatarSpade_s), kStatsAvatarSpadeMembers, kStatsAvatarSpadeBases};

// statsAvatarSpadePart_s
inline constexpr StatsBase kStatsAvatarSpadePartBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSpadePart_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSpadePartMembers[] = {
    {"type", StatsScalar_e::kI32, 1, offsetof(statsAvatarSpadePart_s, type), 840},
    {"level", StatsScalar_e::kU32, 1, offsetof(statsAvatarSpadePart_s, level), 844},
    {"attachToLocator", StatsScalar_e::kI32, 1, offsetof(statsAvatarSpadePart_s, attachToLocator), 848},
};
inline constexpr StatsPart kStatsAvatarSpadePartPart{"statsAvatarSpadePart_s", sizeof(statsAvatarSpadePart_s), kStatsAvatarSpadePartMembers, kStatsAvatarSpadePartBases};

// statsAvatarSurface_s
inline constexpr StatsBase kStatsAvatarSurfaceBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSurface_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSurfaceMembers[] = {
    {"texture", StatsScalar_e::kAid, 1, offsetof(statsAvatarSurface_s, texture), 840},
};
inline constexpr StatsPart kStatsAvatarSurfacePart{"statsAvatarSurface_s", sizeof(statsAvatarSurface_s), kStatsAvatarSurfaceMembers, kStatsAvatarSurfaceBases};

// statsAvatarSweet_s
inline constexpr StatsBase kStatsAvatarSweetBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSweet_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSweetMembers[] = {
    {"sweetStats.healthyTimePeriod", StatsScalar_e::kF32, 1, offsetof(statsAvatarSweet_s, sweetStats.healthyTimePeriod), 840},
    {"sweetStats.rottenTimePeriod", StatsScalar_e::kF32, 1, offsetof(statsAvatarSweet_s, sweetStats.rottenTimePeriod), 844},
    {"sweetStats.hiddenFromAiTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarSweet_s, sweetStats.hiddenFromAiTime), 848},
    {"sweetStats.damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarSweet_s, sweetStats.damping), 852},
    {"sweetStats.useFX", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sweetStats.useFX), 856},
    {"sweetStats.sweetFX", StatsScalar_e::kChar, 128, offsetof(statsAvatarSweet_s, sweetStats.sweetFX), 860},
    {"sweetStats.sweetCue", StatsScalar_e::kChar, 128, offsetof(statsAvatarSweet_s, sweetStats.sweetCue), 988},
    {"sweetStats.hasBadSmell", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sweetStats.hasBadSmell), 1116},
    {"sweetStats.badSmellRange", StatsScalar_e::kF32, 1, offsetof(statsAvatarSweet_s, sweetStats.badSmellRange), 1120},
    {"dizzy.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, dizzy.effectValue), 1124},
    {"dizzy.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, dizzy.effectNonPests), 1128},
    {"dizzy.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, dizzy.effectPests), 1132},
    {"sick.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sick.effectValue), 1136},
    {"sick.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sick.effectNonPests), 1140},
    {"sick.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sick.effectPests), 1144},
    {"poison.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, poison.effectValue), 1148},
    {"poison.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, poison.effectNonPests), 1152},
    {"poison.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, poison.effectPests), 1156},
    {"angry.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, angry.effectValue), 1160},
    {"angry.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, angry.effectNonPests), 1164},
    {"angry.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, angry.effectPests), 1168},
    {"scared.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, scared.effectValue), 1172},
    {"scared.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, scared.effectNonPests), 1176},
    {"scared.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, scared.effectPests), 1180},
    {"cheered.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, cheered.effectValue), 1184},
    {"cheered.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, cheered.effectNonPests), 1188},
    {"cheered.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, cheered.effectPests), 1192},
    {"whacked.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, whacked.effectValue), 1196},
    {"whacked.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, whacked.effectNonPests), 1200},
    {"whacked.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, whacked.effectPests), 1204},
    {"becomeResident.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeResident.effectValue), 1208},
    {"becomeResident.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeResident.effectNonPests), 1212},
    {"becomeResident.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeResident.effectPests), 1216},
    {"becomeNonResident.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeNonResident.effectValue), 1220},
    {"becomeNonResident.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeNonResident.effectNonPests), 1224},
    {"becomeNonResident.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeNonResident.effectPests), 1228},
    {"growUp.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, growUp.effectValue), 1232},
    {"growUp.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, growUp.effectNonPests), 1236},
    {"growUp.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, growUp.effectPests), 1240},
    {"becomeYoung.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeYoung.effectValue), 1244},
    {"becomeYoung.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeYoung.effectNonPests), 1248},
    {"becomeYoung.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, becomeYoung.effectPests), 1252},
    {"explode.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, explode.effectValue), 1256},
    {"explode.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, explode.effectNonPests), 1260},
    {"explode.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, explode.effectPests), 1264},
    {"sleep.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sleep.effectValue), 1268},
    {"sleep.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sleep.effectNonPests), 1272},
    {"sleep.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, sleep.effectPests), 1276},
    {"eat.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, eat.effectValue), 1280},
    {"eat.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, eat.effectNonPests), 1284},
    {"eat.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, eat.effectPests), 1288},
    {"makeExit.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, makeExit.effectValue), 1292},
    {"makeExit.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, makeExit.effectNonPests), 1296},
    {"makeExit.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, makeExit.effectPests), 1300},
    {"happyMeterEventId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, happyMeterEventId), 1304},
    {"priceIncrease.effectValue", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, priceIncrease.effectValue), 1308},
    {"priceIncrease.effectNonPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, priceIncrease.effectNonPests), 1312},
    {"priceIncrease.effectPests", StatsScalar_e::kI32, 1, offsetof(statsAvatarSweet_s, priceIncrease.effectPests), 1316},
};
inline constexpr StatsPart kStatsAvatarSweetPart{"statsAvatarSweet_s", sizeof(statsAvatarSweet_s), kStatsAvatarSweetMembers, kStatsAvatarSweetBases};

// statsAvatarVegetable_s
inline constexpr StatsBase kStatsAvatarVegetableBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarVegetable_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarVegetableMembers[] = {
    {"colourDisp.reasonArray[0].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[0].displacementId), 840},
    {"colourDisp.reasonArray[0].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[0].blendDuration), 844},
    {"colourDisp.reasonArray[1].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[1].displacementId), 848},
    {"colourDisp.reasonArray[1].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[1].blendDuration), 852},
    {"colourDisp.reasonArray[2].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[2].displacementId), 856},
    {"colourDisp.reasonArray[2].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[2].blendDuration), 860},
    {"colourDisp.reasonArray[3].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[3].displacementId), 864},
    {"colourDisp.reasonArray[3].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[3].blendDuration), 868},
    {"colourDisp.reasonArray[4].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[4].displacementId), 872},
    {"colourDisp.reasonArray[4].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[4].blendDuration), 876},
    {"colourDisp.reasonArray[5].displacementId", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[5].displacementId), 880},
    {"colourDisp.reasonArray[5].blendDuration", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.reasonArray[5].blendDuration), 884},
    {"colourDisp.warningTimer", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, colourDisp.warningTimer), 888},
    {"lifespan.bestPossibleGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.bestPossibleGrowthTime), 892},
    {"lifespan.standardGrowthTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.standardGrowthTime), 896},
    {"lifespan.oldAgeTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.oldAgeTime), 900},
    {"lifespan.dieTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.dieTime), 904},
    {"lifespan.deadTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.deadTime), 908},
    {"lifespan.excludedSurfaceTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, lifespan.excludedSurfaceTime), 912},
    {"hasAStem", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, hasAStem), 916},
    {"fadeDelay", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, fadeDelay), 920},
    {"tinkeredInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, tinkeredInTo), 924},
    {"acidBreathInTo", StatsScalar_e::kI32, 1, offsetof(statsAvatarVegetable_s, acidBreathInTo), 928},
    {"damping", StatsScalar_e::kF32, 1, offsetof(statsAvatarVegetable_s, damping), 932},
};
inline constexpr StatsPart kStatsAvatarVegetablePart{"statsAvatarVegetable_s", sizeof(statsAvatarVegetable_s), kStatsAvatarVegetableMembers, kStatsAvatarVegetableBases};

// statsAvatarWateringCan_s
inline constexpr StatsBase kStatsAvatarWateringCanBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarWateringCan_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarWateringCanMembers[] = {
    {"pourMoveSpeed", StatsScalar_e::kF32, 1, offsetof(statsAvatarWateringCan_s, pourMoveSpeed), 840},
    {"pourSpeed", StatsScalar_e::kF32, 1, offsetof(statsAvatarWateringCan_s, pourSpeed), 844},
    {"pourPause", StatsScalar_e::kF32, 1, offsetof(statsAvatarWateringCan_s, pourPause), 848},
    {"refillRate", StatsScalar_e::kF32, 1, offsetof(statsAvatarWateringCan_s, refillRate), 852},
    {"numDoses", StatsScalar_e::kU32, 1, offsetof(statsAvatarWateringCan_s, numDoses), 856},
    {"infiniteWater", StatsScalar_e::kI32, 1, offsetof(statsAvatarWateringCan_s, infiniteWater), 860},
    {"doseType", StatsScalar_e::kI32, 1, offsetof(statsAvatarWateringCan_s, doseType), 864},
};
inline constexpr StatsPart kStatsAvatarWateringCanPart{"statsAvatarWateringCan_s", sizeof(statsAvatarWateringCan_s), kStatsAvatarWateringCanMembers, kStatsAvatarWateringCanBases};

// statsAvatarBag_s
inline constexpr StatsBase kStatsAvatarBagBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarBag_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarBagMembers[] = {
    {"contentsClass", StatsScalar_e::kI32, 1, offsetof(statsAvatarBag_s, contentsClass), 840},
    {"contentsGroup", StatsScalar_e::kAid, 1, offsetof(statsAvatarBag_s, contentsGroup), 848},
    {"toolLevel", StatsScalar_e::kU32, 1, offsetof(statsAvatarBag_s, toolLevel), 856},
    {"ringParams.height", StatsScalar_e::kF32, 1, offsetof(statsAvatarBag_s, ringParams.height), 860},
};
inline constexpr StatsPart kStatsAvatarBagPart{"statsAvatarBag_s", sizeof(statsAvatarBag_s), kStatsAvatarBagMembers, kStatsAvatarBagBases};

// statsAvatarSignpost_s
inline constexpr StatsBase kStatsAvatarSignpostBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarSignpost_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarSignpostMembers[] = {
    {"xuiScene.entry.type", StatsScalar_e::kI32, 1, offsetof(statsAvatarSignpost_s, xuiScene.entry.type), 840},
    {"xuiScene.sizeOf", StatsScalar_e::kU32, 1, offsetof(statsAvatarSignpost_s, xuiScene.sizeOf), 844},
    {"xuiScene.scene", StatsScalar_e::kChar, 256, offsetof(statsAvatarSignpost_s, xuiScene.scene), 848},
    {"subGardenScriptAid", StatsScalar_e::kAid, 1, offsetof(statsAvatarSignpost_s, subGardenScriptAid), 1104},
    {"threadId", StatsScalar_e::kI32, 1, offsetof(statsAvatarSignpost_s, threadId), 1112},
    {"playsDefaultAnim", StatsScalar_e::kI32, 1, offsetof(statsAvatarSignpost_s, playsDefaultAnim), 1116},
    {"texture", StatsScalar_e::kAid, 1, offsetof(statsAvatarSignpost_s, texture), 1120},
    {"textureOverride", StatsScalar_e::kChar, 32, offsetof(statsAvatarSignpost_s, textureOverride), 1128},
};
inline constexpr StatsPart kStatsAvatarSignpostPart{"statsAvatarSignpost_s", sizeof(statsAvatarSignpost_s), kStatsAvatarSignpostMembers, kStatsAvatarSignpostBases};

// statsAvatarToy_s
inline constexpr StatsBase kStatsAvatarToyBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarToy_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarToyMembers[] = {
    {"kind", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, kind), 840},
    {"hasActions", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, hasActions), 844},
    {"canBeSquashed", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, canBeSquashed), 848},
    {"snapsToSurface", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, snapsToSurface), 852},
    {"maxUserSize", StatsScalar_e::kU8, 1, offsetof(statsAvatarToy_s, maxUserSize), 856},
    {"squashSize", StatsScalar_e::kU8, 1, offsetof(statsAvatarToy_s, squashSize), 857},
    {"speeds.base", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, speeds.base), 864},
    {"speeds.lowest", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, speeds.lowest), 868},
    {"speeds.highest", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, speeds.highest), 872},
    {"speeds.riderShare", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, speeds.riderShare), 876},
    {"speeds.gardenValueTop", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, speeds.gardenValueTop), 880},
    {"engineCue", StatsScalar_e::kU32, 1, offsetof(statsAvatarToy_s, engineCue), 884},
    {"makesSweets", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, makesSweets), 888},
    {"sweetPickUpFx", StatsScalar_e::kAid, 1, offsetof(statsAvatarToy_s, sweetPickUpFx), 896},
    {"sweetDropFx", StatsScalar_e::kAid, 1, offsetof(statsAvatarToy_s, sweetDropFx), 904},
    {"sweetTag", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, sweetTag), 912},
    {"sweetTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarToy_s, sweetTime), 916},
    {"pinatasReact", StatsScalar_e::kI32, 1, offsetof(statsAvatarToy_s, pinatasReact), 920},
    {"reactTurns", StatsScalar_e::kU8, 1, offsetof(statsAvatarToy_s, reactTurns), 924},
    {"podValue", StatsScalar_e::kU32, 1, offsetof(statsAvatarToy_s, podValue), 928},
};
inline constexpr StatsPart kStatsAvatarToyPart{"statsAvatarToy_s", sizeof(statsAvatarToy_s), kStatsAvatarToyMembers, kStatsAvatarToyBases};

// statsAvatarTrap_s
inline constexpr StatsBase kStatsAvatarTrapBases[] = {{"avatarCommon", &kStatsAvatarCommonPart, offsetof(statsAvatarTrap_s, avatarCommon)}};
inline constexpr StatsMember kStatsAvatarTrapMembers[] = {
    {"wibbleTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarTrap_s, wibbleTime), 840},
    {"wobbleTime", StatsScalar_e::kF32, 1, offsetof(statsAvatarTrap_s, wobbleTime), 844},
};
inline constexpr StatsPart kStatsAvatarTrapPart{"statsAvatarTrap_s", sizeof(statsAvatarTrap_s), kStatsAvatarTrapMembers, kStatsAvatarTrapBases};

inline constexpr StatsKind kStatsKinds[] = {
    {"actor_animal", &kStatsActorAnimalPart},
    {"actor_helper", &kStatsActorHelperPart},
    {"avatar_accessory", &kStatsAvatarAccessoryPart},
    {"avatar_bifplant", &kStatsAvatarBifPlantPart},
    {"avatar_biftree", &kStatsAvatarBifTreePart},
    {"avatar_bud", &kStatsAvatarBudPart},
    {"avatar_contract", &kStatsAvatarCommonPart},
    {"avatar_crate", &kStatsAvatarCratePart},
    {"avatar_cursor", &kStatsAvatarCursorPart},
    {"avatar_egg", &kStatsAvatarEggPart},
    {"avatar_fence", &kStatsAvatarFencePart},
    {"avatar_fertiliser", &kStatsAvatarFertiliserPart},
    {"avatar_fertiliserpile", &kStatsAvatarFertiliserPilePart},
    {"avatar_flowerhead", &kStatsAvatarFlowerHeadPart},
    {"avatar_fruit", &kStatsAvatarFruitPart},
    {"avatar_home", &kStatsAvatarHomePart},
    {"avatar_houseblock", &kStatsAvatarHouseBlockPart},
    {"avatar_journal", &kStatsAvatarCommonPart},
    {"avatar_lifesweet", &kStatsAvatarLifeSweetPart},
    {"avatar_money", &kStatsAvatarMoneyPart},
    {"avatar_packet", &kStatsAvatarPacketPart},
    {"avatar_paving", &kStatsAvatarCommonPart},
    {"avatar_produce", &kStatsAvatarProducePart},
    {"avatar_projectile", &kStatsAvatarProjectilePart},
    {"avatar_prop", &kStatsAvatarPropPart},
    {"avatar_seed", &kStatsAvatarSeedPart},
    {"avatar_seedhole", &kStatsAvatarSeedHolePart},
    {"avatar_shopkeeper", &kStatsAvatarShopKeeperPart},
    {"avatar_slotmachine", &kStatsAvatarSlotMachinePart},
    {"avatar_spade", &kStatsAvatarSpadePart},
    {"avatar_spadepart", &kStatsAvatarSpadePartPart},
    {"avatar_surface", &kStatsAvatarSurfacePart},
    {"avatar_sweet", &kStatsAvatarSweetPart},
    {"avatar_vegetable", &kStatsAvatarVegetablePart},
    {"avatar_wateringcan", &kStatsAvatarWateringCanPart},
    {"avatar_zzbag", &kStatsAvatarBagPart},
    {"avatar_zzbouncerboard", &kStatsAvatarCommonPart},
    {"avatar_zzsignpost", &kStatsAvatarSignpostPart},
    {"avatar_zzstore", &kStatsAvatarCommonPart},
    {"avatar_zztoy", &kStatsAvatarToyPart},
    {"avatar_zztrap", &kStatsAvatarTrapPart},
    {"avatar_zztrickstick", &kStatsAvatarCommonPart},
    {"background_background", &kStatsCommonPart},
};
// ---- generated: end ----
// clang-format on

// The kind of that name, or null.
inline const StatsKind* FindStatsKind(std::string_view name) {
  for (const StatsKind& kind : kStatsKinds) {
    if (kind.name == name) {
      return &kind;
    }
  }
  return nullptr;
}

}  // namespace detip::native::stats
