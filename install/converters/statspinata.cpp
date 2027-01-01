// The statspinata converter (docs/native_install.md 2.4 and 10.4): every stats asset (type statspinata, 1,354 in the
// retail build: each species', helper's, item's and garden object's stats) to one json file,
// content/statspinata/<name>.json. Each is the only asset of a plain caff, one .data section with no relocations: a
// flat record of words, floats, bytes, fixed strings and 8 byte aids, big endian, of the kind its name says
// ("aid_statspinata_pinata_<kind>_<n>": actor_animal, avatar_prop, background_background and the rest, 43 kinds).
//
// The game reads each kind through its native record (game/stats/stats_types.h), which the statspinata loader
// (assets/loaders/statspinata.cpp) fills by member name: so the json gives every member nested as the record
// nests, each at its own width and kind. The records are the beta PDB's stats structs laid out as the retail build
// lays out its assets, written by tools/detip/stats_records (gen.py says how to run it); the parts below are
// the same records as the converter reads them, one a struct:
//
//   base <part> <member>    the part's record holds a base record (statsCommon_s, statsActorCommon_s,
//                           statsAvatarCommon_s, statsAvatarBifCommon_s) in this member: a json object of its own
//   <type> <path>@<offset>  a member at the asset's offset (the whole asset's, as stage 1 reads it); its path is its
//                           place in the json object of the part ("attributes.wait.minTime", "data[0].preference")
//
// with the types u8 i8 u16 i16 u32 i32 f32 (a cue id or a xui scene's id is a u32), aid (written as the asset's name,
// 16 hex digits for an aid no asset of the index has, empty for none), char[N] (text of at most N characters, the
// rest of its bytes zero) and <type>[N] (N of them, a json array). The json:
//
//   {"asset": "aid_statspinata_pinata_avatar_zztrap_1", "aid": "52c06de411e1277c", "kind": "avatar_zztrap",
//    "size": 848, "record": {"avatarCommon": {"common": {"ownTag": 1933, "name": "home", ...}, ...}, ...},
//    "unnamed": {"+0x338": "00000000000000000000000000000000", ...}}
//
// What the record leaves out (the retail build's fields of the kinds whose layout moved from the beta's, which no
// native reader reads yet) is kept as "unnamed": each run of the asset's bytes no member covers, by its offset, as
// hex. Every byte of the asset is in exactly one member or run, so the json holds the whole asset.

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 2;
constexpr std::string_view kTypes[] = {"statspinata"};
constexpr std::string_view kFolder = "statspinata/";
constexpr std::string_view kNamePrefix = "aid_statspinata_pinata_";

// ---------------------------------------------------------------------------------------------------------------------
// The records' parts (generated with game/stats/stats_types.h and stats_members.h; edit all three through the
// generator)
// ---------------------------------------------------------------------------------------------------------------------

struct PartText {
  std::string_view record;
  std::string_view items;
};

// The kinds by the name their assets carry, and the record each is read into.
struct KindText {
  std::string_view kind;
  std::string_view record;
};

// clang-format off
constexpr PartText kParts[] = {
// ---- generated: begin ----
    {"statsCommon_s",
     "i32 ownTag@0;"
     "char[32] name@4;"
     "char[32] assetModel@36;"
     "char[128] assetFilters.animFilter@72;"
     "char[128] assetFilters.animEventsFilter@200;"
     "char[128] assetFilters.requirementsFilter@328;"
     "char[128] assetFilters.defaultModel@456;"
     "aid icon@584;"
     "aid callout@592;"
     "aid actionAbilities@600;"
     "aid actionInterface@608;"
     "aid expression@616;"
     "i32 useOwnModel@624;"
     "i32 canBeAttackedByRuffian@628;"
     "i32 pricing.price@632;"
     "i32 pricing.booty@636;"
     "f32 pricing.buyRate@640;"
     "i32 inheritParentModelScale@648;"
     "f32 drawnScale@652;"
     "aid reactionAid@656;"
     "i32 numberSweets@664;"
     "i32 gameLevel@668;"
     "i32 objectStrength@672;"
     "f32 noveltyTime@676;"
     "i32 hasPathObjectButNoAStarOccupancy@680;"
     "i32 hasAStarOccupancy@684;"
     "i32 aStarOccupancyModel@688;"
     "u32 aStarVolumeMask@692;"
     "i32 canConstrainAStarFreeSpace@696;"
     "i32 aStarRepresentation@700;"
     "i32 food@704;"
     "i32 trading@708;"
     "i32 hasTrigger@712;"
     "f32 triggerRange@716;"
     "i32 activateTriggers@720;"
     "f32 activateTriggerRange@724;"
     "i32 effectsAStarWhenPickedUp@728;"
     "i32 excludeFromJournal@736;"},
    {"statsAvatarCommon_s",
     "base statsCommon_s common;"
     "aid assetFilters.objParamsFilter@744;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideX@752;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetX@756;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideY@760;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetY@764;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideX@768;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX@772;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideY@776;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY@780;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ@784;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ@788;"
     "i32 avatarViewerOverrides.rotationParams.overridePitch@792;"
     "f32 avatarViewerOverrides.rotationParams.pitch@796;"
     "i32 avatarViewerOverrides.rotationParams.overrideYaw@800;"
     "f32 avatarViewerOverrides.rotationParams.yaw@804;"
     "i32 avatarViewerOverrides.rotationParams.overrideRoll@808;"
     "f32 avatarViewerOverrides.rotationParams.roll@812;"
     "i32 avatarViewerOverrides.scaleParams.overrideScale@816;"
     "f32 avatarViewerOverrides.scaleParams.scale@820;"},
    {"statsAvatarBifCommon_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 groundPatch.scale@840;"
     "i16 groundPatch.scaleJointRef@844;"
     "f32 value.young@848;"
     "f32 value.mature@852;"
     "f32 value.old@856;"
     "f32 seedHoleGrowthScale@860;"
     "f32 waitForWaterTime@864;"
     "i32 numGrowthStages@868;"
     "i32 seedTag@872;"
     "aid miscAid@880;"
     "f32 journalAnimCycleDurScale@888;"
     "f32 animBlending.nearDist@892;"
     "f32 animBlending.midDist@896;"
     "f32 animBlending.farDist@900;"
     "f32 animBlending.nearBlendThreshold@904;"
     "f32 animBlending.midBlendThreshold@908;"
     "f32 animBlending.farBlendThreshold@912;"
     "f32 animBlending.furthestBlendThreshold@916;"
     "f32 floatIconHeight@920;"},
    {"statsActorCommon_s",
     "base statsCommon_s common;"
     "aid assetFilters.objParamsFilter@744;"
     "aid assetFilters.turningCircleFilter@752;"
     "aid assetFilters.sleepFxEmitter@760;"
     "aid assetFilters.entryPoint@768;"
     "aid assetFilters.mateHouseScriptAid@776;"
     "aid assetFilters.mateHouseMarkerAid@784;"
     "aid assetFilters.viewHouseScriptAid@792;"
     "aid assetFilters.viewHouseMarkerAid@800;"
     "aid assetFilters.projectileStatsAid@808;"
     "f32 movement.db.animSpeeds.walk.tiptoeAnimSpeedMin@816;"
     "f32 movement.db.animSpeeds.walk.tiptoeAnimSpeedMax@820;"
     "f32 movement.db.animSpeeds.walk.walkAnimSpeedMin@824;"
     "f32 movement.db.animSpeeds.walk.walkAnimSpeedMax@828;"
     "f32 movement.db.animSpeeds.walk.runAnimSpeedMin@832;"
     "f32 movement.db.animSpeeds.walk.runAnimSpeedMax@836;"
     "f32 movement.db.animSpeeds.swim.walkAnimSpeedMin@840;"
     "f32 movement.db.animSpeeds.swim.walkAnimSpeedMax@844;"
     "f32 movement.db.animSpeeds.swim.runAnimSpeedMin@848;"
     "f32 movement.db.animSpeeds.swim.runAnimSpeedMax@852;"
     "f32 movement.db.animSpeeds.climb.walkAnimSpeedMin@856;"
     "f32 movement.db.animSpeeds.climb.walkAnimSpeedMax@860;"
     "f32 movement.db.animSpeeds.turn.turnAnimSpeedMin@864;"
     "f32 movement.db.animSpeeds.turn.turnAnimSpeedMax@868;"
     "f32 movement.db.walk.acceleration@872;"
     "f32 movement.db.walk.turnRate@876;"
     "f32 movement.db.walk.minDistance@880;"
     "f32 movement.db.walk.maxDistance@884;"
     "i32 movement.db.walk.resetCycle@888;"
     "i32 movement.db.walk.pathSize@892;"
     "f32 movement.db.swim.acceleration@896;"
     "f32 movement.db.swim.turnRate@900;"
     "f32 movement.db.climb.acceleration@904;"
     "i32 movement.db.climb.climbSize@908;"
     "f32 movement.db.climb.turnRate@912;"
     "i32 movement.db.climb.perchUprightOnly@916;"
     "f32 movement.db.fly.acceleration@920;"
     "f32 movement.db.fly.turnRate@924;"
     "f32 movement.db.fly.walkSpeed@928;"
     "f32 movement.db.fly.chaseSpeed@932;"
     "f32 movement.db.fly.minimumFlyDistance@936;"
     "i32 movement.db.fly.pathSize@940;"
     "i32 movement.db.fly.canPerch@944;"
     "f32 movement.db.fly.flightModel.maxPitch@948;"
     "f32 movement.db.fly.flightModel.maxRoll@952;"
     "f32 movement.db.fly.flightModel.rollSpeedFactor@956;"
     "f32 movement.db.fly.flightModel.rollSlowdown@960;"
     "f32 movement.db.fly.flightModel.glideSlowdown@964;"
     "f32 movement.db.fly.flightModel.glideTolerance@968;"
     "f32 movement.db.fly.flightModel.glideDropRate@972;"
     "f32 movement.db.fly.flightModel.glideMinSpeed@976;"
     "f32 movement.db.fly.flightModel.hoverTolerance@980;"
     "f32 movement.db.fly.flightModel.flySpeedMax@984;"
     "f32 movement.db.fly.flightModel.glideSpeedMax@988;"
     "f32 movement.db.fly.flightModel.hoverSpeedMax@992;"
     "f32 movement.db.fly.flightModel.flyAnimSpeedMin@996;"
     "f32 movement.db.fly.flightModel.flyAnimSpeedMax@1000;"
     "f32 movement.db.fly.flightModel.hoverAnimSpeedMax@1004;"
     "f32 movement.db.fly.flyAround.maxHeight@1008;"
     "f32 movement.db.fly.flyAround.maxHeightTolerance@1012;"
     "f32 movement.db.fly.flyAround.maxYawRate@1016;"
     "f32 movement.db.fly.flyAround.minSpeedTolerance@1020;"
     "f32 movement.db.fly.flyAround.maxSpeedTolerance@1024;"
     "f32 movement.db.fly.flyAround.stopHoverProb@1028;"
     "f32 movement.db.fly.flyAround.minVertAccel@1032;"
     "f32 movement.db.fly.flyAround.maxVertAccel@1036;"
     "f32 movement.db.fly.flyAround.maxTimer@1040;"
     "f32 movement.db.fly.flyAround.minAscentSpeed@1044;"
     "f32 movement.db.fly.flyAround.swoopSpeedup@1048;"
     "f32 movement.db.fly.noFlyTimerMin@1052;"
     "f32 movement.db.fly.noFlyTimerMax@1056;"
     "f32 movement.db.playerControlled.walk.acceleration@1060;"
     "i32 movement.db.playerControlled.walk.overrideWalkMinSpeed@1064;"
     "f32 movement.db.playerControlled.walk.walkAnimSpeedMin@1068;"
     "f32 movement.db.playerControlled.walk.walkAnimSpeedMax@1072;"
     "f32 movement.db.playerControlled.walk.runAnimSpeedMax@1076;"
     "f32 movement.db.playerControlled.walk.turnRate@1080;"
     "f32 movement.db.playerControlled.swim.acceleration@1084;"
     "f32 movement.db.playerControlled.swim.walkAnimSpeedMax@1088;"
     "f32 movement.db.playerControlled.swim.runAnimSpeedMax@1092;"
     "f32 movement.db.playerControlled.swim.turnRate@1096;"
     "f32 movement.db.playerControlled.fly.acceleration@1100;"
     "f32 movement.db.playerControlled.fly.flyAnimSpeedMax@1104;"
     "f32 movement.db.playerControlled.fly.turnRate@1108;"
     "i32 movement.db.playerControlled.useRegularWalkValues@1112;"
     "f32 movement.db.turn.turnSpeedUp@1116;"
     "f32 movement.db.turn.turnInToSpeedUp@1120;"
     "f32 movement.db.turn.turnOutOfSpeedUp@1124;"
     "f32 movement.db.meander.minDistance@1128;"
     "f32 movement.db.meander.directionVariation.min@1132;"
     "f32 movement.db.meander.directionVariation.max@1136;"
     "f32 movement.db.meander.waitDuration.min@1140;"
     "f32 movement.db.meander.waitDuration.max@1144;"
     "f32 movement.db.directionVariation.min@1148;"
     "f32 movement.db.directionVariation.max@1152;"
     "u16 movement.db.speedVariation._tiptoe.percentMin@1156;"
     "u16 movement.db.speedVariation._tiptoe.percentMax@1158;"
     "u16 movement.db.speedVariation._walk.percentMin@1160;"
     "u16 movement.db.speedVariation._walk.percentMax@1162;"
     "u16 movement.db.speedVariation._jog.percentMin@1164;"
     "u16 movement.db.speedVariation._jog.percentMax@1166;"
     "u16 movement.db.speedVariation._run.percentMin@1168;"
     "u16 movement.db.speedVariation._run.percentMax@1170;"
     "u16 movement.db.speedVariation._old.percentMin@1172;"
     "u16 movement.db.speedVariation._old.percentMax@1174;"
     "u16 movement.db.speedVariation._baby.percentMin@1176;"
     "u16 movement.db.speedVariation._baby.percentMax@1178;"
     "i32 movement.db.surfacePreferences.data[0].preference@1180;"
     "i32 movement.db.surfacePreferences.data[1].preference@1184;"
     "i32 movement.db.surfacePreferences.data[2].preference@1188;"
     "i32 movement.db.surfacePreferences.data[3].preference@1192;"
     "i32 movement.db.surfacePreferences.data[4].preference@1196;"
     "i32 movement.db.surfacePreferences.data[5].preference@1200;"
     "i32 movement.db.surfacePreferences.data[6].preference@1204;"
     "i32 movement.db.surfacePreferences.data[7].preference@1208;"
     "i32 movement.db.surfacePreferences.data[8].preference@1212;"
     "i32 movement.db.surfacePreferences.data[9].preference@1216;"
     "i32 movement.db.surfacePreferences.data[10].preference@1220;"
     "i32 movement.db.surfacePreferences.data[11].preference@1224;"
     "i32 movement.db.surfacePreferences.data[12].preference@1228;"
     "i32 movement.db.surfacePreferences.data[13].preference@1232;"
     "i32 movement.db.surfacePreferences.tiptoeOnReluctantSurfaces@1236;"
     "i32 movement.runTime.initialised@1240;"
     "f32 movement.runTime.speeds.walk.defaultTiptoe@1244;"
     "f32 movement.runTime.speeds.walk.defaultWalk@1248;"
     "f32 movement.runTime.speeds.walk.defaultJog@1252;"
     "f32 movement.runTime.speeds.walk.defaultRun@1256;"
     "i32 movement.runTime.speeds.walk.hasJogAnim@1260;"
     "f32 movement.runTime.speeds.swim.defaultWalk@1264;"
     "f32 movement.runTime.speeds.swim.defaultRun@1268;"
     "f32 movement.runTime.speeds.climb.defaultWalk@1272;"
     "f32 movement.runTime.fly.takeOffDistance@1276;"
     "f32 movement.runTime.fly.landingHeight@1280;"
     "f32 movement.runTime.fly.landingDistance@1284;"
     "f32 movement.runTime.fly.turningCircleRadius@1288;"
     "i32 movement.runTime.fly.isSet@1292;"
     "f32 senses.eyesight.range@1296;"
     "f32 senses.hearing.range@1300;"
     "f32 senses.pathMovement.personalSpaceRadius@1304;"
     "u32 trample.optionMask@1308;"
     "u8 attributes.logicalSize@1312;"
     "f32 attributes.illness.minRecoveryTime@1316;"
     "f32 attributes.illness.maxRecoveryTime@1320;"
     "u8 attributes.illness.recoveryValue@1324;"
     "i32 attributes.illness.neverGetsSick@1328;"
     "f32 attributes.wait.minTime@1332;"
     "f32 attributes.wait.maxTime@1336;"
     "f32 attributes.wait.longer.probability@1340;"
     "f32 attributes.wait.longer.minTime@1344;"
     "f32 attributes.wait.longer.maxTime@1348;"
     "i32 attributes.fightData.projectileTag@1352;"
     "f32 attributes.fightData.standApart@1356;"
     "f32 attributes.fightData.audienceDistance@1360;"
     "f32 attributes.fightData.attackTimePeriod@1364;"
     "f32 attributes.fightData.gravityValue@1368;"
     "f32 attributes.fightData.blockProbability@1372;"
     "u8 attributes.fightData.fightAbility@1376;"
     "u8 attributes.fightData.aggression@1377;"
     "i32 attributes.watered.response@1380;"
     "i32 attributes.hitByFallingAvatar.response@1384;"
     "f32 attributes.walkIntoHomeSize@1388;"
     "f32 attributes.walkIntoHomeScale@1392;"
     "i32 attributes.canTalkToPlayer@1396;"
     "u16 attributes.requiredFreeNodes@1400;"
     "f32 attributes.eggReactionDistance@1404;"
     "f32 attributes.bodyWidthScale@1408;"
     "u32 attributes._bodyRadius.volumeLabelMask@1412;"
     "f32 attributes._bodyRadius.volumeScaleFactor@1416;"
     "i32 attributes.disableHappyMeter@1420;"
     "f32 fxScale@1424;"
     "f32 floatIconHeight@1428;"
     "f32 hitTriangle.width@1432;"
     "f32 hitTriangle.length@1436;"
     "f32 hitTriangle.forwardsOffset@1440;"
     "f32 hitTriangle.frontSphereRadius@1444;"
     "f32 hitTriangle.backSphereRadius@1448;"
     "f32 hitTriangle.pitchMaxRange@1452;"
     "f32 hitTriangle.rollMaxRange@1456;"
     "aid specialAbility.abilityParamsAID@1464;"
     "i32 specialAbility.hasUnlimitedUses@1472;"
     "u8 specialAbility.usesPerDay@1476;"
     "i32 specialAbility.automaticAbility@1480;"
     "i32 specialAbility.automaticAbilityId@1484;"
     "i32 cursorAbilities.resident.selectedByCursor@1488;"
     "i32 cursorAbilities.resident.direct@1492;"
     "i32 cursorAbilities.nonResident.selectedByCursor@1496;"
     "i32 cursorAbilities.nonResident.direct@1500;"
     "f32 wander.destinationRange.min@1504;"
     "f32 wander.destinationRange.max@1508;"
     "f32 wander.retryRange.min@1512;"
     "f32 wander.retryRange.max@1516;"
     "i32 wander.neverUseRunAnim@1520;"
     "f32 waterLevel@1524;"
     "f32 cycleOffset.min@1528;"
     "f32 cycleOffset.max@1532;"
     "i32 canBurn@1536;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideX@1540;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetX@1544;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideY@1548;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetY@1552;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideX@1556;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX@1560;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideY@1564;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY@1568;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ@1572;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ@1576;"
     "i32 avatarViewerOverrides.rotationParams.overridePitch@1580;"
     "f32 avatarViewerOverrides.rotationParams.pitch@1584;"
     "i32 avatarViewerOverrides.rotationParams.overrideYaw@1588;"
     "f32 avatarViewerOverrides.rotationParams.yaw@1592;"
     "i32 avatarViewerOverrides.rotationParams.overrideRoll@1596;"
     "f32 avatarViewerOverrides.rotationParams.roll@1600;"
     "i32 avatarViewerOverrides.scaleParams.overrideScale@1604;"
     "f32 avatarViewerOverrides.scaleParams.scale@1608;"},
    {"statsActorAnimal_s",
     "base statsActorCommon_s actorCommon;"
     "f32 model.aStarRadius@1632;"
     "i32 mateData.eggTag@1640;"
     "i32 mateData.homeTag@1644;"
     "u32 mateData.mateTune@1648;"
     "i32 mateData.transformToTag@1652;"
     "aid mateData.miniGameData@1656;"
     "f32 mateData.heartBrokenDuration@1664;"
     "f32 mateData.distanceScale@1668;"
     "i32 mateDataSpecials[0].partnerTag@1672;"
     "aid mateDataSpecials[0].mateAid@1680;"
     "i32 mateDataSpecials[0].mateData.eggTag@1688;"
     "i32 mateDataSpecials[0].mateData.homeTag@1692;"
     "u32 mateDataSpecials[0].mateData.mateTune@1696;"
     "i32 mateDataSpecials[0].mateData.transformToTag@1700;"
     "aid mateDataSpecials[0].mateData.miniGameData@1704;"
     "f32 mateDataSpecials[0].mateData.heartBrokenDuration@1712;"
     "f32 mateDataSpecials[0].mateData.distanceScale@1716;"
     "i32 evolutionTag@1720;"
     "f32 evolutionSuccessProb@1724;"
     "i32 produceTag@1728;"
     "i32 produceShedTag@1732;"
     "i32 producers.canProduceByDefault@1736;"
     "i32 producers.usesPartSwitch@1740;"
     "f32 producers.startBlendShapeValue@1744;"
     "f32 producers.endBlendShapeValue@1748;"
     "i32 producers.flashes@1752;"
     "f32 producers.delayTime@1756;"
     "f32 emotions.dizzyTime@1760;"
     "f32 emotions.angryTime@1764;"
     "u8 enterProbability@1768;"
     "u8 matingSuccess@1769;"
     "i32 colourWithFloor@1772;"
     "f32 growth.distanceFromParent@1776;"
     "f32 growth.timeTakenToGrowUp@1780;"
     "f32 growth.timeTakenForCocoonToGrow@1784;"
     "f32 growth.timeTakenToBreakCocoon@1788;"
     "i32 growth.replacementTag@1792;"
     "i32 lifecycle.neverAges@1796;"
     "f32 lifecycle.defaultLifespan@1800;"
     "f32 lifecycle.overjoyedDaysAdded@1804;"
     "f32 lifecycle.wretchedDaysSubtracted@1808;"
     "f32 lifecycle.oldAgeDaysWarning@1812;"
     "f32 lifecycle.oldAgeHoursDeterioration@1816;"
     "f32 lifecycle.illnessInitialProbability@1820;"
     "f32 lifecycle.illnessProbabilityIncrement@1824;"
     "f32 lifecycle.valueAddedPerDay@1828;"
     "f32 maximumParentUrgency@1832;"
     "f32 imapInfluences.foodPositive@1836;"
     "f32 imapInfluences.foodNegative@1840;"
     "f32 imapInfluences.friendFoePositive@1844;"
     "f32 imapInfluences.friendFoeNegative@1848;"
     "f32 imapStrategies.imapWander.staleDuration@1852;"
     "f32 imapStrategies.imapWander.donutMin@1856;"
     "f32 imapStrategies.imapWander.donutMax@1860;"
     "f32 imapStrategies.imapWander.foodWeight@1864;"
     "f32 imapStrategies.imapWander.friendFoeWeight@1868;"
     "f32 imapStrategies.imapWander.freshnessWeight@1872;"
     "f32 imapStrategies.imapExplore.staleDuration@1876;"
     "f32 imapStrategies.imapFeedingGround.suitabilityThreshold@1880;"
     "f32 imapStrategies.imapFeedingGround.staleDuration@1884;"
     "f32 imapStrategies.imapFeedingGround.foodWeight@1888;"
     "f32 imapStrategies.imapFeedingGround.friendFoeWeight@1892;"
     "f32 imapStrategies.imapFeedingGround.freshnessWeight@1896;"
     "f32 imapStrategies.imapSleepingGround.suitabilityThreshold@1900;"
     "f32 imapStrategies.imapSleepingGround.staleDuration@1904;"
     "f32 imapStrategies.imapSleepingGround.foodWeight@1908;"
     "f32 imapStrategies.imapSleepingGround.friendFoeWeight@1912;"
     "f32 imapStrategies.imapSleepingGround.freshnessWeight@1916;"
     "i32 imapStrategies.imapHerd.canHerd@1920;"
     "f32 imapStrategies.imapHerd.params.suitabilityThreshold@1924;"
     "f32 imapStrategies.imapHerd.params.staleDuration@1928;"
     "f32 imapStrategies.imapHerd.params.foodWeight@1932;"
     "f32 imapStrategies.imapHerd.params.friendFoeWeight@1936;"
     "f32 imapStrategies.imapHerd.params.freshnessWeight@1940;"
     "f32 imapAStarOverlay.friendFoeExtraCostThreshold@1944;"
     "f32 investigationStrategy.memories.memoryDuration@1948;"
     "i32 investigationStrategy.memories.numMemoriesMax@1952;"
     "f32 huntStrategy.hunter.successProbability@1956;"
     "u16 huntStrategy.hunter.sneak.surfaceMask@1960;"
     "f32 huntStrategy.hunter.sneak.badNodeCost@1964;"
     "f32 huntStrategy.hunter.sneak.hideTime@1968;"
     "f32 huntStrategy.hunter.sneak.tiptoeDist@1972;"
     "f32 huntStrategy.hunter.sneak.minRunDist@1976;"
     "f32 huntStrategy.hunter.sneak.maxRunDist@1980;"
     "f32 huntStrategy.hunter.sneak.maxFailRadius@1984;"
     "f32 huntStrategy.hunter.chase.minTime@1988;"
     "f32 huntStrategy.hunter.chase.maxTime@1992;"
     "f32 huntStrategy.hunter.chase.tauntDistance@1996;"
     "f32 huntStrategy.hunter.chase.approachUrgency@2000;"
     "f32 huntStrategy.hunter.chase.pursueDelayTime@2004;"
     "f32 huntStrategy.hunter.chase.closeUrgency@2008;"
     "f32 huntStrategy.hunter.chase.closeDistance@2012;"
     "f32 huntStrategy.hunter.chase.farUrgency@2016;"
     "f32 huntStrategy.hunter.chase.farDistance@2020;"
     "f32 huntStrategy.prey.chaseProbability@2024;"
     "f32 huntStrategy.prey.chase.closeUrgency@2028;"
     "f32 huntStrategy.prey.chase.closeDistance@2032;"
     "f32 huntStrategy.prey.chase.farUrgency@2036;"
     "f32 huntStrategy.prey.chase.farDistance@2040;"
     "f32 babyTrappedStrategy.reduceHappyMeterEvery@2044;"
     "i32 groomStrategy.prefersWater@2048;"
     "i32 eat.treatToadstoolAsPoisonous@2052;"
     "f32 eat.drinkingTime@2056;"
     "f32 evolve.frogBurpTimer@2060;"
     "f32 evolve.evolveTimer@2064;"
     "i32 evolve.frogNumBurpsNeeded@2068;"
     "f32 evolve.chanceOfSuccess@2072;"
     "u32 evolve.variant1BasicCost@2076;"
     "u32 evolve.variant2BasicCost@2080;"
     "u32 evolve.variant3BasicCost@2084;"
     "u32 evolve.variant1ColourDisplacement@2088;"
     "u32 evolve.variant2ColourDisplacement@2092;"
     "u32 evolve.variant3ColourDisplacement@2096;"
     "i32 pest.totemHeadTag@2100;"
     "f32 pest.badBehaviourInitialDelay@2104;"
     "f32 pest.badBehaviourLockOutDuration@2108;"
     "i32 pest.coughUpLimitPerVisit@2112;"
     "i32 pest.badBehaviourLimitPerVisit@2116;"
     "i32 pest.secondaryBehaviourLimitPerVisit@2120;"
     "i32 pest.numFillInPondAttempts@2124;"
     "i32 pest.numRemoveSurfaceAttempts@2128;"
     "aid firstSightingId@2136;"
     "char[128] firstSightingAudioCue@2144;"
     "aid bedroomPropsAid@2272;"
     "aid mateAid@2280;"
     "aid eggTextureAid@2288;"
     "i32 petShopAnimal@2296;"
     "i32 evolvedAnimal@2300;"
     "f32 overjoyedValueIncrease@2304;"
     "i32 fightAudienceStrategy.disableStrategy@2308;"
     "i32 tricks.primaryTrickNumLoops@2312;"
     "f32 happiestValueScale@2316;"
     "i32 competitionRank@2320;"
     "i32 competitionRankAlt@2324;"
     "f32 racerScale@2328;"
     "f32 standScale@2332;"
     "i32 fightsOwnKind@2336;"
     "i32 dislikesBadSmells@2348;"
     "i32 traps.ignoreExtraCost@2352;"
     "f32 traps.scale@2356;"
     "i32 perchable.perchIsOnHead@2360;"
     "i32 perchable.perchIsOnBodyBack@2364;"
     "char[256] tagName@2368;"
     "aid characterAid@2624;"
     "i32 textureVariant@2640;"},
    {"statsActorHelper_s",
     "base statsActorCommon_s actorCommon;"
     "f32 model.aStarRadius@1632;"
     "f32 seed.maxLaunchingYaw@1636;"
     "i32 seed.numTrgPosToLookFor@1640;"
     "f32 seed.exclusionRadius@1644;"
     "i32 canPathThroughGates@1648;"
     "i32 closeGateAfterPassing@1652;"
     "char[128] gossipFilter@1656;"
     "aid introPip@1784;"
     "aid outOfWorkPip@1792;"
     "aid cantReachWorkPip@1800;"
     "aid isTrappedPip@1808;"
     "aid isTrappedExitingPip@1816;"
     "f32 speedModification.isAngry@1824;"
     "f32 speedModification.isWorkingOvertime@1828;"
     "i32 giveMoney.division0@1832;"
     "i32 giveMoney.division1@1836;"
     "i32 giveMoney.division2@1840;"
     "i32 giveMoney.division3@1844;"
     "i32 droppedCoins.min@1848;"
     "i32 droppedCoins.max@1852;"
     "char[128] speechPhraseFilter@1856;"
     "aid introCutsceneId@1984;"
     "char[128] introCueId@1992;"
     "i32 canInteractWithAnimals@2120;"},
    {"statsAvatarAccessory_s",
     "base statsCommon_s common;"
     "f32 lifespanExtendFactor@744;"
     "u32 accessoryPos@748;"
     "aid appearParticle@752;"
     "i32 bonuses.fightValue.effect@760;"
     "i32 bonuses.fightValue.value@764;"
     "i32 bonuses.baseValue.effect@768;"
     "i32 bonuses.baseValue.value@772;"
     "i32 bonuses.trainingLevel.effect@776;"
     "i32 bonuses.trainingLevel.value@780;"
     "i32 bonuses.happyMeter.effect@784;"
     "i32 bonuses.happyMeter.value@788;"
     "i32 bonuses.aggressionValue.effect@792;"
     "i32 bonuses.aggressionValue.value@796;"
     "i32 bonuses.lifespan.effect@800;"
     "i32 bonuses.lifespan.value@804;"
     "i32 bonuses.immortality.value@808;"
     "i32 bonuses.mateRequirement.effect@812;"
     "i32 bonuses.mateRequirement.value@816;"
     "i32 bonuses.healthcare.value@820;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideX@824;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetX@828;"
     "i32 avatarViewerOverrides.viewportOffsetParams.overrideY@832;"
     "f32 avatarViewerOverrides.viewportOffsetParams.viewportOffsetY@836;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideX@840;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginX@844;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideY@848;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginY@852;"
     "i32 avatarViewerOverrides.offsetToAvatarOriginParams.overrideZ@856;"
     "f32 avatarViewerOverrides.offsetToAvatarOriginParams.offsetToAvatarOriginZ@860;"
     "i32 avatarViewerOverrides.rotationParams.overridePitch@864;"
     "f32 avatarViewerOverrides.rotationParams.pitch@868;"
     "i32 avatarViewerOverrides.rotationParams.overrideYaw@872;"
     "f32 avatarViewerOverrides.rotationParams.yaw@876;"
     "i32 avatarViewerOverrides.rotationParams.overrideRoll@880;"
     "f32 avatarViewerOverrides.rotationParams.roll@884;"
     "i32 avatarViewerOverrides.scaleParams.overrideScale@888;"
     "f32 avatarViewerOverrides.scaleParams.scale@892;"},
    {"statsAvatarBifPlant_s",
     "base statsAvatarBifCommon_s bifcommon;"
     "f32 startGrowingFXDuration@928;"
     "aid specAid@936;"
     "u32 plantMask@944;"
     "i32 startsHappy@948;"
     "i32 lookAtSun@952;"
     "i32 isBigEnoughToCastShadow@956;"
     "f32 waterMeter.waterLevel@960;"
     "f32 waterMeter.waterOutRate@964;"
     "f32 waterMeter.doseLevel@968;"
     "f32 waterMeter.dryDeathLevel@972;"
     "f32 waterMeter.dryDeathWarningLevel@976;"
     "f32 waterMeter.dryLevel@980;"
     "f32 waterMeter.dryWarningLevel@984;"
     "f32 waterMeter.wetWarningLevel@988;"
     "f32 waterMeter.wetLevel@992;"
     "f32 waterMeter.wetDeathWarningLevel@996;"
     "f32 waterMeter.wetDeathLevel@1000;"
     "i32 waterMeter.dryDeathWarningScale@1004;"
     "i32 waterMeter.dryScale@1008;"
     "f32 lifespan.bestPossibleGrowthTime@1012;"
     "f32 lifespan.standardGrowthTime@1016;"
     "f32 lifespan.oldAgeTime@1020;"
     "f32 lifespan.dieTime@1024;"
     "f32 lifespan.deadTime@1028;"
     "f32 lifespan.excludedSurfaceTime@1032;"
     "i32 colourDisp.reasonArray[0].displacementId@1036;"
     "f32 colourDisp.reasonArray[0].blendDuration@1040;"
     "i32 colourDisp.reasonArray[1].displacementId@1044;"
     "f32 colourDisp.reasonArray[1].blendDuration@1048;"
     "i32 colourDisp.reasonArray[2].displacementId@1052;"
     "f32 colourDisp.reasonArray[2].blendDuration@1056;"
     "i32 colourDisp.reasonArray[3].displacementId@1060;"
     "f32 colourDisp.reasonArray[3].blendDuration@1064;"
     "i32 colourDisp.reasonArray[4].displacementId@1068;"
     "f32 colourDisp.reasonArray[4].blendDuration@1072;"
     "i32 colourDisp.reasonArray[5].displacementId@1076;"
     "f32 colourDisp.reasonArray[5].blendDuration@1080;"
     "f32 colourDisp.warningTimer@1084;"
     "i32 vegetable.tagDb@1088;"
     "i16 vegetable.cutOffJoint@1092;"
     "i32 vegetable.switchId@1096;"
     "i32 vegetable.noHead@1100;"
     "i32 weed.matureMin@1104;"
     "i32 weed.matureMax@1108;"
     "i32 weed.oldMin@1112;"
     "i32 weed.oldMax@1116;"
     "f32 weed.seedDist@1120;"
     "f32 weed.matureRadius@1124;"
     "f32 weed.oldAgeRadius@1128;"
     "i32 weed.specialAbility@1132;"
     "f32 weed.venusflytrap.delayTime@1136;"
     "aid weed.venusflytrap.headRegrowthAid@1144;"
     "i32 weed.venusflytrap.tagDb@1152;"
     "i32 weed.venusflytrap.oldAgeNumVolumes@1156;"
     "i32 weed.venusflytrap.matureNumVolumes@1160;"
     "i32 weed.venusflytrap.fightAbility@1164;"
     "i32 weed.venusflytrap.outCome[0].fightValueComparison@1168;"
     "f32 weed.venusflytrap.outCome[0].injureProbability@1172;"
     "i32 weed.venusflytrap.outCome[1].fightValueComparison@1176;"
     "f32 weed.venusflytrap.outCome[1].injureProbability@1180;"
     "i32 weed.venusflytrap.outCome[2].fightValueComparison@1184;"
     "f32 weed.venusflytrap.outCome[2].injureProbability@1188;"
     "i32 weed.venusflytrap.outCome[3].fightValueComparison@1192;"
     "f32 weed.venusflytrap.outCome[3].injureProbability@1196;"
     "i32 weed.venusflytrap.outCome[4].fightValueComparison@1200;"
     "f32 weed.venusflytrap.outCome[4].injureProbability@1204;"
     "i32 weed.venusflytrap.outCome[5].fightValueComparison@1208;"
     "f32 weed.venusflytrap.outCome[5].injureProbability@1212;"
     "i32 weed.venusflytrap.outCome[6].fightValueComparison@1216;"
     "f32 weed.venusflytrap.outCome[6].injureProbability@1220;"
     "i32 weed.venusflytrap.outCome[7].fightValueComparison@1224;"
     "f32 weed.venusflytrap.outCome[7].injureProbability@1228;"
     "i32 weed.venusflytrap.outCome[8].fightValueComparison@1232;"
     "f32 weed.venusflytrap.outCome[8].injureProbability@1236;"
     "i32 weed.venusflytrap.outCome[9].fightValueComparison@1240;"
     "f32 weed.venusflytrap.outCome[9].injureProbability@1244;"
     "i32 weed.venusflytrap.outCome[10].fightValueComparison@1248;"
     "f32 weed.venusflytrap.outCome[10].injureProbability@1252;"
     "i32 weed.venusflytrap.outCome[11].fightValueComparison@1256;"
     "f32 weed.venusflytrap.outCome[11].injureProbability@1260;"
     "i32 weed.venusflytrap.outCome[12].fightValueComparison@1264;"
     "f32 weed.venusflytrap.outCome[12].injureProbability@1268;"
     "i32 weed.venusflytrap.outCome[13].fightValueComparison@1272;"
     "f32 weed.venusflytrap.outCome[13].injureProbability@1276;"
     "i32 weed.venusflytrap.outCome[14].fightValueComparison@1280;"
     "f32 weed.venusflytrap.outCome[14].injureProbability@1284;"
     "i32 weed.venusflytrap.outCome[15].fightValueComparison@1288;"
     "f32 weed.venusflytrap.outCome[15].injureProbability@1292;"
     "i32 weed.venusflytrap.outCome[16].fightValueComparison@1296;"
     "f32 weed.venusflytrap.outCome[16].injureProbability@1300;"
     "i32 weed.venusflytrap.outCome[17].fightValueComparison@1304;"
     "f32 weed.venusflytrap.outCome[17].injureProbability@1308;"
     "i32 weed.venusflytrap.outCome[18].fightValueComparison@1312;"
     "f32 weed.venusflytrap.outCome[18].injureProbability@1316;"
     "i32 weed.venusflytrap.outCome[19].fightValueComparison@1320;"
     "f32 weed.venusflytrap.outCome[19].injureProbability@1324;"
     "i32 weed.venusflytrap.outCome[20].fightValueComparison@1328;"
     "f32 weed.venusflytrap.outCome[20].injureProbability@1332;"
     "f32 biteStrength@1336;"
     "aid stingTexture@1344;"
     "i32 tinkeredInTo@1352;"},
    {"statsAvatarBifTree_s",
     "base statsAvatarBifCommon_s bifcommon;"
     "f32 waterMeter.waterLevel@928;"
     "f32 waterMeter.waterOutRate@932;"
     "f32 waterMeter.doseLevel@936;"
     "f32 waterMeter.dryDeathLevel@940;"
     "f32 waterMeter.dryDeathWarningLevel@944;"
     "f32 waterMeter.dryLevel@948;"
     "f32 waterMeter.dryWarningLevel@952;"
     "f32 waterMeter.wetWarningLevel@956;"
     "f32 waterMeter.wetLevel@960;"
     "f32 waterMeter.wetDeathWarningLevel@964;"
     "f32 waterMeter.wetDeathLevel@968;"
     "i32 waterMeter.dryDeathWarningScale@972;"
     "i32 waterMeter.dryScale@976;"
     "f32 lifespan.bestPossibleGrowthTime@980;"
     "f32 lifespan.standardGrowthTime@984;"
     "f32 lifespan.oldAgeTime@988;"
     "f32 lifespan.dieTime@992;"
     "f32 lifespan.deadTime@996;"
     "f32 lifespan.excludedSurfaceTime@1000;"
     "i32 colourDisp.reasonArray[0].displacementId@1004;"
     "f32 colourDisp.reasonArray[0].blendDuration@1008;"
     "i32 colourDisp.reasonArray[1].displacementId@1012;"
     "f32 colourDisp.reasonArray[1].blendDuration@1016;"
     "i32 colourDisp.reasonArray[2].displacementId@1020;"
     "f32 colourDisp.reasonArray[2].blendDuration@1024;"
     "i32 colourDisp.reasonArray[3].displacementId@1028;"
     "f32 colourDisp.reasonArray[3].blendDuration@1032;"
     "i32 colourDisp.reasonArray[4].displacementId@1036;"
     "f32 colourDisp.reasonArray[4].blendDuration@1040;"
     "i32 colourDisp.reasonArray[5].displacementId@1044;"
     "f32 colourDisp.reasonArray[5].blendDuration@1048;"
     "f32 colourDisp.warningTimer@1052;"
     "f32 startGrowingFXDuration@1056;"
     "f32 autoGrowthHeight@1060;"
     "i32 startsHappy@1064;"
     "aid specAid@1072;"
     "f32 pathObjectUpdateDelay@1080;"
     "i32 produceTagDb@1084;"
     "i32 isABush@1088;"},
    {"statsAvatarBud_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 colourDisp.reasonArray[0].displacementId@840;"
     "f32 colourDisp.reasonArray[0].blendDuration@844;"
     "i32 colourDisp.reasonArray[1].displacementId@848;"
     "f32 colourDisp.reasonArray[1].blendDuration@852;"
     "i32 colourDisp.reasonArray[2].displacementId@856;"
     "f32 colourDisp.reasonArray[2].blendDuration@860;"
     "i32 colourDisp.reasonArray[3].displacementId@864;"
     "f32 colourDisp.reasonArray[3].blendDuration@868;"
     "i32 colourDisp.reasonArray[4].displacementId@872;"
     "f32 colourDisp.reasonArray[4].blendDuration@876;"
     "i32 colourDisp.reasonArray[5].displacementId@880;"
     "f32 colourDisp.reasonArray[5].blendDuration@884;"
     "f32 colourDisp.warningTimer@888;"
     "i32 type@892;"
     "f32 restTime@896;"
     "f32 rotTime@900;"
     "f32 sproutDelayDuration@904;"
     "f32 damping@908;"},
    {"statsAvatarCrate_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 kind@840;"},
    {"statsAvatarCursor_s",
     "base statsAvatarCommon_s avatarCommon;"
     "aid texture.aid@840;"
     "f32 texture.defaultSize@848;"
     "i32 type@856;"
     "f32 alpha.min@860;"
     "f32 alpha.max@864;"
     "f32 alpha.blendRate@868;"
     "f32 rotRate@872;"
     "f32 scaleRate@876;"
     "char[128] sfxId@880;"
     "aid emitterAid@1008;"
     "f32 height.defaultHeight@1016;"
     "f32 height.rate@1020;"
     "aid appearanceAid@1024;"},
    {"statsAvatarEgg_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 hatch.time@840;"
     "i32 hatch.noAutoHatch@844;"
     "i32 hatch.cantBeSmashed@848;"
     "i32 produceDb@852;"
     "i32 specialProduceDb@856;"
     "f32 specialProduceProb@860;"
     "f32 specialProduceIdleTime@864;"
     "i32 hasProduceTextureChange@868;"},
    {"statsAvatarFence_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 isFixed@840;"
     "i32 isAGate@844;"},
    {"statsAvatarFertiliser_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 pourMoveSpeed@840;"
     "f32 pourSpeed@844;"
     "u32 fertiliserEffectMask@848;"
     "u32 catalystMask@852;"
     "i32 switchId@856;"
     "i32 colour@860;"},
    {"statsAvatarFertiliserPile_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 fertiliserToolLevel@840;"
     "i32 colourDisp@844;"
     "f32 lifeDuration@848;"
     "f32 rotBlendDuration@852;"
     "f32 rotDuration@856;"
     "f32 fadeDuration@860;"},
    {"statsAvatarFlowerHead_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 colourDisp.reasonArray[0].displacementId@840;"
     "f32 colourDisp.reasonArray[0].blendDuration@844;"
     "i32 colourDisp.reasonArray[1].displacementId@848;"
     "f32 colourDisp.reasonArray[1].blendDuration@852;"
     "i32 colourDisp.reasonArray[2].displacementId@856;"
     "f32 colourDisp.reasonArray[2].blendDuration@860;"
     "i32 colourDisp.reasonArray[3].displacementId@864;"
     "f32 colourDisp.reasonArray[3].blendDuration@868;"
     "i32 colourDisp.reasonArray[4].displacementId@872;"
     "f32 colourDisp.reasonArray[4].blendDuration@876;"
     "i32 colourDisp.reasonArray[5].displacementId@880;"
     "f32 colourDisp.reasonArray[5].blendDuration@884;"
     "f32 colourDisp.warningTimer@888;"
     "f32 restTimer@892;"
     "f32 fadeTimer@896;"
     "f32 damping@900;"
     "i32 tinkeredInTo@904;"},
    {"statsAvatarFruit_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 doesntDrop@840;"
     "f32 timers.matureTime@844;"
     "f32 timers.matureVariation.x@848;"
     "f32 timers.matureVariation.y@852;"
     "f32 timers.standTime@856;"
     "f32 timers.rotTime@860;"
     "f32 timers.dieTime@864;"
     "f32 timers.ripenTime@868;"
     "f32 timers.rottingTime@872;"
     "f32 velocityScale@876;"
     "f32 oldAgeScale@880;"
     "i32 tinkeredInTo@884;"
     "i32 acidBreathInTo@888;"
     "f32 damping@892;"},
    {"statsAvatarHome_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 soilSkirtRadius@840;"
     "i32 bedding.beds@844;"
     "aid viewInteriorAid@848;"
     "aid usersAid@856;"
     "aid locatorEmitterAid@864;"
     "aid produceShed.produceFlyEmitterAid@872;"
     "aid produceShed.produceHitEmitterAid@880;"
     "f32 produceShed.initialVelocity@888;"
     "f32 produceShed.maxFXHeight@892;"
     "u32 interiorAudioCue@896;"},
    {"statsAvatarHouseBlock_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 buildingTime@840;"
     "u32 switchMask@844;"
     "f32 shift.x@848;"
     "f32 shift.y@852;"
     "f32 shift.z@856;"
     "f32 yaw@860;"
     "i32 specialBuilding@864;"},
    {"statsAvatarLifeSweet_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 sweetStats.healthyTimePeriod@840;"
     "f32 sweetStats.rottenTimePeriod@844;"
     "f32 sweetStats.hiddenFromAiTime@848;"
     "f32 sweetStats.damping@852;"
     "i32 sweetStats.useFX@856;"
     "char[128] sweetStats.sweetFX@860;"
     "char[128] sweetStats.sweetCue@988;"
     "i32 sweetStats.hasBadSmell@1116;"
     "f32 sweetStats.badSmellRange@1120;"
     "i32 priceIncrease.effectValue@1124;"
     "i32 priceIncrease.effectPests@1128;"},
    {"statsAvatarMoney_s",
     "base statsAvatarCommon_s avatarCommon;"
     "u32 credits@840;"},
    {"statsAvatarPacket_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 contentsTagDb@840;"
     "i32 uses@844;"},
    {"statsAvatarProduce_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 tinkeredInTo@840;"
     "i32 canBeSquashed@844;"},
    {"statsAvatarProjectile_s",
     "base statsAvatarCommon_s avatarCommon;"
     "aid particleEmitter@840;"
     "aid hitflashEmitter@848;"
     "f32 tailEffectScale@856;"
     "f32 hitFlashEffectScale@860;"
     "u32 projectileHitSfx@864;"
     "u32 projectileMovementSfx@868;"
     "i32 explodeProjectileId@872;"
     "f32 fadeOutTime@876;"
     "f32 projectileRotationSpeed.p@880;"
     "f32 projectileRotationSpeed.y@884;"
     "f32 projectileRotationSpeed.r@888;"},
    {"statsAvatarProp_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 _whenOn.canWard@840;"
     "i32 _whenOn.wardAwayAnimalTag@844;"
     "i32 _whenOn.canBeRepositioned@848;"
     "f32 lifespanExtendFactor@852;"
     "i32 isGardenJunk@856;"
     "i32 isTotemPiece@860;"
     "f32 perimeterStone.risingVelocity@864;"
     "aid perimeterStone.appearingEmitterAid@872;"
     "aid perimeterStone.movingEmitterAid@880;"
     "u32 globalEffects.effectsMask@888;"
     "i32 canBurn@892;"
     "i32 canSwitchOnOff@896;"
     "i32 isWeatherController@900;"
     "aid locatorEmitterAid@904;"
     "aid sparkEmitterAid@912;"
     "aid introPip@920;"},
    {"statsAvatarSeed_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 colourDisp.reasonArray[0].displacementId@840;"
     "f32 colourDisp.reasonArray[0].blendDuration@844;"
     "i32 colourDisp.reasonArray[1].displacementId@848;"
     "f32 colourDisp.reasonArray[1].blendDuration@852;"
     "i32 colourDisp.reasonArray[2].displacementId@856;"
     "f32 colourDisp.reasonArray[2].blendDuration@860;"
     "i32 colourDisp.reasonArray[3].displacementId@864;"
     "f32 colourDisp.reasonArray[3].blendDuration@868;"
     "i32 colourDisp.reasonArray[4].displacementId@872;"
     "f32 colourDisp.reasonArray[4].blendDuration@876;"
     "i32 colourDisp.reasonArray[5].displacementId@880;"
     "f32 colourDisp.reasonArray[5].blendDuration@884;"
     "f32 colourDisp.warningTimer@888;"
     "i32 produceDb@892;"
     "i32 isWeed@896;"
     "i32 selfSeed@900;"
     "f32 timers.stand@904;"
     "f32 timers.plant@908;"
     "f32 timers.rot@912;"
     "f32 timers.die@916;"
     "u32 preferredSurfaces@920;"
     "f32 exclusionRadiusScale@924;"
     "i32 maxNumTrgPosToLookFor@928;"
     "u32 playerPoints@932;"
     "f32 oldAgeScale@936;"
     "f32 damping@940;"
     "i32 weed.specialAbility@944;"},
    {"statsAvatarSeedHole_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 fxTimer@840;"
     "f32 delayTimer@844;"
     "aid golfHoleWonAid@848;"},
    {"statsAvatarShopKeeper_s",
     "base statsAvatarCommon_s avatarCommon;"
     "char[128] gossipFilter@840;"
     "char[128] speechPhraseFilter@968;"
     "aid shopReqsLoctext@1096;"
     "aid introCutsceneId@1104;"
     "char[128] introCueId@1112;"},
    {"statsAvatarSlotMachine_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 shopType@840;"},
    {"statsAvatarSpade_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 pondHole.depth@840;"
     "f32 pondHole.radius@844;"
     "f32 seedHole.depth@848;"
     "f32 seedHole.radius@852;"
     "u32 seedHole.preferredSurfaces@856;"
     "f32 hitHoldDuration@860;"
     "f32 multiSpankMoveSpeed@864;"},
    {"statsAvatarSpadePart_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 type@840;"
     "u32 level@844;"
     "i32 attachToLocator@848;"},
    {"statsAvatarSurface_s",
     "base statsAvatarCommon_s avatarCommon;"
     "aid texture@840;"},
    {"statsAvatarSweet_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 sweetStats.healthyTimePeriod@840;"
     "f32 sweetStats.rottenTimePeriod@844;"
     "f32 sweetStats.hiddenFromAiTime@848;"
     "f32 sweetStats.damping@852;"
     "i32 sweetStats.useFX@856;"
     "char[128] sweetStats.sweetFX@860;"
     "char[128] sweetStats.sweetCue@988;"
     "i32 sweetStats.hasBadSmell@1116;"
     "f32 sweetStats.badSmellRange@1120;"
     "i32 dizzy.effectValue@1124;"
     "i32 dizzy.effectNonPests@1128;"
     "i32 dizzy.effectPests@1132;"
     "i32 sick.effectValue@1136;"
     "i32 sick.effectNonPests@1140;"
     "i32 sick.effectPests@1144;"
     "i32 poison.effectValue@1148;"
     "i32 poison.effectNonPests@1152;"
     "i32 poison.effectPests@1156;"
     "i32 angry.effectValue@1160;"
     "i32 angry.effectNonPests@1164;"
     "i32 angry.effectPests@1168;"
     "i32 scared.effectValue@1172;"
     "i32 scared.effectNonPests@1176;"
     "i32 scared.effectPests@1180;"
     "i32 cheered.effectValue@1184;"
     "i32 cheered.effectNonPests@1188;"
     "i32 cheered.effectPests@1192;"
     "i32 whacked.effectValue@1196;"
     "i32 whacked.effectNonPests@1200;"
     "i32 whacked.effectPests@1204;"
     "i32 becomeResident.effectValue@1208;"
     "i32 becomeResident.effectNonPests@1212;"
     "i32 becomeResident.effectPests@1216;"
     "i32 becomeNonResident.effectValue@1220;"
     "i32 becomeNonResident.effectNonPests@1224;"
     "i32 becomeNonResident.effectPests@1228;"
     "i32 growUp.effectValue@1232;"
     "i32 growUp.effectNonPests@1236;"
     "i32 growUp.effectPests@1240;"
     "i32 becomeYoung.effectValue@1244;"
     "i32 becomeYoung.effectNonPests@1248;"
     "i32 becomeYoung.effectPests@1252;"
     "i32 explode.effectValue@1256;"
     "i32 explode.effectNonPests@1260;"
     "i32 explode.effectPests@1264;"
     "i32 sleep.effectValue@1268;"
     "i32 sleep.effectNonPests@1272;"
     "i32 sleep.effectPests@1276;"
     "i32 eat.effectValue@1280;"
     "i32 eat.effectNonPests@1284;"
     "i32 eat.effectPests@1288;"
     "i32 makeExit.effectValue@1292;"
     "i32 makeExit.effectNonPests@1296;"
     "i32 makeExit.effectPests@1300;"
     "i32 happyMeterEventId@1304;"
     "i32 priceIncrease.effectValue@1308;"
     "i32 priceIncrease.effectNonPests@1312;"
     "i32 priceIncrease.effectPests@1316;"},
    {"statsAvatarVegetable_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 colourDisp.reasonArray[0].displacementId@840;"
     "f32 colourDisp.reasonArray[0].blendDuration@844;"
     "i32 colourDisp.reasonArray[1].displacementId@848;"
     "f32 colourDisp.reasonArray[1].blendDuration@852;"
     "i32 colourDisp.reasonArray[2].displacementId@856;"
     "f32 colourDisp.reasonArray[2].blendDuration@860;"
     "i32 colourDisp.reasonArray[3].displacementId@864;"
     "f32 colourDisp.reasonArray[3].blendDuration@868;"
     "i32 colourDisp.reasonArray[4].displacementId@872;"
     "f32 colourDisp.reasonArray[4].blendDuration@876;"
     "i32 colourDisp.reasonArray[5].displacementId@880;"
     "f32 colourDisp.reasonArray[5].blendDuration@884;"
     "f32 colourDisp.warningTimer@888;"
     "f32 lifespan.bestPossibleGrowthTime@892;"
     "f32 lifespan.standardGrowthTime@896;"
     "f32 lifespan.oldAgeTime@900;"
     "f32 lifespan.dieTime@904;"
     "f32 lifespan.deadTime@908;"
     "f32 lifespan.excludedSurfaceTime@912;"
     "i32 hasAStem@916;"
     "f32 fadeDelay@920;"
     "i32 tinkeredInTo@924;"
     "i32 acidBreathInTo@928;"
     "f32 damping@932;"},
    {"statsAvatarWateringCan_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 pourMoveSpeed@840;"
     "f32 pourSpeed@844;"
     "f32 pourPause@848;"
     "f32 refillRate@852;"
     "u32 numDoses@856;"
     "i32 infiniteWater@860;"
     "i32 doseType@864;"},
    {"statsAvatarBag_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 contentsClass@840;"
     "aid contentsGroup@848;"
     "u32 toolLevel@856;"
     "f32 ringParams.height@860;"},
    {"statsAvatarSignpost_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 xuiScene.entry.type@840;"
     "u32 xuiScene.sizeOf@844;"
     "char[256] xuiScene.scene@848;"
     "aid subGardenScriptAid@1104;"
     "i32 threadId@1112;"
     "i32 playsDefaultAnim@1116;"
     "aid texture@1120;"
     "char[32] textureOverride@1128;"},
    {"statsAvatarToy_s",
     "base statsAvatarCommon_s avatarCommon;"
     "i32 kind@840;"
     "i32 hasActions@844;"
     "i32 canBeSquashed@848;"
     "i32 snapsToSurface@852;"
     "u8 maxUserSize@856;"
     "u8 squashSize@857;"
     "f32 speeds.base@864;"
     "f32 speeds.lowest@868;"
     "f32 speeds.highest@872;"
     "f32 speeds.riderShare@876;"
     "f32 speeds.gardenValueTop@880;"
     "u32 engineCue@884;"
     "i32 makesSweets@888;"
     "aid sweetPickUpFx@896;"
     "aid sweetDropFx@904;"
     "i32 sweetTag@912;"
     "f32 sweetTime@916;"
     "i32 pinatasReact@920;"
     "u8 reactTurns@924;"
     "u32 podValue@928;"},
    {"statsAvatarTrap_s",
     "base statsAvatarCommon_s avatarCommon;"
     "f32 wibbleTime@840;"
     "f32 wobbleTime@844;"},
};

constexpr KindText kKinds[] = {
    {"actor_animal", "statsActorAnimal_s"},
    {"actor_helper", "statsActorHelper_s"},
    {"avatar_accessory", "statsAvatarAccessory_s"},
    {"avatar_bifplant", "statsAvatarBifPlant_s"},
    {"avatar_biftree", "statsAvatarBifTree_s"},
    {"avatar_bud", "statsAvatarBud_s"},
    {"avatar_contract", "statsAvatarCommon_s"},
    {"avatar_crate", "statsAvatarCrate_s"},
    {"avatar_cursor", "statsAvatarCursor_s"},
    {"avatar_egg", "statsAvatarEgg_s"},
    {"avatar_fence", "statsAvatarFence_s"},
    {"avatar_fertiliser", "statsAvatarFertiliser_s"},
    {"avatar_fertiliserpile", "statsAvatarFertiliserPile_s"},
    {"avatar_flowerhead", "statsAvatarFlowerHead_s"},
    {"avatar_fruit", "statsAvatarFruit_s"},
    {"avatar_home", "statsAvatarHome_s"},
    {"avatar_houseblock", "statsAvatarHouseBlock_s"},
    {"avatar_journal", "statsAvatarCommon_s"},
    {"avatar_lifesweet", "statsAvatarLifeSweet_s"},
    {"avatar_money", "statsAvatarMoney_s"},
    {"avatar_packet", "statsAvatarPacket_s"},
    {"avatar_paving", "statsAvatarCommon_s"},
    {"avatar_produce", "statsAvatarProduce_s"},
    {"avatar_projectile", "statsAvatarProjectile_s"},
    {"avatar_prop", "statsAvatarProp_s"},
    {"avatar_seed", "statsAvatarSeed_s"},
    {"avatar_seedhole", "statsAvatarSeedHole_s"},
    {"avatar_shopkeeper", "statsAvatarShopKeeper_s"},
    {"avatar_slotmachine", "statsAvatarSlotMachine_s"},
    {"avatar_spade", "statsAvatarSpade_s"},
    {"avatar_spadepart", "statsAvatarSpadePart_s"},
    {"avatar_surface", "statsAvatarSurface_s"},
    {"avatar_sweet", "statsAvatarSweet_s"},
    {"avatar_vegetable", "statsAvatarVegetable_s"},
    {"avatar_wateringcan", "statsAvatarWateringCan_s"},
    {"avatar_zzbag", "statsAvatarBag_s"},
    {"avatar_zzbouncerboard", "statsAvatarCommon_s"},
    {"avatar_zzsignpost", "statsAvatarSignpost_s"},
    {"avatar_zzstore", "statsAvatarCommon_s"},
    {"avatar_zztoy", "statsAvatarToy_s"},
    {"avatar_zztrap", "statsAvatarTrap_s"},
    {"avatar_zztrickstick", "statsAvatarCommon_s"},
    {"background_background", "statsCommon_s"},
// ---- generated: end ----
};
// clang-format on

// ---------------------------------------------------------------------------------------------------------------------
// The parts, parsed once
// ---------------------------------------------------------------------------------------------------------------------

enum class Scalar { kU8, kI8, kU16, kI16, kU32, kI32, kF32, kAid, kChar };

struct ScalarName {
  std::string_view name;
  Scalar scalar;
  uint32_t width;
};

constexpr ScalarName kScalars[] = {
    {"u8", Scalar::kU8, 1}, {"i8", Scalar::kI8, 1}, {"u16", Scalar::kU16, 2}, {"i16", Scalar::kI16, 2}, {"u32", Scalar::kU32, 4},
    {"i32", Scalar::kI32, 4}, {"f32", Scalar::kF32, 4}, {"aid", Scalar::kAid, 8}, {"char", Scalar::kChar, 1},
};

struct Member {
  std::string path;
  const ScalarName* scalar = nullptr;
  uint32_t count = 1;  // values; characters for char
  uint32_t offset = 0;
  bool array = false;  // written as a json array
};

struct Part;

struct Base {
  std::string member;
  const Part* part = nullptr;
};

struct Part {
  std::string_view record;
  std::vector<Base> bases;
  std::vector<Member> members;
};

struct Parts {
  std::map<std::string_view, Part> parts;
  std::map<std::string_view, const Part*> kinds;
  std::string problem;  // a part that does not parse: a bug of this file
};

// One item of a part's text into the part; false when it does not parse.
bool ParseItem(std::string_view item, const std::map<std::string_view, Part>& parts, Part& part) {
  if (item.starts_with("base ")) {
    const size_t space = item.find(' ', 5);
    const auto found = space == std::string_view::npos ? parts.end() : parts.find(item.substr(5, space - 5));
    if (found == parts.end()) return false;
    part.bases.push_back({std::string(item.substr(space + 1)), &found->second});
    return true;
  }
  const size_t space = item.find(' ');
  const size_t at = item.rfind('@');
  if (space == std::string_view::npos || at == std::string_view::npos || at < space) return false;
  std::string_view type = item.substr(0, space);
  Member member;
  member.path = std::string(item.substr(space + 1, at - space - 1));
  if (const size_t open = type.find('['); open != std::string_view::npos) {
    std::from_chars(type.data() + open + 1, type.data() + type.size() - 1, member.count);
    type = type.substr(0, open);
    member.array = type != "char";
  }
  for (const ScalarName& scalar : kScalars) {
    if (scalar.name == type) member.scalar = &scalar;
  }
  const std::string_view offset = item.substr(at + 1);
  std::from_chars(offset.data(), offset.data() + offset.size(), member.offset);
  if (member.scalar == nullptr || member.count == 0) return false;
  part.members.push_back(std::move(member));
  return true;
}

const Parts& AllParts() {
  static const Parts parsed = [] {
    Parts out;
    // The parts come bases first, so a base is always parsed before the part that holds it.
    for (const PartText& text : kParts) {
      Part part;
      part.record = text.record;
      for (size_t at = 0; at < text.items.size();) {
        const size_t end = std::min(text.items.find(';', at), text.items.size());
        const std::string_view item = text.items.substr(at, end - at);
        if (!item.empty() && !ParseItem(item, out.parts, part) && out.problem.empty()) out.problem = std::format("the part {} does not parse at \"{}\"", text.record, item);
        at = end + 1;
      }
      out.parts.emplace(text.record, std::move(part));
    }
    for (const KindText& kind : kKinds) {
      const auto found = out.parts.find(kind.record);
      if (found == out.parts.end() && out.problem.empty()) out.problem = std::format("the kind {} names no part", kind.kind);
      if (found != out.parts.end()) out.kinds.emplace(kind.kind, &found->second);
    }
    return out;
  }();
  return parsed;
}

// The kind of an asset by its name: what is between the prefix and the last '_' (its number).
std::string_view KindOf(std::string_view name) {
  if (!name.starts_with(kNamePrefix)) return {};
  name.remove_prefix(kNamePrefix.size());
  const size_t last = name.rfind('_');
  return last == std::string_view::npos ? std::string_view() : name.substr(0, last);
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

using Json = nlohmann::ordered_json;

uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

std::string Hex(std::span<const uint8_t> bytes) {
  std::string text;
  text.reserve(bytes.size() * 2);
  for (const uint8_t b : bytes) text += std::format("{:02x}", b);
  return text;
}

// The json object a member's path leads to, made as it goes ("data[3].preference": the 4th object of "data"), and the
// key of the member's own value in it.
Json& Slot(Json& object, std::string_view path) {
  Json* at = &object;
  while (true) {
    const size_t dot = path.find('.');
    std::string_view step = path.substr(0, dot);
    size_t index = SIZE_MAX;
    if (const size_t open = step.find('['); open != std::string_view::npos && step.back() == ']') {
      std::from_chars(step.data() + open + 1, step.data() + step.size() - 1, index);
      step = step.substr(0, open);
    }
    Json& next = (*at)[std::string(step)];
    if (index != SIZE_MAX) {
      while (next.size() <= index) next.push_back(Json::object());
      at = &next[index];
    } else {
      at = &next;
    }
    if (dot == std::string_view::npos) return *at;
    path.remove_prefix(dot + 1);
  }
}

class Writer {
 public:
  Writer(std::span<const uint8_t> data, const AidNames& aids) : data_(data), aids_(aids), covered_(data.size(), false) {}

  const std::string& problem() const { return problem_; }
  uint32_t members() const { return members_; }

  void Fill(const Part& part, Json& object) {
    for (const Base& base : part.bases) Fill(*base.part, object[base.member]);
    for (const Member& member : part.members) Value(member, Slot(object, member.path));
  }

  // The runs of bytes no member covers, by their offset, as hex.
  Json Unnamed(uint32_t* bytes) const {
    Json out = Json::object();
    *bytes = 0;
    for (size_t at = 0; at < data_.size();) {
      if (covered_[at]) {
        ++at;
        continue;
      }
      size_t end = at;
      while (end < data_.size() && !covered_[end]) ++end;
      out[std::format("+0x{:x}", at)] = Hex(data_.subspan(at, end - at));
      *bytes += uint32_t(end - at);
      at = end;
    }
    return out;
  }

 private:
  void Fail(std::string why) {
    if (problem_.empty()) problem_ = std::move(why);
  }

  void Value(const Member& member, Json& out) {
    const uint32_t bytes = member.scalar->width * member.count;
    if (member.offset + uint64_t(bytes) > data_.size()) {
      Fail(std::format("{}: the asset ends before it (+0x{:X}, {} bytes, the asset {})", member.path, member.offset, bytes, data_.size()));
      return;
    }
    for (uint32_t i = 0; i < bytes; ++i) {
      if (covered_[member.offset + i]) Fail(std::format("{}: its bytes are another member's too", member.path));
      covered_[member.offset + i] = true;
    }
    ++members_;
    const uint8_t* p = data_.data() + member.offset;
    if (member.scalar->scalar == Scalar::kChar) {
      const auto end = std::find(p, p + member.count, uint8_t(0));
      if (!std::all_of(end, p + member.count, [](uint8_t b) { return b == 0; }) || !std::all_of(p, end, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) {
        Fail(std::format("{}: its bytes are not text", member.path));
      }
      out = std::string(p, end);
      return;
    }
    if (!member.array) {
      out = One(*member.scalar, p);
      return;
    }
    out = Json::array();
    for (uint32_t i = 0; i < member.count; ++i) out.push_back(One(*member.scalar, p + i * member.scalar->width));
  }

  Json One(const ScalarName& scalar, const uint8_t* p) const {
    switch (scalar.scalar) {
      case Scalar::kU8: return p[0];
      case Scalar::kI8: return int8_t(p[0]);
      case Scalar::kU16: return LoadBigU16(p);
      case Scalar::kI16: return int16_t(LoadBigU16(p));
      case Scalar::kU32: return LoadBigU32(p);
      case Scalar::kI32: return int32_t(LoadBigU32(p));
      case Scalar::kF32: return FloatJson(LoadBigU32(p));
      case Scalar::kAid: {
        const uint64_t aid = LoadBigU64(p);
        if (aid == 0) return "";
        const auto found = aids_.find(aid);
        return found != aids_.end() ? found->second : AidText(aid);
      }
      case Scalar::kChar: break;
    }
    return nullptr;
  }

  std::span<const uint8_t> data_;
  const AidNames& aids_;
  std::vector<bool> covered_;
  std::string problem_;
  uint32_t members_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string StatsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({StatsFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = StatsFile(work.owner);
  file.asset = work.owner.name;
  const Parts& parts = AllParts();
  const std::string_view kind = KindOf(work.owner.name);
  const auto found = parts.kinds.find(kind);
  if (!parts.problem.empty()) {
    file.problem = parts.problem;
  } else if (work.caff.assets.size() != 1) {
    file.problem = std::format("a stats caff holds {} assets, not one", work.caff.assets.size());
  } else if (found == parts.kinds.end()) {
    file.problem = std::format("no stats record is of the kind \"{}\"", kind);
  }
  if (!file.problem.empty()) {
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  Writer writer(data, work.aid_names);
  Json record = Json::object();
  writer.Fill(*found->second, record);
  if (!writer.problem().empty()) {
    file.problem = std::format("kind \"{}\": {}", kind, writer.problem());
    files.push_back(std::move(file));
    return;
  }
  uint32_t unnamed = 0;
  Json json = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", kind}, {"size", data.size()}};
  json["record"] = std::move(record);
  json["unnamed"] = writer.Unnamed(&unnamed);
  const std::string text = json.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", kind}, {"size", data.size()}, {"members", writer.members()}, {"unnamed", unnamed}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "kind", "size", "members", "unnamed"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), facts.value("kind", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("members", 0)), std::to_string(facts.value("unnamed", 0))};
}

// The assets of each kind, and how much of them the records name.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint32_t> kinds;
  uint64_t bytes = 0, unnamed = 0, members = 0;
  for (const OutputRecord* record : outputs) {
    ++kinds[record->facts.value("kind", "")];
    bytes += record->facts.value("size", 0);
    unnamed += record->facts.value("unnamed", 0);
    members += record->facts.value("members", 0);
  }
  summary.lines.push_back(std::format("Stats: {} assets in {} kinds, {} members, {} of {} bytes named by the records", outputs.size(), kinds.size(), members, bytes - unnamed, bytes));
  summary.notes_title = "stats kinds (assets)";
  for (const auto& [kind, count] : kinds) summary.notes.push_back(std::format("{}: {}", kind, count));
}

}  // namespace

extern const Converter kStatsPinataConverter;
const Converter kStatsPinataConverter{
    .name = "statspinata",
    .option = "statspinata",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"statspinata.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
