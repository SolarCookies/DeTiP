// statspinata_check: the installed stats assets, as the statspinata loader gives them to the game (the records of
// game/stats/stats_types.h), against what stage 1 reads from the game's own pack (docs/native_install.md 10.4,
// Statspinata; the converter is install/converters/statspinata.cpp, the loader
// assets/loaders/statspinata.cpp).
//
// Stage 1 reads a stats asset in place: its .data, a flat big endian record it reads each field of at its offset. So
// for every statspinata asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin
// (found through debug_hash.bin) with the installer's caff reader, loads content/statspinata/<name>.json through the
// loader, and compares the record with the pack member by member: every member of the kind's record
// (game/stats/stats_members.h), each value at the offset stage 1 reads it (floats by their bits, text up to its NUL
// within its room, aids by their eight bytes), and every member inside the asset.
//
// It also holds the places stage 1's readers read (its offsets, kept in the native readers' comments) against the
// members the native readers now read there (kStage1Reads below): a member the generator placed elsewhere than stage 1
// reads it fails here.
//
// Usage: statspinata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no statspinata assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "game/stats/stats_members.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderStatspinata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace stats = detip::native::stats;
namespace tests = detip::tests;

constexpr int kSkipped = 77;

// A place stage 1 reads a kind's stats at, and the member the native readers read there ("*" for every kind).
struct Stage1Read {
  std::string_view kind;
  uint32_t offset;
  std::string_view member;  // its path from the kind's record, its bases' members included
};

constexpr Stage1Read kStage1Reads[] = {
    // statsCommon_s (stage 1 game/stats/stats_types.h and the readers of the common part)
    {"*", 4, "name"}, {"*", 36, "assetModel"}, {"*", 328, "assetFilters.requirementsFilter"}, {"*", 584, "icon"}, {"*", 624, "useOwnModel"},
    {"*", 632, "pricing.price"}, {"*", 640, "pricing.buyRate"}, {"*", 656, "reactionAid"}, {"*", 668, "gameLevel"}, {"*", 684, "hasAStarOccupancy"},
    {"*", 688, "aStarOccupancyModel"}, {"*", 692, "aStarVolumeMask"}, {"*", 696, "canConstrainAStarFreeSpace"}, {"*", 700, "aStarRepresentation"},
    {"*", 704, "food"}, {"*", 708, "trading"}, {"*", 712, "hasTrigger"}, {"*", 716, "triggerRange"}, {"*", 720, "activateTriggers"},
    {"*", 724, "activateTriggerRange"}, {"*", 728, "effectsAStarWhenPickedUp"}, {"*", 736, "excludeFromJournal"},
    // the actors (the movement at +816, the senses, the trample timer, the wait ranges, the projectile tag)
    {"actor_animal", 1296, "actorCommon.senses.eyesight.range"}, {"actor_animal", 1308, "actorCommon.trample.optionMask"},
    {"actor_animal", 1332, "actorCommon.attributes.wait.minTime"}, {"actor_animal", 1340, "actorCommon.attributes.wait.longer.probability"},
    {"actor_animal", 1344, "actorCommon.attributes.wait.longer.minTime"}, {"actor_animal", 1352, "actorCommon.attributes.fightData.projectileTag"},
    {"actor_animal", 1464, "actorCommon.specialAbility.abilityParamsAID"},
    // the animals
    {"actor_animal", 1640, "mateData.eggTag"}, {"actor_animal", 1644, "mateData.homeTag"}, {"actor_animal", 1652, "mateData.transformToTag"},
    {"actor_animal", 1656, "mateData.miniGameData"}, {"actor_animal", 1664, "mateData.heartBrokenDuration"}, {"actor_animal", 1672, "mateDataSpecials[0].partnerTag"},
    {"actor_animal", 1680, "mateDataSpecials[0].mateAid"}, {"actor_animal", 1700, "mateDataSpecials[0].mateData.transformToTag"}, {"actor_animal", 1720, "evolutionTag"},
    {"actor_animal", 1728, "produceTag"}, {"actor_animal", 2088, "evolve.variant1ColourDisplacement"}, {"actor_animal", 2100, "pest.totemHeadTag"},
    {"actor_animal", 2108, "pest.badBehaviourLockOutDuration"}, {"actor_animal", 2272, "bedroomPropsAid"}, {"actor_animal", 2280, "mateAid"}, {"actor_animal", 2300, "evolvedAnimal"},
    // the helpers (the pips stage 1's statsActorMovementGetAnimAid0 to 4 read, the gates, the intro link)
    {"actor_helper", 1648, "canPathThroughGates"}, {"actor_helper", 1784, "introPip"}, {"actor_helper", 1792, "outOfWorkPip"}, {"actor_helper", 1800, "cantReachWorkPip"},
    {"actor_helper", 1808, "isTrappedPip"}, {"actor_helper", 1816, "isTrappedExitingPip"}, {"actor_helper", 1984, "introCutsceneId"}, {"actor_helper", 1992, "introCueId"},
    // the avatars
    {"avatar_accessory", 748, "accessoryPos"}, {"avatar_accessory", 752, "appearParticle"}, {"avatar_accessory", 760, "bonuses.fightValue.effect"},
    {"avatar_accessory", 808, "bonuses.immortality.value"}, {"avatar_accessory", 820, "bonuses.healthcare.value"}, {"avatar_accessory", 824, "avatarViewerOverrides.viewportOffsetParams.overrideX"},
    {"avatar_bifplant", 852, "bifcommon.value.mature"}, {"avatar_bifplant", 864, "bifcommon.waitForWaterTime"}, {"avatar_bifplant", 868, "bifcommon.numGrowthStages"}, {"avatar_bifplant", 872, "bifcommon.seedTag"}, {"avatar_bifplant", 936, "specAid"},
    {"avatar_bifplant", 944, "plantMask"}, {"avatar_bifplant", 1104, "weed.matureMin"}, {"avatar_bifplant", 1112, "weed.oldMin"}, {"avatar_bifplant", 1344, "stingTexture"},
    {"avatar_biftree", 852, "bifcommon.value.mature"}, {"avatar_biftree", 1072, "specAid"}, {"avatar_biftree", 1088, "isABush"},
    {"avatar_crate", 840, "kind"}, {"avatar_egg", 852, "produceDb"}, {"avatar_fence", 844, "isAGate"},
    {"avatar_prop", 848, "_whenOn.canBeRepositioned"}, {"avatar_prop", 856, "isGardenJunk"}, {"avatar_prop", 872, "perimeterStone.appearingEmitterAid"},
    {"avatar_prop", 880, "perimeterStone.movingEmitterAid"}, {"avatar_seed", 892, "produceDb"}, {"avatar_seed", 896, "isWeed"}, {"avatar_seed", 904, "timers.stand"},
    {"avatar_seed", 908, "timers.plant"}, {"avatar_seed", 920, "preferredSurfaces"}, {"avatar_shopkeeper", 1096, "shopReqsLoctext"},
    {"avatar_shopkeeper", 1104, "introCutsceneId"}, {"avatar_shopkeeper", 1112, "introCueId"}, {"avatar_surface", 840, "texture"},
    // The places the native readers of the stats views and accessors read (stats_members_read.cpp and the avatar modules;
    // the offsets their stage 1 code reads). The actors' common part:
    {"actor_animal", 752, "actorCommon.assetFilters.turningCircleFilter"}, {"actor_animal", 760, "actorCommon.assetFilters.sleepFxEmitter"}, {"actor_animal", 768, "actorCommon.assetFilters.entryPoint"},
    {"actor_animal", 908, "actorCommon.movement.db.climb.climbSize"}, {"actor_animal", 916, "actorCommon.movement.db.climb.perchUprightOnly"}, {"actor_animal", 940, "actorCommon.movement.db.fly.pathSize"},
    {"actor_animal", 944, "actorCommon.movement.db.fly.canPerch"}, {"actor_animal", 948, "actorCommon.movement.db.fly.flightModel.maxPitch"}, {"actor_animal", 1076, "actorCommon.movement.db.playerControlled.walk.runAnimSpeedMax"},
    {"actor_animal", 1128, "actorCommon.movement.db.meander.minDistance"}, {"actor_animal", 1156, "actorCommon.movement.db.speedVariation._tiptoe.percentMin"}, {"actor_animal", 1172, "actorCommon.movement.db.speedVariation._old.percentMin"},
    {"actor_animal", 1256, "actorCommon.movement.runTime.speeds.walk.defaultRun"}, {"actor_animal", 1276, "actorCommon.movement.runTime.fly.takeOffDistance"}, {"actor_animal", 1284, "actorCommon.movement.runTime.fly.landingDistance"},
    {"actor_animal", 1300, "actorCommon.senses.hearing.range"}, {"actor_animal", 1312, "actorCommon.attributes.logicalSize"}, {"actor_animal", 1316, "actorCommon.attributes.illness.minRecoveryTime"},
    {"actor_animal", 1328, "actorCommon.attributes.illness.neverGetsSick"}, {"actor_animal", 1356, "actorCommon.attributes.fightData.standApart"}, {"actor_animal", 1372, "actorCommon.attributes.fightData.blockProbability"},
    {"actor_animal", 1376, "actorCommon.attributes.fightData.fightAbility"}, {"actor_animal", 1377, "actorCommon.attributes.fightData.aggression"}, {"actor_animal", 1380, "actorCommon.attributes.watered.response"},
    {"actor_animal", 1388, "actorCommon.attributes.walkIntoHomeSize"}, {"actor_animal", 1396, "actorCommon.attributes.canTalkToPlayer"}, {"actor_animal", 1400, "actorCommon.attributes.requiredFreeNodes"},
    {"actor_animal", 1408, "actorCommon.attributes.bodyWidthScale"}, {"actor_animal", 1412, "actorCommon.attributes._bodyRadius.volumeLabelMask"}, {"actor_animal", 1420, "actorCommon.attributes.disableHappyMeter"},
    {"actor_animal", 1424, "actorCommon.fxScale"}, {"actor_animal", 1428, "actorCommon.floatIconHeight"}, {"actor_animal", 1432, "actorCommon.hitTriangle.width"}, {"actor_animal", 1456, "actorCommon.hitTriangle.rollMaxRange"},
    {"actor_animal", 1472, "actorCommon.specialAbility.hasUnlimitedUses"}, {"actor_animal", 1476, "actorCommon.specialAbility.usesPerDay"}, {"actor_animal", 1484, "actorCommon.specialAbility.automaticAbilityId"},
    {"actor_animal", 1488, "actorCommon.cursorAbilities.resident.selectedByCursor"}, {"actor_animal", 1500, "actorCommon.cursorAbilities.nonResident.direct"}, {"actor_animal", 1504, "actorCommon.wander.destinationRange.min"},
    {"actor_animal", 1516, "actorCommon.wander.retryRange.max"}, {"actor_animal", 1520, "actorCommon.wander.neverUseRunAnim"}, {"actor_animal", 1524, "actorCommon.waterLevel"}, {"actor_animal", 1528, "actorCommon.cycleOffset.min"},
    {"actor_animal", 1536, "actorCommon.canBurn"}, {"actor_animal", 1612, "actorCommon.avatarViewerOverrides.accessoryViewportOffsetParams.overrideX"}, {"actor_helper", 1424, "actorCommon.fxScale"}, {"actor_helper", 1432, "actorCommon.hitTriangle.width"},
    // the animals past the actor part
    {"actor_animal", 1648, "mateData.mateTune"}, {"actor_animal", 1668, "mateData.distanceScale"}, {"actor_animal", 1732, "produceShedTag"}, {"actor_animal", 1736, "producers.canProduceByDefault"},
    {"actor_animal", 1740, "producers.usesPartSwitch"}, {"actor_animal", 1744, "producers.startBlendShapeValue"}, {"actor_animal", 1748, "producers.endBlendShapeValue"}, {"actor_animal", 1752, "producers.flashes"},
    {"actor_animal", 1756, "producers.delayTime"}, {"actor_animal", 1760, "emotions.dizzyTime"}, {"actor_animal", 1764, "emotions.angryTime"}, {"actor_animal", 1776, "growth.distanceFromParent"},
    {"actor_animal", 1784, "growth.timeTakenForCocoonToGrow"}, {"actor_animal", 1792, "growth.replacementTag"}, {"actor_animal", 1828, "lifecycle.valueAddedPerDay"}, {"actor_animal", 1832, "maximumParentUrgency"},
    {"actor_animal", 1836, "imapInfluences.foodPositive"}, {"actor_animal", 1848, "imapInfluences.friendFoeNegative"}, {"actor_animal", 1852, "imapStrategies.imapWander.staleDuration"},
    {"actor_animal", 1864, "imapStrategies.imapWander.foodWeight"}, {"actor_animal", 1876, "imapStrategies.imapExplore.staleDuration"}, {"actor_animal", 1880, "imapStrategies.imapFeedingGround.suitabilityThreshold"},
    {"actor_animal", 1888, "imapStrategies.imapFeedingGround.foodWeight"}, {"actor_animal", 1908, "imapStrategies.imapSleepingGround.foodWeight"}, {"actor_animal", 1944, "imapAStarOverlay.friendFoeExtraCostThreshold"},
    {"actor_animal", 1948, "investigationStrategy.memories.memoryDuration"}, {"actor_animal", 1956, "huntStrategy.hunter.successProbability"}, {"actor_animal", 2024, "huntStrategy.prey.chaseProbability"},
    {"actor_animal", 2044, "babyTrappedStrategy.reduceHappyMeterEvery"}, {"actor_animal", 2048, "groomStrategy.prefersWater"}, {"actor_animal", 2052, "eat.treatToadstoolAsPoisonous"}, {"actor_animal", 2056, "eat.drinkingTime"},
    {"actor_animal", 2060, "evolve.frogBurpTimer"}, {"actor_animal", 2068, "evolve.frogNumBurpsNeeded"}, {"actor_animal", 2072, "evolve.chanceOfSuccess"}, {"actor_animal", 2076, "evolve.variant1BasicCost"},
    {"actor_animal", 2104, "pest.badBehaviourInitialDelay"}, {"actor_animal", 2120, "pest.secondaryBehaviourLimitPerVisit"}, {"actor_animal", 2128, "pest.numRemoveSurfaceAttempts"},
    {"actor_animal", 2136, "firstSightingId"}, {"actor_animal", 2144, "firstSightingAudioCue"}, {"actor_animal", 2296, "petShopAnimal"}, {"actor_animal", 2312, "tricks.primaryTrickNumLoops"},
    {"actor_animal", 2316, "happiestValueScale"}, {"actor_animal", 2320, "competitionRank"}, {"actor_animal", 2324, "competitionRankAlt"}, {"actor_animal", 2328, "racerScale"}, {"actor_animal", 2332, "standScale"},
    {"actor_animal", 2336, "fightsOwnKind"}, {"actor_animal", 2348, "dislikesBadSmells"}, {"actor_animal", 2356, "traps.scale"}, {"actor_animal", 2360, "perchable.perchIsOnHead"},
    {"actor_animal", 2364, "perchable.perchIsOnBodyBack"}, {"actor_animal", 2368, "tagName"}, {"actor_animal", 2624, "characterAid"}, {"actor_animal", 2640, "textureVariant"},
    // the helpers
    {"actor_helper", 1636, "seed.maxLaunchingYaw"}, {"actor_helper", 1640, "seed.numTrgPosToLookFor"}, {"actor_helper", 1644, "seed.exclusionRadius"}, {"actor_helper", 1652, "closeGateAfterPassing"},
    {"actor_helper", 1656, "gossipFilter"}, {"actor_helper", 1824, "speedModification.isAngry"}, {"actor_helper", 1828, "speedModification.isWorkingOvertime"}, {"actor_helper", 1832, "giveMoney.division0"},
    {"actor_helper", 1844, "giveMoney.division3"}, {"actor_helper", 1848, "droppedCoins.min"}, {"actor_helper", 1852, "droppedCoins.max"}, {"actor_helper", 1856, "speechPhraseFilter"},
    {"actor_helper", 2120, "canInteractWithAnimals"},
    // the plants and trees
    {"avatar_bifplant", 920, "bifcommon.floatIconHeight"}, {"avatar_bifplant", 952, "lookAtSun"}, {"avatar_bifplant", 956, "isBigEnoughToCastShadow"}, {"avatar_bifplant", 960, "waterMeter.waterLevel"},
    {"avatar_bifplant", 1004, "waterMeter.dryDeathWarningScale"}, {"avatar_bifplant", 1012, "lifespan.bestPossibleGrowthTime"}, {"avatar_bifplant", 1036, "colourDisp.reasonArray[0].displacementId"},
    {"avatar_bifplant", 1088, "vegetable.tagDb"}, {"avatar_bifplant", 1092, "vegetable.cutOffJoint"}, {"avatar_bifplant", 1100, "vegetable.noHead"}, {"avatar_bifplant", 1120, "weed.seedDist"},
    {"avatar_bifplant", 1136, "weed.venusflytrap.delayTime"}, {"avatar_bifplant", 1144, "weed.venusflytrap.headRegrowthAid"}, {"avatar_bifplant", 1152, "weed.venusflytrap.tagDb"},
    {"avatar_bifplant", 1164, "weed.venusflytrap.fightAbility"}, {"avatar_bifplant", 1168, "weed.venusflytrap.outCome[0].fightValueComparison"}, {"avatar_bifplant", 1328, "weed.venusflytrap.outCome[20].fightValueComparison"},
    {"avatar_bifplant", 1336, "biteStrength"}, {"avatar_bifplant", 1352, "tinkeredInTo"}, {"avatar_biftree", 652, "bifcommon.avatarCommon.common.drawnScale"}, {"avatar_biftree", 856, "bifcommon.value.old"},
    {"avatar_biftree", 860, "bifcommon.seedHoleGrowthScale"}, {"avatar_biftree", 880, "bifcommon.miscAid"}, {"avatar_biftree", 888, "bifcommon.journalAnimCycleDurScale"}, {"avatar_biftree", 892, "bifcommon.animBlending.nearDist"},
    {"avatar_biftree", 904, "bifcommon.animBlending.nearBlendThreshold"}, {"avatar_biftree", 920, "bifcommon.floatIconHeight"}, {"avatar_biftree", 928, "waterMeter.waterLevel"}, {"avatar_biftree", 972, "waterMeter.dryDeathWarningScale"},
    {"avatar_biftree", 980, "lifespan.bestPossibleGrowthTime"}, {"avatar_biftree", 1004, "colourDisp.reasonArray[0].displacementId"}, {"avatar_biftree", 1060, "autoGrowthHeight"}, {"avatar_biftree", 1064, "startsHappy"},
    {"avatar_biftree", 1080, "pathObjectUpdateDelay"}, {"avatar_biftree", 1084, "produceTagDb"},
    // the other avatars
    {"avatar_bud", 840, "colourDisp.reasonArray[0].displacementId"}, {"avatar_bud", 896, "restTime"}, {"avatar_bud", 904, "sproutDelayDuration"}, {"avatar_bud", 908, "damping"},
    {"avatar_cursor", 840, "texture.aid"}, {"avatar_cursor", 856, "type"}, {"avatar_cursor", 880, "sfxId"}, {"avatar_cursor", 1008, "emitterAid"}, {"avatar_cursor", 1016, "height.defaultHeight"}, {"avatar_cursor", 1024, "appearanceAid"},
    {"avatar_egg", 840, "hatch.time"}, {"avatar_egg", 848, "hatch.cantBeSmashed"}, {"avatar_egg", 856, "specialProduceDb"}, {"avatar_fence", 840, "isFixed"}, {"avatar_fertiliser", 848, "fertiliserEffectMask"},
    {"avatar_fertiliser", 856, "switchId"}, {"avatar_fertiliser", 860, "colour"}, {"avatar_fertiliserpile", 840, "fertiliserToolLevel"}, {"avatar_fertiliserpile", 860, "fadeDuration"},
    {"avatar_flowerhead", 840, "colourDisp.reasonArray[0].displacementId"}, {"avatar_flowerhead", 892, "restTimer"}, {"avatar_flowerhead", 900, "damping"}, {"avatar_flowerhead", 904, "tinkeredInTo"},
    {"avatar_fruit", 840, "doesntDrop"}, {"avatar_fruit", 876, "velocityScale"}, {"avatar_fruit", 884, "tinkeredInTo"}, {"avatar_fruit", 888, "acidBreathInTo"}, {"avatar_fruit", 892, "damping"},
    {"avatar_home", 840, "soilSkirtRadius"}, {"avatar_home", 848, "viewInteriorAid"}, {"avatar_home", 864, "locatorEmitterAid"}, {"avatar_home", 872, "produceShed.produceFlyEmitterAid"},
    {"avatar_home", 888, "produceShed.initialVelocity"}, {"avatar_home", 896, "interiorAudioCue"}, {"avatar_houseblock", 840, "buildingTime"}, {"avatar_houseblock", 844, "switchMask"}, {"avatar_houseblock", 860, "yaw"},
    {"avatar_houseblock", 864, "specialBuilding"}, {"avatar_lifesweet", 860, "sweetStats.sweetFX"}, {"avatar_lifesweet", 1124, "priceIncrease.effectValue"}, {"avatar_lifesweet", 1128, "priceIncrease.effectPests"},
    {"avatar_money", 840, "credits"}, {"avatar_packet", 840, "contentsTagDb"}, {"avatar_produce", 840, "tinkeredInTo"}, {"avatar_produce", 844, "canBeSquashed"},
    {"avatar_projectile", 840, "particleEmitter"}, {"avatar_projectile", 848, "hitflashEmitter"}, {"avatar_projectile", 856, "tailEffectScale"}, {"avatar_projectile", 860, "hitFlashEffectScale"},
    {"avatar_projectile", 864, "projectileHitSfx"}, {"avatar_projectile", 868, "projectileMovementSfx"}, {"avatar_projectile", 872, "explodeProjectileId"}, {"avatar_projectile", 876, "fadeOutTime"},
    {"avatar_projectile", 880, "projectileRotationSpeed.p"}, {"avatar_prop", 840, "_whenOn.canWard"}, {"avatar_prop", 888, "globalEffects.effectsMask"}, {"avatar_prop", 904, "locatorEmitterAid"}, {"avatar_prop", 920, "introPip"},
    {"avatar_seed", 840, "colourDisp.reasonArray[0].displacementId"}, {"avatar_seed", 928, "maxNumTrgPosToLookFor"}, {"avatar_seed", 932, "playerPoints"}, {"avatar_seed", 936, "oldAgeScale"}, {"avatar_seed", 944, "weed.specialAbility"},
    {"avatar_seedhole", 840, "fxTimer"}, {"avatar_seedhole", 848, "golfHoleWonAid"}, {"avatar_shopkeeper", 840, "gossipFilter"}, {"avatar_shopkeeper", 968, "speechPhraseFilter"},
    {"avatar_spade", 840, "pondHole.depth"}, {"avatar_spade", 856, "seedHole.preferredSurfaces"}, {"avatar_spade", 864, "multiSpankMoveSpeed"}, {"avatar_spadepart", 844, "level"}, {"avatar_spadepart", 848, "attachToLocator"},
    {"avatar_sweet", 840, "sweetStats.healthyTimePeriod"}, {"avatar_sweet", 856, "sweetStats.useFX"}, {"avatar_sweet", 860, "sweetStats.sweetFX"}, {"avatar_sweet", 988, "sweetStats.sweetCue"},
    {"avatar_sweet", 1116, "sweetStats.hasBadSmell"}, {"avatar_sweet", 1120, "sweetStats.badSmellRange"}, {"avatar_sweet", 1124, "dizzy.effectValue"}, {"avatar_sweet", 1304, "happyMeterEventId"}, {"avatar_sweet", 1308, "priceIncrease.effectValue"},
    {"avatar_vegetable", 840, "colourDisp.reasonArray[0].displacementId"}, {"avatar_vegetable", 892, "lifespan.bestPossibleGrowthTime"}, {"avatar_vegetable", 916, "hasAStem"}, {"avatar_vegetable", 924, "tinkeredInTo"},
    {"avatar_vegetable", 928, "acidBreathInTo"}, {"avatar_vegetable", 932, "damping"}, {"avatar_wateringcan", 840, "pourMoveSpeed"}, {"avatar_wateringcan", 852, "refillRate"}, {"avatar_wateringcan", 864, "doseType"},
    {"avatar_zzbag", 840, "contentsClass"}, {"avatar_zzbag", 848, "contentsGroup"}, {"avatar_zzbag", 856, "toolLevel"}, {"avatar_zzsignpost", 848, "xuiScene.scene"}, {"avatar_zzsignpost", 1104, "subGardenScriptAid"},
    {"avatar_zzsignpost", 1112, "threadId"}, {"avatar_zzsignpost", 1116, "playsDefaultAnim"}, {"avatar_zzsignpost", 1120, "texture"}, {"avatar_zzsignpost", 1128, "textureOverride"},
    {"avatar_zztoy", 840, "kind"}, {"avatar_zztoy", 848, "canBeSquashed"}, {"avatar_zztoy", 856, "maxUserSize"}, {"avatar_zztoy", 857, "squashSize"}, {"avatar_zztoy", 864, "speeds.base"},
    {"avatar_zztoy", 880, "speeds.gardenValueTop"}, {"avatar_zztoy", 884, "engineCue"}, {"avatar_zztoy", 888, "makesSweets"}, {"avatar_zztoy", 896, "sweetPickUpFx"}, {"avatar_zztoy", 904, "sweetDropFx"},
    {"avatar_zztoy", 912, "sweetTag"}, {"avatar_zztoy", 916, "sweetTime"}, {"avatar_zztoy", 920, "pinatasReact"}, {"avatar_zztoy", 924, "reactTurns"}, {"avatar_zztoy", 928, "podValue"},
    {"avatar_zztrap", 840, "wibbleTime"}, {"avatar_zztrap", 844, "wobbleTime"},
};

size_t Width(stats::StatsScalar_e scalar) {
  switch (scalar) {
    case stats::StatsScalar_e::kI16:
    case stats::StatsScalar_e::kU16: return 2;
    case stats::StatsScalar_e::kI8:
    case stats::StatsScalar_e::kU8:
    case stats::StatsScalar_e::kChar: return 1;
    case stats::StatsScalar_e::kAid: return 8;
    default: return 4;
  }
}

// One value of a member in the pack as stage 1 reads it (big endian) and in the record (host order), as a number.
uint64_t PackValue(stats::StatsScalar_e scalar, const uint8_t* at) {
  switch (Width(scalar)) {
    case 1: return at[0];
    case 2: return (uint64_t(at[0]) << 8) | at[1];
    case 8: return tests::AidOf(at);
    default: return (uint64_t(at[0]) << 24) | (uint64_t(at[1]) << 16) | (uint64_t(at[2]) << 8) | at[3];
  }
}

uint64_t RecordValue(stats::StatsScalar_e scalar, const uint8_t* at) {
  if (scalar == stats::StatsScalar_e::kAid) {
    return tests::AidOf(at);  // the eight bytes native modules keep an aid in, the top byte first
  }
  uint64_t value = 0;
  std::memcpy(&value, at, Width(scalar));
  return value;
}

// Every member of a part (its bases first) against the pack; the members by their path from the kind's record.
class Compare {
 public:
  Compare(tests::Failures& failures, const std::string& asset, const std::vector<uint8_t>& block) : failures_(failures), asset_(asset), block_(block) {}

  uint32_t members() const { return members_; }
  const std::map<std::string, uint32_t>& places() const { return places_; }

  void Part(const stats::StatsPart& part, const uint8_t* record, const std::string& where) {
    for (const stats::StatsBase& base : part.bases) {
      Part(*base.part, record + base.offset, where + std::string(base.member) + ".");
    }
    for (const stats::StatsMember& member : part.members) {
      const std::string path = where + std::string(member.path);
      places_[path] = member.guest;
      ++members_;
      const size_t width = Width(member.scalar);
      if (member.guest + width * member.count > block_.size()) {
        failures_.Fail("%s: %s lies past the asset's end (+%u, the asset %zu bytes)", asset_.c_str(), path.c_str(), member.guest, block_.size());
        continue;
      }
      const uint8_t* pack = block_.data() + member.guest;
      const uint8_t* mine = record + member.offset;
      if (member.scalar == stats::StatsScalar_e::kChar) {
        const size_t length = strnlen(reinterpret_cast<const char*>(pack), member.count);
        if (strnlen(reinterpret_cast<const char*>(mine), member.count) != length || std::memcmp(pack, mine, length) != 0) {
          failures_.Fail("%s: %s is \"%.*s\", the pack's \"%.*s\"", asset_.c_str(), path.c_str(), int(member.count), reinterpret_cast<const char*>(mine), int(length), reinterpret_cast<const char*>(pack));
        }
        continue;
      }
      for (uint32_t i = 0; i < member.count; ++i) {
        const uint64_t expected = PackValue(member.scalar, pack + i * width);
        const uint64_t got = RecordValue(member.scalar, mine + i * width);
        if (expected != got) {
          failures_.Fail("%s: %s[%u] is %llx, the pack's %llx (+%u)", asset_.c_str(), path.c_str(), i, static_cast<unsigned long long>(got), static_cast<unsigned long long>(expected), member.guest);
        }
      }
    }
  }

 private:
  tests::Failures& failures_;
  const std::string& asset_;
  const std::vector<uint8_t>& block_;
  uint32_t members_ = 0;
  std::map<std::string, uint32_t> places_;
};

// The kind of an asset by its name ("aid_statspinata_pinata_<kind>_<n>").
std::string KindOf(const std::string& name) {
  constexpr std::string_view kPrefix = "aid_statspinata_pinata_";
  if (name.rfind(kPrefix, 0) != 0) return {};
  const std::string rest = name.substr(kPrefix.size());
  const size_t last = rest.rfind('_');
  return last == std::string::npos ? std::string() : rest.substr(0, last);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: statspinata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("statspinata") == 0) {
    std::printf("statspinata_check: skipped (no pack under %s or no statspinata assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }
  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t members = 0, bytes = 0;
  std::map<std::string, uint32_t> kinds;
  // The members' places by kind, from the first asset of each, for the stage 1 reads.
  std::map<std::string, std::map<std::string, uint32_t>> places;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "statspinata") continue;
    ++assets;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", row.name.c_str());
      continue;
    }
    const std::string kindName = KindOf(row.name);
    const stats::StatsKind* kind = stats::FindStatsKind(kindName);
    if (kind == nullptr) {
      failures.Fail("%s: no record is of its kind \"%s\"", row.name.c_str(), kindName.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderStatspinata.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Compare compare(failures, row.name, *block);
    compare.Part(*kind->part, static_cast<const uint8_t*>(loaded.data), "");
    members += compare.members();
    bytes += block->size();
    ++kinds[kindName];
    places.emplace(kindName, compare.places());
    if (failures.Count() == before) ++same;
    native::Free(loaded.data);  // one block from the native allocator (the loader gives no release)
  }
  // Every place stage 1 reads, at the member the native readers read there.
  uint32_t reads = 0;
  for (const Stage1Read& read : kStage1Reads) {
    for (const auto& [kind, members] : places) {
      if (read.kind != "*" && read.kind != kind) continue;
      // A common member's path from the kind's record: through the bases to the common part.
      uint32_t found = UINT32_MAX;
      for (const auto& [path, offset] : members) {
        if (path == read.member || (read.kind == "*" && path.size() > read.member.size() && path.ends_with(std::string(".") + std::string(read.member)) && path.find("common.") != std::string::npos)) {
          found = offset;
        }
      }
      ++reads;
      if (found == UINT32_MAX) {
        failures.Fail("stage 1 reads %s +%u, which the record of %s has no member %s for", kind.c_str(), read.offset, kind.c_str(), std::string(read.member).c_str());
      } else if (found != read.offset) {
        failures.Fail("stage 1 reads %s +%u as %s, which the record holds from +%u", kind.c_str(), read.offset, std::string(read.member).c_str(), found);
      }
    }
  }
  std::printf("statspinata: %u assets in %zu kinds, %u the same as the pack member by member, %llu members compared (%llu bytes of assets)\n", assets, kinds.size(), same, static_cast<unsigned long long>(members), static_cast<unsigned long long>(bytes));
  std::printf("  places stage 1 reads, held against the members read there: %u\n", reads);
  if (failures.Count() > 0) {
    std::printf("statspinata_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("statspinata_check: all match\n");
  return 0;
}
