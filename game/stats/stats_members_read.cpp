// stats_members_read, native: the stats members other modules read through an accessor of their own because the
// original read them inline from the asset (the accessors their pending headers declared, link stubs until the stats
// assets became records; stats_members_read.h). Each reads the named member of the record of the kind its callers
// pass; there is no stage 1 function to mark, the reads being inline in the callers' code. The comment of each names
// where the console's asset holds the member, as the callers' stage 1 code reads it.

#include "game/stats/stats_members_read.h"

#include <bit>
#include <cstring>

#include "game/stats/stats.h"
#include "game/stats/stats_pending.h"

namespace detip::native::stats {

namespace {

// The tag classes whose records differ past the actor part (supportPinataTagClass_e).
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHelper = 2;

// The records of the actor kinds, from the common part each starts with.
const statsActorCommon_s* Actor(const statsCommon_s* stats) {
  return StatsAs<statsActorCommon_s>(stats);
}

const statsActorAnimal_s* Animal(const statsCommon_s* stats) {
  return StatsAs<statsActorAnimal_s>(stats);
}

const statsActorHelper_s* Helper(const statsCommon_s* stats) {
  return StatsAs<statsActorHelper_s>(stats);
}

// The tag class of a record (by its own tag).
int32_t ClassOf(const statsCommon_s* stats) {
  return support::supportPinataTagClassify(stats->ownTag);
}

// A word of an actor's record past the actor part, where an animal's and a helper's records hold different members:
// the animal's or the helper's, and zero for a record of any other kind (shorter than the place the original reads,
// or a kind no caller hands over).
template <typename Value, typename AnimalRead, typename HelperRead>
Value ByActorKind(const statsCommon_s* stats, AnimalRead animal, HelperRead helper) {
  switch (ClassOf(stats)) {
    case kClassAnimal: return animal(*Animal(stats));
    case kClassHelper: return helper(*Helper(stats));
    default: return Value{};
  }
}

// An aid's eight bytes as one doubleword (only tested against zero by the callers).
uint64_t AidWord(const uint8_t* aid) {
  uint64_t word = 0;
  std::memcpy(&word, aid, sizeof(word));
  return word;
}

// The low half of the game level word (the console's half word at +670).
uint32_t LowHalf(int32_t word) {
  return static_cast<uint32_t>(word) & 0xFFFFu;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// statsCommon_s
// ---------------------------------------------------------------------------------------------------------------------

// statsCommonGetPartTagA(stats), statsCommonGetPartTagB(stats): the two tags an egg is made of (its produce and its
// special produce, +852 and +856 on the console), read by supportPinataTagIsUsable's egg test.
int32_t statsCommonGetPartTagA(const statsCommon_s* stats) {
  return StatsAs<statsAvatarEgg_s>(stats)->produceDb;
}

int32_t statsCommonGetPartTagB(const statsCommon_s* stats) {
  return StatsAs<statsAvatarEgg_s>(stats)->specialProduceDb;
}

// statsCommonGetIsTotemPiece(stats): whether a prop is a piece of a totem pole (+860 on the console).
uint32_t statsCommonGetIsTotemPiece(const statsCommon_s* stats) {
  return static_cast<uint32_t>(StatsAs<statsAvatarProp_s>(stats)->isTotemPiece);
}

// statsCommonGetPartTag(stats): the tag a seed grows (its produce, +892 on the console), read by
// supportPinataTagIsUsable's seed test.
int32_t statsCommonGetPartTag(const statsCommon_s* stats) {
  return StatsAs<statsAvatarSeed_s>(stats)->produceDb;
}

// The asset ids of the common part: the callout (+592), the ability table (actionAbilities, +600), the action groups
// (actionInterface, +608) and the expression params (+616).
const uint8_t* statsCommonGetCalloutAid(const statsCommon_s* stats) {
  return stats->callout;
}

const uint8_t* statsCommonGetAbilitiesAid(const statsCommon_s* stats) {
  return stats->actionAbilities;
}

const uint8_t* statsCommonGetActionGroupsAid(const statsCommon_s* stats) {
  return stats->actionInterface;
}

const uint8_t* statsCommonGetExpressionAid(const statsCommon_s* stats) {
  return stats->expression;
}

// The aid at +856 of a pinata avatar's stats, which the hits open as the group of tags they name: for a home its users
// group (usersAid). The original reads that word inline whatever the stats' kind.
const uint8_t* statsCommonGetHitGroupAid(const statsCommon_s* stats) {
  return StatsAs<statsAvatarHome_s>(stats)->usersAid;
}

// The journal model flag, which picks the journal's model aid format (useOwnModel, +624).
uint32_t statsCommonGetJournalModel(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->useOwnModel);
}

// Nonzero for an object a ruffian may go for (canBeAttackedByRuffian, +628).
int32_t statsCommonGetRuffianTargetable(const statsCommon_s* stats) {
  return stats->canBeAttackedByRuffian;
}

// The price (+632): a juice's basic value, an animal's basic cost, a helper's hiring wage, a shop's price.
int32_t statsCommonGetBasicValue(const statsCommon_s* stats) {
  return stats->pricing.price;
}

int32_t statsAnimalGetBasicCost(const statsCommon_s* stats) {
  return stats->pricing.price;
}

int32_t statsCommonGetHelperWage(const statsCommon_s* stats) {
  return stats->pricing.price;
}

uint32_t statsCommonGetShopPrice(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->pricing.price);
}

// The booty an avatar of the kind drops (+636).
uint32_t statsCommonGetBooty(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->pricing.booty);
}

// The buying rate (+640): a helper's wage scale, a shop's rate.
float statsCommonGetHelperWageScale(const statsCommon_s* stats) {
  return stats->pricing.buyRate;
}

float statsCommonGetShopBuyRate(const statsCommon_s* stats) {
  return stats->pricing.buyRate;
}

// Whether the kind takes its parent's scale rather than its own (inheritParentModelScale, +648): the juice's fixed
// scale, a produce item's producer's scale, the cocoon's use of the game scale as it is.
uint32_t statsCommonGetFixedScale(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->inheritParentModelScale);
}

int32_t statsCommonGetTakesProducerScale(const statsCommon_s* stats) {
  return stats->inheritParentModelScale;
}

uint32_t statsGetUseGameScale(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->inheritParentModelScale);
}

// The scale the kind is drawn at (drawnScale, +652): the juice's and a sweet's scale, an animal's in the lobby, the
// avatar viewer's, the move and jump scale, the podium size, the mating scale, the game scale.
float statsCommonGetScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

float statsAnimalGetScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

float statsCommonGetAvatarViewerScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

float statsCommonGetMoveScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

float statsCommonGetPodiumSize(const statsCommon_s* record) {
  return record->drawnScale;
}

float statsActorAnimalGetMateScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

float statsGetGameScale(const statsCommon_s* stats) {
  return stats->drawnScale;
}

// The count of good sweets an avatar breaks into (numberSweets, +664).
int32_t statsCommonGetGoodSweetCount(const statsCommon_s* stats) {
  return stats->numberSweets;
}

// The game level word (gameLevel, +668), whose low half the callers take: the size class, the level of an animal, the
// stat value of a tag of class 37, a sort rank, a pest's sweet count index, an owner's visit count, a plant's drain
// kind (1: it drains faster in the rain).
uint32_t statsCommonGetSizeClass(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsAnimalGetWord668(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsGetAnimalLevelWord(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsActorAnimalGetLevelWord(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsCommonGetStatValue(const statsCommon_s* common) {
  return static_cast<uint32_t>(common->gameLevel);
}

uint32_t statsCommonGetSortRank(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsCommonGetSweetCountIndex(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

uint32_t statsCommonGetVisitCount(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->gameLevel);
}

// Without stats the original reads guest address 668 (zero).
uint32_t statsCommonGetDrainKind(const statsCommon_s* stats) {
  return stats != nullptr ? static_cast<uint32_t>(stats->gameLevel) : 0u;
}

// A stats asset's sort order: the low half of the game level word (the console's half word at +670).
uint32_t statsCommonGetSortOrder(const statsCommon_s* stats) {
  return LowHalf(stats->gameLevel);
}

// A pinata's break size (objectStrength, +672).
uint32_t statsCommonGetBreakSize(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->objectStrength);
}

// The hour an interest wakes after (noveltyTime, +676).
float statsCommonGetWakeHour(const statsCommon_s* stats) {
  return stats->noveltyTime;
}

// Whether the kind stays out of the A star when inserted (hasPathObjectButNoAStarOccupancy, +680).
uint32_t statsCommonGetStaysHidden(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->hasPathObjectButNoAStarOccupancy);
}

// The path object's occupancy model (+688), its volume mask (+692) and the A star representation (+700).
uint32_t statsCommonGetPathOccupancyModel(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->aStarOccupancyModel);
}

uint32_t statsCommonGetPathVolumeMask(const statsCommon_s* stats) {
  return stats->aStarVolumeMask;
}

uint32_t statsGetAStarRepresentation(const statsCommon_s* stats) {
  return static_cast<uint32_t>(stats->aStarRepresentation);
}

// The trigger and its radius (+712, +716), the avatar trigger and its radius (+720, +724).
int32_t statsCommonGetTrigger(const statsCommon_s* stats) {
  return stats->hasTrigger;
}

float statsCommonGetTriggerRadius(const statsCommon_s* stats) {
  return stats->triggerRange;
}

int32_t statsCommonGetTriggerAvatar(const statsCommon_s* stats) {
  return stats->activateTriggers;
}

float statsCommonGetTriggerAvatarRadius(const statsCommon_s* stats) {
  return stats->activateTriggerRange;
}

// statsCommonLowerWord8(stats): the journal's retail quirk: it lowers a stats unit's use count through the stats
// instead, the word at +8 of the record, which is the fifth to eighth characters of the stats' name (a big endian word
// there). The name changes as it did on the console.
void statsCommonLowerWord8(statsCommon_s* stats) {
  auto* at = reinterpret_cast<uint8_t*>(stats->name + 4);
  uint32_t word = (uint32_t(at[0]) << 24) | (uint32_t(at[1]) << 16) | (uint32_t(at[2]) << 8) | uint32_t(at[3]);
  word -= 1u;
  at[0] = static_cast<uint8_t>(word >> 24);
  at[1] = static_cast<uint8_t>(word >> 16);
  at[2] = static_cast<uint8_t>(word >> 8);
  at[3] = static_cast<uint8_t>(word);
}

// ---------------------------------------------------------------------------------------------------------------------
// statsActorCommon_s
// ---------------------------------------------------------------------------------------------------------------------

// The actor's asset filters: its turning circle (+752), sleep effect (+760) and entry point (+768).
const uint8_t* statsCommonGetTurningCircleAid(const statsCommon_s* stats) {
  return Actor(stats)->assetFilters.turningCircleFilter;
}

const uint8_t* statsActorCommonGetSleepAid(const statsCommon_s* stats) {
  return Actor(stats)->assetFilters.sleepFxEmitter;
}

const uint8_t* statsCommonGetEntryPointAid(const statsCommon_s* stats) {
  return Actor(stats)->assetFilters.entryPoint;
}

// The special ability's parameters (abilityParamsAID, +1464): the ability's, a distraction's, the special on target
// state's; zero for a species with none.
const uint8_t* statsActorAnimalGetAbilityAid(const statsCommon_s* stats) {
  return Actor(stats)->specialAbility.abilityParamsAID;
}

const uint8_t* statsActorCommonGetSpecialAbilityAid(const statsActorCommon_s* stats) {
  return stats->specialAbility.abilityParamsAID;
}

const uint8_t* statsCommonGetDistractionAid(const statsCommon_s* stats) {
  return Actor(stats)->specialAbility.abilityParamsAID;
}

const uint8_t* statsGetSpecialParamsAid(const statsCommon_s* stats) {
  return Actor(stats)->specialAbility.abilityParamsAID;
}

uint64_t statsAnimalGetSpecialAbilityAid(const statsCommon_s* stats) {
  return AidWord(Actor(stats)->specialAbility.abilityParamsAID);
}

// The special ability's unlimited uses (+1472), uses a day (+1476), automatic use (+1480) and automatic ability
// (+1484).
uint32_t statsAnimalGetSpecialAbilityUnlimited(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->specialAbility.hasUnlimitedUses);
}

uint8_t statsAnimalGetSpecialAbilityUses(const statsCommon_s* stats) {
  return Actor(stats)->specialAbility.usesPerDay;
}

uint32_t statsAnimalGetSpecialAbilityAutomatic(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->specialAbility.automaticAbility);
}

int32_t statsAnimalGetAutoAbilityId(const statsCommon_s* stats) {
  return Actor(stats)->specialAbility.automaticAbilityId;
}

// The movement: the player controlled walk's run anim speed maximum (+1076), the default running speed (+1256) and the
// fly take off distance (+1276).
float statsCommonGetPlayerWalkRunAnimSpeedMax(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.playerControlled.walk.runAnimSpeedMax;
}

float statsCommonGetRunDefaultSpeed(const statsCommon_s* stats) {
  return Actor(stats)->movement.runTime.speeds.walk.defaultRun;
}

float statsCommonGetFlyTakeOffDistance(const statsCommon_s* stats) {
  return Actor(stats)->movement.runTime.fly.takeOffDistance;
}

// The meander (+1128 the final step, which the callers also take as a speed and a radius; +1132 and +1136 the least
// and most steps, its direction variation).
float statsCommonGetMeanderSpeed(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.meander.minDistance;
}

float* statsActorAnimalGetWanderRadius(statsActorAnimal_s* stats) {
  return &stats->actorCommon.movement.db.meander.minDistance;
}

float* statsActorCommonGetMeanderArriveRadius(statsActorCommon_s* stats) {
  return &stats->movement.db.meander.minDistance;
}

float statsActorMovementGetMeanderStep(const statsActorMovement_s* movement) {
  return movement->db.meander.minDistance;
}

float statsActorMovementGetMeanderMin(const statsActorMovement_s* movement) {
  return movement->db.meander.directionVariation.min;
}

float statsActorMovementGetMeanderMax(const statsActorMovement_s* movement) {
  return movement->db.meander.directionVariation.max;
}

// The path sizes of the three ways about (+892 walking, +908 climbing, 3 for none, +940 flying): the home target
// types and the waypoint tags. A seed's +892 is the plant it grows, which the garden budget takes as the item's tag.
int32_t statsCommonGetHomeTargetsWalk(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.walk.pathSize;
}

int32_t statsCommonGetHomeTargetsKind3(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.climb.climbSize;
}

int32_t statsCommonGetHomeTargetsFly(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.pathSize;
}

// The tag an item stands for: a seed's produce, an actor's walking path size (the waypoints), zero for the kinds no
// caller hands over.
int32_t statsCommonGetItemTag(const statsCommon_s* stats) {
  constexpr int32_t kClassSeed = 28;
  switch (ClassOf(stats)) {
    case kClassSeed: return StatsAs<statsAvatarSeed_s>(stats)->produceDb;
    case kClassAnimal:
    case kClassHelper: return Actor(stats)->movement.db.walk.pathSize;
    default: return 0;
  }
}

int32_t statsCommonGetClimbTag(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.climb.climbSize;
}

int32_t statsCommonGetFlyTag(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.pathSize;
}

int32_t statsCommonGetClimbKind(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.climb.climbSize;
}

int32_t* statsActorCommonGetClimbKind(statsActorCommon_s* stats) {
  return &stats->movement.db.climb.climbSize;
}

int32_t statsPinataGetClimbKind(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.climb.climbSize;
}

// Nonzero: the actor perches only when level (+916).
int32_t* statsActorCommonGetPerchLevel(statsActorCommon_s* stats) {
  return &stats->movement.db.climb.perchUprightOnly;
}

// The run speed scale (the fly turn rate, +924).
float statsCommonGetRunSpeedScale(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.turnRate;
}

int32_t statsPinataGetPerchKind(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.pathSize;
}

int32_t statsCommonGetFlightTargetSize(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.pathSize;
}

// How far ahead a flyer looks for its perch (the fly's landing distance, +1284).
float statsCommonGetFlightPerchAhead(const statsCommon_s* stats) {
  return Actor(stats)->movement.runTime.fly.landingDistance;
}

// Nonzero for a flyer, one that perches (+944).
int32_t statsActorCommonGetCanFly(const statsActorCommon_s* stats) {
  return stats->movement.db.fly.canPerch;
}

int32_t statsPinataGetCanPerch(const statsCommon_s* stats) {
  return Actor(stats)->movement.db.fly.canPerch;
}

// The fly movement's flight model (+948).
const statsActorMovementFlightModel_s* statsActorMovementGetFlightModel(const statsActorCommon_s* stats) {
  return &stats->movement.db.fly.flightModel;
}

// The eyesight's range (+1296): how far the actor sees, searches for food and things, finds its interests, coins,
// plants and climbing targets.
float statsActorGetEyesightRange(const statsActorCommon_s* stats) {
  return stats->senses.eyesight.range;
}

const float* statsActorCommonGetRange(const statsActorCommon_s* stats) {
  return &stats->senses.eyesight.range;
}

float* statsActorCommonGetSearchRadius(statsActorCommon_s* stats) {
  return &stats->senses.eyesight.range;
}

float statsCommonGetSearchRadius(const statsCommon_s* stats) {
  return Actor(stats)->senses.eyesight.range;
}

float* statsCommonGetSearchRadius(statsCommon_s* stats) {
  return &StatsAs<statsActorCommon_s>(stats)->senses.eyesight.range;
}

float* statsActorAnimalGetSearchRadius(statsCommon_s* stats) {
  return &StatsAs<statsActorCommon_s>(stats)->senses.eyesight.range;
}

float* statsActorAnimalGetSearchRange(statsActorAnimal_s* stats) {
  return &stats->actorCommon.senses.eyesight.range;
}

float statsCommonGetInterestRange(const statsCommon_s* stats) {
  return Actor(stats)->senses.eyesight.range;
}

float statsCommonGetFoodSearchRadius(const statsCommon_s* stats) {
  return Actor(stats)->senses.eyesight.range;
}

// The hearing's range, the reach of a farm (+1300), and the path's personal space (+1304).
float statsAnimalGetFarmReach(const statsCommon_s* stats) {
  return Actor(stats)->senses.hearing.range;
}

float statsActorGetPathSpeed(const statsActorCommon_s* stats) {
  return stats->senses.pathMovement.personalSpaceRadius;
}

// The trample option mask (+1308): the trample strategy's mask, and the word AtHome's release and a failed home visit
// take.
const uint32_t* statsActorCommonGetTrampleMask(const statsActorCommon_s* stats) {
  return &stats->trample.optionMask;
}

uint32_t* statsActorCommonGetRestTimer(statsActorCommon_s* stats) {
  return &stats->trample.optionMask;
}

uint32_t statsCommonGetHomeRetryWord(const statsCommon_s* stats) {
  return Actor(stats)->trample.optionMask;
}

// The actor's logical size (+1312): the byte the lobby replies with and the params count.
uint8_t statsAnimalGetByte1312(const statsCommon_s* stats) {
  return Actor(stats)->attributes.logicalSize;
}

uint8_t statsCommonGetParamsCount(const statsCommon_s* stats) {
  return Actor(stats)->attributes.logicalSize;
}

// The illness: its least and most recovery hours (+1316, +1320) and whether it never gets sick (+1328, which the fight
// also takes as a loss that disappoints).
float statsAnimalGetSickTimeMin(const statsCommon_s* stats) {
  return Actor(stats)->attributes.illness.minRecoveryTime;
}

float statsAnimalGetSickTimeMax(const statsCommon_s* stats) {
  return Actor(stats)->attributes.illness.maxRecoveryTime;
}

uint32_t statsAnimalGetNeverSick(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->attributes.illness.neverGetsSick);
}

int32_t statsCommonGetFightLossDisappoints(const statsCommon_s* stats) {
  return Actor(stats)->attributes.illness.neverGetsSick;
}

// The fight data: the projectile's tag (+1352, also the fight's bundle tag), the stand apart distance (+1356, the
// pounce range), the audience distance (+1360), the attack time (+1364, the projectile's flight time), the gravity
// (+1368), the block probability (+1372), the fight ability (+1376) and the aggression (+1377).
int32_t statsCommonGetProjectileTag(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.projectileTag;
}

int32_t statsCommonGetFightTag(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.projectileTag;
}

int32_t statsActorGetFightBundleTag(const statsActorCommon_s* stats) {
  return stats->attributes.fightData.projectileTag;
}

int32_t statsCommonGetFightBundleTag(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.projectileTag;
}

float statsCommonGetPounceRange(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.standApart;
}

float statsCommonGetFightAudienceDistance(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.audienceDistance;
}

float statsCommonGetProjectileTime(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.attackTimePeriod;
}

float statsCommonGetProjectileGravity(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.gravityValue;
}

float statsActorGetBlockChance(const statsActorCommon_s* stats) {
  return stats->attributes.fightData.blockProbability;
}

uint8_t statsCommonGetFightAbility(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.fightAbility;
}

uint8_t statsCommonGetAggression(const statsCommon_s* stats) {
  return Actor(stats)->attributes.fightData.aggression;
}

// The response to being watered (+1380: 1 enjoys it, 2 dislikes it; a fight's knock reaction reads the same word) and
// to being hit by a falling avatar (+1384).
int32_t statsCommonGetFightKnockReaction(const statsCommon_s* stats) {
  return Actor(stats)->attributes.watered.response;
}

int32_t statsCommonGetWateredResponse(const statsCommon_s* stats) {
  return Actor(stats)->attributes.watered.response;
}

uint32_t statsActorAnimalGetWateringCanReaction(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->attributes.watered.response);
}

int32_t statsCommonGetHitByFallingResponse(const statsCommon_s* stats) {
  return Actor(stats)->attributes.hitByFallingAvatar.response;
}

// The walk into home size and scale (+1388, +1392): the least scale a pinata shrinks to on a path and the distance one
// scale step covers.
float statsActorGetPathScaleMin(const statsActorCommon_s* stats) {
  return stats->attributes.walkIntoHomeSize;
}

float statsActorGetPathScaleReach(const statsActorCommon_s* stats) {
  return stats->attributes.walkIntoHomeScale;
}

float statsCommonGetPathScale(const statsCommon_s* stats) {
  return Actor(stats)->attributes.walkIntoHomeSize;
}

// Whether the pinata can talk to the player (+1396) and the free nodes it needs (+1400).
int32_t statsActorGetCanTalk(const statsActorCommon_s* stats) {
  return stats->attributes.canTalkToPlayer;
}

uint16_t statsActorGetRequiredFreeSurfaceUnits(const statsActorCommon_s* stats) {
  return stats->attributes.requiredFreeNodes;
}

// The egg reaction distance, how near the animal likes things (+1404).
float statsAnimalGetLikesDistance(const statsCommon_s* stats) {
  return Actor(stats)->attributes.eggReactionDistance;
}

// The body: its width scale (+1408, the height scale), the switches whose hit volumes give it its radius (+1412) and
// the radius' scale (+1416).
float statsCommonGetHeightScale(const statsCommon_s* stats) {
  return Actor(stats)->attributes.bodyWidthScale;
}

uint32_t statsCommonGetBodyRadiusSwitchMask(const statsCommon_s* stats) {
  return Actor(stats)->attributes._bodyRadius.volumeLabelMask;
}

float statsCommonGetBodyRadiusScale(const statsCommon_s* stats) {
  return Actor(stats)->attributes._bodyRadius.volumeScaleFactor;
}

// Whether the happy meter is off (+1420): the happy meter's wildcard default, no recalculation on insertion, and a
// resident message that changes nothing.
uint32_t statsCommonGetHappyMeterWildcardDefault(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->attributes.disableHappyMeter);
}

uint32_t statsCommonGetNoHappyMeterRecalc(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->attributes.disableHappyMeter);
}

int32_t statsCommonGetNoResidency(const statsCommon_s* stats) {
  return Actor(stats)->attributes.disableHappyMeter;
}

// The effects' scale (+1424: the halo's, the sick and sleep effects') and the float icon's height (+1428).
float statsCommonGetHaloScale(const statsCommon_s* stats) {
  return Actor(stats)->fxScale;
}

float statsGetFxScale(const statsCommon_s* stats) {
  return Actor(stats)->fxScale;
}

float statsCommonGetFloatIconHeight(const statsCommon_s* stats) {
  return Actor(stats)->floatIconHeight;
}

// The hit triangle the hit resolver edits the body's with (+1432: width, length, forwards offset, front and back
// sphere radii, then the pitch and roll ranges in degrees).
const statsActorCommonHitTriangle_s* statsCommonGetHitResolverEdit(const statsCommon_s* stats) {
  return &Actor(stats)->hitTriangle;
}

// The cursor abilities of a resident (+1488 walk and run, +1492 romance) and of a visitor (+1496, +1500).
uint32_t statsCommonGetResidentWalkAbility(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->cursorAbilities.resident.selectedByCursor);
}

uint32_t statsCommonGetResidentRomanceAbility(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->cursorAbilities.resident.direct);
}

uint32_t statsCommonGetVisitorWalkAbility(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->cursorAbilities.nonResident.selectedByCursor);
}

uint32_t statsCommonGetVisitorRomanceAbility(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->cursorAbilities.nonResident.direct);
}

// The wander: its destination range (+1504 near, +1508 far: a move radius, a roaming spot's scales), its retry range
// (+1512, +1516) and whether it never runs (+1520).
float statsCommonGetMoveRadius(const statsCommon_s* stats) {
  return Actor(stats)->wander.destinationRange.min;
}

float* statsActorCommonGetWanderRangeMin(statsActorCommon_s* stats) {
  return &stats->wander.destinationRange.min;
}

float* statsActorCommonGetWanderRangeMax(statsActorCommon_s* stats) {
  return &stats->wander.destinationRange.max;
}

float statsActorCommonGetRoamCloseScale(const statsActorCommon_s* stats) {
  return stats->wander.destinationRange.min;
}

float statsActorCommonGetRoamFarScale(const statsActorCommon_s* stats) {
  return stats->wander.destinationRange.max;
}

float statsPinataGetWanderNear(const statsCommon_s* stats) {
  return Actor(stats)->wander.destinationRange.min;
}

float statsPinataGetWanderFar(const statsCommon_s* stats) {
  return Actor(stats)->wander.destinationRange.max;
}

float* statsActorCommonGetRetryRangeMin(statsActorCommon_s* stats) {
  return &stats->wander.retryRange.min;
}

float* statsActorCommonGetRetryRangeMax(statsActorCommon_s* stats) {
  return &stats->wander.retryRange.max;
}

float* statsActorCommonGetWanderRange(statsActorCommon_s* stats) {
  return &stats->wander.retryRange.max;
}

int32_t* statsActorCommonGetSlowWander(statsActorCommon_s* stats) {
  return &stats->wander.neverUseRunAnim;
}

// The water level, the actor's scale (+1524), the hours its time line may start between (+1528, +1532) and whether it
// can burn, the growth flag (+1536).
float statsCommonGetActorScale(const statsCommon_s* stats) {
  return Actor(stats)->waterLevel;
}

float statsCommonGetTimeLineEarliestHour(const statsCommon_s* stats) {
  return Actor(stats)->cycleOffset.min;
}

float statsCommonGetTimeLineLatestHour(const statsCommon_s* stats) {
  return Actor(stats)->cycleOffset.max;
}

uint32_t statsAnimalGetHasGrowth(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Actor(stats)->canBurn);
}

// ---------------------------------------------------------------------------------------------------------------------
// Past the actor part: an animal's and a helper's records differ
// ---------------------------------------------------------------------------------------------------------------------

// The gates (+1648, +1652): a helper paths through them and closes them after it; an animal's record holds its mate
// data's tune and transform tag there, which the original reads as the same flags.
uint32_t statsCommonGetUsesGatePaths(const statsCommon_s* stats) {
  return ByActorKind<uint32_t>(stats, [](const statsActorAnimal_s& s) { return s.mateData.mateTune; }, [](const statsActorHelper_s& s) { return static_cast<uint32_t>(s.canPathThroughGates); });
}

int32_t statsActorAnimalGetPathsThroughGates(const statsCommon_s* stats) {
  return static_cast<int32_t>(statsCommonGetUsesGatePaths(stats));
}

int32_t statsCommonGetGateTimeout(const statsCommon_s* stats) {
  return static_cast<int32_t>(statsCommonGetUsesGatePaths(stats));
}

int32_t statsCommonGetOpensGates(const statsCommon_s* stats) {
  return ByActorKind<int32_t>(stats, [](const statsActorAnimal_s& s) { return s.mateData.transformToTag; }, [](const statsActorHelper_s& s) { return s.closeGateAfterPassing; });
}

// A helper's speed modifiers when angry (+1824) and working overtime (+1828); an animal's illness probability
// increment and value added a day there.
float statsCommonGetAngrySpeedModifier(const statsCommon_s* stats) {
  return ByActorKind<float>(stats, [](const statsActorAnimal_s& s) { return s.lifecycle.illnessProbabilityIncrement; }, [](const statsActorHelper_s& s) { return s.speedModification.isAngry; });
}

float statsCommonGetOvertimeSpeedModifier(const statsCommon_s* stats) {
  return ByActorKind<float>(stats, [](const statsActorAnimal_s& s) { return s.lifecycle.valueAddedPerDay; }, [](const statsActorHelper_s& s) { return s.speedModification.isWorkingOvertime; });
}

// The cash a helper wants for each happy meter event (+1832 to +1844, its give money divisions); an animal's record
// holds its parent urgency and three influences there (their words).
int32_t statsActorGetCashLevel(const statsActorCommon_s* stats, uint32_t level) {
  return ByActorKind<int32_t>(&stats->common, [level](const statsActorAnimal_s& s) {
    const float words[] = {s.maximumParentUrgency, s.imapInfluences.foodPositive, s.imapInfluences.foodNegative, s.imapInfluences.friendFoePositive};
    return std::bit_cast<int32_t>(words[level & 3u]);
  }, [level](const statsActorHelper_s& s) {
    const int32_t divisions[] = {s.giveMoney.division0, s.giveMoney.division1, s.giveMoney.division2, s.giveMoney.division3};
    return divisions[level & 3u];
  });
}

// The coins a whacked helper drops (+1848 the least, +1852 the most); an animal's record holds its foe influence and
// wander staleness there (their words).
int32_t statsAnimalGetMoneyMin(const statsCommon_s* stats) {
  return ByActorKind<int32_t>(stats, [](const statsActorAnimal_s& s) { return std::bit_cast<int32_t>(s.imapInfluences.friendFoeNegative); }, [](const statsActorHelper_s& s) { return s.droppedCoins.min; });
}

int32_t statsAnimalGetMoneyMax(const statsCommon_s* stats) {
  return ByActorKind<int32_t>(stats, [](const statsActorAnimal_s& s) { return std::bit_cast<int32_t>(s.imapStrategies.imapWander.staleDuration); }, [](const statsActorHelper_s& s) { return s.droppedCoins.max; });
}

// Whether a helper lets animals interact with it (+2120); an animal's record holds its pest's secondary behaviour limit
// there.
int32_t* statsActorAnimalGetHelpersMayInteract(statsActorAnimal_s* stats) {
  statsCommon_s* common = &stats->actorCommon.common;
  if (ClassOf(common) == kClassHelper) {
    return &StatsAs<statsActorHelper_s>(common)->canInteractWithAnimals;
  }
  return &stats->pest.secondaryBehaviourLimitPerVisit;
}

// An eater's diet bits (+2052: bit 2 weeds hurt it, seeds heal it; the kinds of flower head that draw it): an animal's
// eat record's first word (the beta's treatToadstoolAsPoisonous); a helper's record holds zero there (the end of its
// intro cue's name), and the original reads guest address 2052 (zero) without stats.
uint32_t statsActorAnimalGetDiet(const statsCommon_s* stats) {
  if (stats == nullptr) {
    return 0;
  }
  return ByActorKind<uint32_t>(stats, [](const statsActorAnimal_s& s) { return static_cast<uint32_t>(s.eat.treatToadstoolAsPoisonous); }, [](const statsActorHelper_s&) { return 0u; });
}

// ---------------------------------------------------------------------------------------------------------------------
// statsActorHelper_s
// ---------------------------------------------------------------------------------------------------------------------

// A helper's seed launch: the launch yaw (+1636), the launch kind (+1640, the targets it looks for) and the seed
// exclusion radius (+1644).
float statsCommonGetSeedLaunchYaw(const statsCommon_s* stats) {
  return Helper(stats)->seed.maxLaunchingYaw;
}

uint32_t statsCommonGetSeedLaunchKind(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Helper(stats)->seed.numTrgPosToLookFor);
}

float statsCommonGetSeedExclusionRadius(const statsCommon_s* stats) {
  return Helper(stats)->seed.exclusionRadius;
}

// A helper's gossip filter (+1656; the gossip's class 2, which the stage 1 code calls the animal class) and its speech
// phrase filter (+1856, the speakers 398 and 399).
const char* statsActorAnimalGetGossipPattern(const statsCommon_s* stats) {
  return Helper(stats)->gossipFilter;
}

const char* statsCommonGetSpeechPattern(const statsCommon_s* stats) {
  return stats != nullptr ? Helper(stats)->speechPhraseFilter : "";
}

// ---------------------------------------------------------------------------------------------------------------------
// statsActorAnimal_s
// ---------------------------------------------------------------------------------------------------------------------

// The mate data: the offspring's tag (eggTag, +0), the home's tag (+4), the romantic tune (+8), the species whose stats
// name the home (transformToTag, +12), the heartbreak a failed romance leaves (+24) and the listener distance scale
// (+28).
int32_t statsActorAnimalMateDataGetOffspringTag(const statsActorAnimal_MateData_s* mate) {
  return mate->eggTag;
}

int32_t statsActorAnimalMateDataGetHomeTag(const statsActorAnimal_MateData_s* mate) {
  return mate->homeTag;
}

uint32_t statsActorAnimalMateDataGetRomanceCue(const statsActorAnimal_MateData_s* mate) {
  return mate->mateTune;
}

int32_t statsActorAnimalMateDataGetHomeSpecies(const statsActorAnimal_MateData_s* mate) {
  return mate->transformToTag;
}

float statsActorAnimalMateDataGetHeartbreak(const statsActorAnimal_MateData_s* mate) {
  return mate->heartBrokenDuration;
}

float statsActorAnimalMateDataGetDistanceScale(const statsActorAnimal_MateData_s* mate) {
  return mate->distanceScale;
}

// What the animal evolves into (+1720).
int32_t statsActorAnimalGetEvolveTag(const statsCommon_s* stats) {
  return Animal(stats)->evolutionTag;
}

int32_t* statsActorAnimalGetEvolveTag(statsActorAnimal_s* stats) {
  return &stats->evolutionTag;
}

// The produce's tag (+1728) and its shed's (+1732; 1 busy).
int32_t statsActorAnimalGetProduceTag(const statsCommon_s* stats) {
  return Animal(stats)->produceTag;
}

int32_t statsActorAnimalGetShedTag(const statsCommon_s* stats) {
  return Animal(stats)->produceShedTag;
}

int32_t statsCommonGetProduceShedTag(const statsCommon_s* stats) {
  return Animal(stats)->produceShedTag;
}

// The producers: whether it produces by default (+1736), whether it uses a part switch (+1740), the blend shape weights
// while not ready and ready (+1744, +1748), whether it flashes its displacements (+1752) and the hours its produce takes
// (+1756).
uint32_t statsAnimalGetCanProduce(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->producers.canProduceByDefault);
}

uint32_t statsActorAnimalGetProducerUsesPartSwitch(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->producers.usesPartSwitch);
}

uint32_t statsActorAnimalGetProduceSwitch(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->producers.usesPartSwitch);
}

float statsActorAnimalGetProduceNotReadyWeight(const statsCommon_s* stats) {
  return Animal(stats)->producers.startBlendShapeValue;
}

float statsActorAnimalGetProduceReadyWeight(const statsCommon_s* stats) {
  return Animal(stats)->producers.endBlendShapeValue;
}

uint32_t statsAnimalGetShowsDisplacements(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->producers.flashes);
}

float statsActorAnimalGetProduceHours(const statsCommon_s* stats) {
  return Animal(stats)->producers.delayTime;
}

// The emotions' dizzy and angry times (+1760, +1764).
float statsAnimalGetDizzyTime(const statsCommon_s* stats) {
  return Animal(stats)->emotions.dizzyTime;
}

float statsAnimalGetAngryTime(const statsCommon_s* stats) {
  return Animal(stats)->emotions.angryTime;
}

// The growth: the distance from its parent (+1776, a child's circuit and a parent's hearing range), the time to grow
// up (+1780, the interaction delay), the cocoon's grow and break times (+1784, +1788) and its replacement (+1792).
float* statsActorAnimalGetChildCircuitRange(statsActorAnimal_s* stats) {
  return &stats->growth.distanceFromParent;
}

float* statsActorAnimalGetParentHearingRange(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->growth.distanceFromParent;
}

float statsAnimalGetInteractionDelay(const statsCommon_s* stats) {
  return Animal(stats)->growth.timeTakenToGrowUp;
}

float statsGetCocoonGrowTime(const statsCommon_s* stats) {
  return Animal(stats)->growth.timeTakenForCocoonToGrow;
}

float statsGetCocoonBreakTime(const statsCommon_s* stats) {
  return Animal(stats)->growth.timeTakenToBreakCocoon;
}

int32_t statsGetCocoonReplacement(const statsCommon_s* stats) {
  return Animal(stats)->growth.replacementTag;
}

// The value added a day (+1828).
float statsAnimalGetValuePerDay(const statsCommon_s* stats) {
  return Animal(stats)->lifecycle.valueAddedPerDay;
}

// The most urgency an animal with babies moves at (+1832) and its influences on the influence map (+1836 food, +1844
// friend, +1848 foe).
float statsActorAnimalGetBabyUrgency(const statsActorAnimal_s* stats) {
  return stats->maximumParentUrgency;
}

float statsActorAnimalGetImapInfluenceFood(const statsActorAnimal_s* stats) {
  return stats->imapInfluences.foodPositive;
}

float statsActorAnimalGetImapInfluenceFriend(const statsActorAnimal_s* stats) {
  return stats->imapInfluences.friendFoePositive;
}

float statsActorAnimalGetImapInfluenceFoe(const statsActorAnimal_s* stats) {
  return stats->imapInfluences.friendFoeNegative;
}

// The explore's staleness, its range (+1876).
float* statsActorAnimalGetExploreRange(statsActorAnimal_s* stats) {
  return &stats->imapStrategies.imapExplore.staleDuration;
}

// The grounds: the feeding ground's suitability threshold (+1880, the low mark of either ground's search) and
// staleness (+1884, either ground's freshness band); each ground's three weights (+1888 feeding, +1908 sleeping); and
// the A star overlay's extra cost threshold, the avoidance distance (+1944).
float statsActorAnimalGetGroundLow(const statsCommon_s* stats) {
  return Animal(stats)->imapStrategies.imapFeedingGround.suitabilityThreshold;
}

float statsActorAnimalGetGroundFreshness(const statsCommon_s* stats) {
  return Animal(stats)->imapStrategies.imapFeedingGround.staleDuration;
}

const statsActorAnimal_ImapStrategies_ImapFeedingGround_s* statsActorAnimalGetFeedingGround(const statsCommon_s* stats) {
  return &Animal(stats)->imapStrategies.imapFeedingGround;
}

const statsActorAnimal_ImapStrategies_ImapSleepingGround_s* statsActorAnimalGetSleepingGround(const statsCommon_s* stats) {
  return &Animal(stats)->imapStrategies.imapSleepingGround;
}

float statsActorAnimalGetAvoidanceDistance(const statsCommon_s* stats) {
  return Animal(stats)->imapAStarOverlay.friendFoeExtraCostThreshold;
}

// An investigation's experience time (+1948) and the memories it keeps (+1952).
float* statsActorAnimalGetInvestigateExperience(statsActorAnimal_s* stats) {
  return &stats->investigationStrategy.memories.memoryDuration;
}

int32_t statsActorAnimalGetInvestigateExperienceKept(const statsActorAnimal_s* stats) {
  return stats->investigationStrategy.memories.numMemoriesMax;
}

// The hunt's hunter (+1956) and prey (+2024) settings, null for no record.
const statsActorAnimal_Hunter_s* statsCommonGetHuntHunter(const statsCommon_s* stats) {
  return stats != nullptr ? &Animal(stats)->huntStrategy.hunter : nullptr;
}

const statsActorAnimal_Prey_s* statsCommonGetHuntPrey(const statsCommon_s* stats) {
  return stats != nullptr ? &Animal(stats)->huntStrategy.prey : nullptr;
}

// How often a trapped baby is unhappy (+2044), whether the animal grooms at water (+2048) and how long a drink lasts
// (+2056).
float* statsActorCommonGetTrappedWait(statsActorCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(&stats->common)->babyTrappedStrategy.reduceHappyMeterEvery;
}

int32_t* statsCommonGetGroomsAtSurface(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->groomStrategy.prefersWater;
}

float statsCommonGetDrinkTime(const statsCommon_s* stats) {
  return Animal(stats)->eat.drinkingTime;
}

// The evolve: the evolve time (+2060, the frog's burp timer), the frog's calls before it evolves (+2068), the chance
// of success (+2072, a percentage), the variants' basic costs (+2076) and colour displacements (+2088).
float* statsActorAnimalGetEvolveTime(statsActorAnimal_s* stats) {
  return &stats->evolve.frogBurpTimer;
}

int32_t* statsActorAnimalGetFrogCalls(statsActorAnimal_s* stats) {
  return &stats->evolve.frogNumBurpsNeeded;
}

float* statsActorAnimalGetEvolveChance(statsActorAnimal_s* stats) {
  return &stats->evolve.chanceOfSuccess;
}

int32_t statsAnimalGetVariantCost(const statsCommon_s* stats, uint32_t index) {
  const statsActorAnimal_Evolve_s& evolve = Animal(stats)->evolve;
  const uint32_t costs[] = {evolve.variant1BasicCost, evolve.variant2BasicCost, evolve.variant3BasicCost};
  return static_cast<int32_t>(costs[index % 3u]);
}

uint32_t statsActorAnimalGetVariantColour(const statsCommon_s* stats, uint32_t index) {
  const statsActorAnimal_Evolve_s& evolve = Animal(stats)->evolve;
  const uint32_t colours[] = {evolve.variant1ColourDisplacement, evolve.variant2ColourDisplacement, evolve.variant3ColourDisplacement};
  return colours[index % 3u];
}

// The pest: the totem head it belongs to (+2100), its first bad behaviour's delay (+2104), the time its harm strategies
// and a start fights strategy stay blocked (+2108), the most coughs (+2112), bad behaviours (+2116) and secondary
// behaviours (+2120) before it leaves, the soil a pond filler carries (+2124) and the surfaces a surface remover tears
// up (+2128).
int32_t statsCommonGetTotemPoleTag(const statsCommon_s* stats) {
  return Animal(stats)->pest.totemHeadTag;
}

int32_t statsGetTotemHead(const statsCommon_s* stats) {
  return Animal(stats)->pest.totemHeadTag;
}

float statsCommonGetPestBadBehaviourDelay(const statsCommon_s* stats) {
  return Animal(stats)->pest.badBehaviourInitialDelay;
}

float* statsActorAnimalGetPestHarmDelay(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->pest.badBehaviourLockOutDuration;
}

float statsActorAnimalGetPestHarmDelay(const statsActorAnimal_s* stats) {
  return stats->pest.badBehaviourLockOutDuration;
}

float statsCommonGetPestStartFightsBlockTime(const statsCommon_s* stats) {
  return Animal(stats)->pest.badBehaviourLockOutDuration;
}

int32_t* statsActorAnimalGetPestMaxCoughs(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->pest.coughUpLimitPerVisit;
}

int32_t statsActorAnimalGetPestMaxCoughs(const statsActorAnimal_s* stats) {
  return stats->pest.coughUpLimitPerVisit;
}

int32_t* statsActorAnimalGetPestMaxBadBehaviours(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->pest.badBehaviourLimitPerVisit;
}

int32_t statsActorAnimalGetPestMaxBadBehaviours(const statsActorAnimal_s* stats) {
  return stats->pest.badBehaviourLimitPerVisit;
}

int32_t* statsActorAnimalGetPestMaxSecondaryBehaviours(statsCommon_s* stats) {
  return &StatsAs<statsActorAnimal_s>(stats)->pest.secondaryBehaviourLimitPerVisit;
}

int32_t statsActorAnimalGetPestMaxSecondaryBehaviours(const statsActorAnimal_s* stats) {
  return stats->pest.secondaryBehaviourLimitPerVisit;
}

int32_t statsActorAnimalGetPestSoilCount(const statsActorAnimal_s* stats) {
  return stats->pest.numFillInPondAttempts;
}

int32_t statsActorAnimalGetPestSurfaceCount(const statsActorAnimal_s* stats) {
  return stats->pest.numRemoveSurfaceAttempts;
}

// The first sighting's cutscene (+2136) and audio cue (+2144, a cue name), and the bedroom's props (+2272).
const uint8_t* statsCommonGetFirstSightingCutsceneAid(const statsCommon_s* common) {
  return Animal(common)->firstSightingId;
}

const char* statsCommonGetFirstSightingAudioCue(const statsCommon_s* stats) {
  return Animal(stats)->firstSightingAudioCue;
}

const uint8_t* statsActorAnimalGetRoomPropsAid(const statsCommon_s* stats) {
  return Animal(stats)->bedroomPropsAid;
}

// The lobby's four ability words (+2296 the pet shop flag, +2304 the overjoyed value increase's word, +2308 the fight
// audience's flag, +2312 the first trick's loops) and the evolved animal flag (+2300: it keeps visitors, it can do its
// visit award without help, it appears without a requirement).
uint32_t statsAnimalGetAbilityFlag(const statsCommon_s* stats, uint32_t index) {
  const statsActorAnimal_s* animal = Animal(stats);
  switch (index) {
    case 0: return static_cast<uint32_t>(animal->petShopAnimal);
    case 1: return std::bit_cast<uint32_t>(animal->overjoyedValueIncrease);
    case 2: return static_cast<uint32_t>(animal->fightAudienceStrategy.disableStrategy);
    default: return static_cast<uint32_t>(animal->tricks.primaryTrickNumLoops);
  }
}

uint32_t statsAnimalGetKeepsVisitors(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->evolvedAnimal);
}

int32_t statsCommonGetAnimalCanDo(const statsCommon_s* common) {
  return Animal(common)->evolvedAnimal;
}

int32_t statsCommonGetAppearsWithoutRequirement(const statsCommon_s* stats) {
  return Animal(stats)->evolvedAnimal;
}

// The happiest juice value's scale (+2316).
float statsAnimalGetHappiestValue(const statsCommon_s* stats) {
  return Animal(stats)->happiestValueScale;
}

// Whether the kind fights itself, so it never sits in a fight's audience (+2336), whether it dislikes bad smells
// (+2348) and the scale a caught animal shrinks to (+2356, the traps' scale).
int32_t statsActorCommonGetKindFights(const statsActorCommon_s* stats) {
  return Animal(&stats->common)->fightsOwnKind;
}

int32_t statsCommonGetDislikesBadSmells(const statsCommon_s* stats) {
  return Animal(stats)->dislikesBadSmells;
}

float statsActorCommonGetCaughtScale(const statsActorCommon_s* stats) {
  return Animal(&stats->common)->traps.scale;
}

// Whether a hat (+2360) or a position 9 accessory (+2364) marks the body (where it perches).
uint32_t statsCommonGetAccessoryHatMarksBody(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->perchable.perchIsOnHead);
}

uint32_t statsCommonGetAccessoryHeadMarksBody(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->perchable.perchIsOnBodyBack);
}

// The tag's name (+2368), the character the animal's lines are given by (+2624; the owner line, an XUID read big
// endian) and its texture variant (+2640: 1 default, 2 sand, 3 ice, 0 for none).
const char* statsCommonGetClassName(const statsCommon_s* stats) {
  return Animal(stats)->tagName;
}

const char* statsActorCommonGetTagName(statsActorCommon_s* stats) {
  return Animal(&stats->common)->tagName;
}

const uint8_t* statsActorCommonGetAid(statsActorCommon_s* stats) {
  return Animal(&stats->common)->characterAid;
}

uint64_t statsActorCommonGetAidAsXuid(statsActorCommon_s* stats) {
  const uint8_t* aid = Animal(&stats->common)->characterAid;
  uint64_t word = 0;
  for (uint32_t i = 0; i < kAidSize; ++i) {
    word = (word << 8) | aid[i];
  }
  return word;
}

const uint8_t* statsGetOwnerLineAid(const statsCommon_s* stats) {
  return Animal(stats)->characterAid;
}

uint32_t statsAnimalGetTextureVariant(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->textureVariant);
}

uint32_t statsActorAnimalGetTextureVariants(const statsCommon_s* stats) {
  return static_cast<uint32_t>(Animal(stats)->textureVariant);
}

// ---------------------------------------------------------------------------------------------------------------------
// The avatar kinds
// ---------------------------------------------------------------------------------------------------------------------

// An accessory's position (+748) and its appear effect (+752).
int32_t statsCommonGetAccessoryPos(const statsCommon_s* stats) {
  return static_cast<int32_t>(StatsAs<statsAvatarAccessory_s>(stats)->accessoryPos);
}

int32_t statsAvatarAccessoryGetPos(const statsAvatarAccessory_s* stats) {
  return static_cast<int32_t>(stats->accessoryPos);
}

const uint8_t* statsAvatarAccessoryGetAppearParticleAid(const statsAvatarAccessory_s* stats) {
  return stats->appearParticle;
}

// A plant's flags (plantMask, +944: flowers, water flower, weed, vegetable), whether it casts a garden shadow (+956),
// its vegetable's tag (+1088, 1 for none), its venus flytrap's attack bundles' tag (+1152, a fight object's projectile
// tag) and a tree's produce (+1084).
uint32_t statsCommonGetBifFlags(const statsCommon_s* common) {
  return StatsAs<statsAvatarBifPlant_s>(common)->plantMask;
}

uint32_t* statsCommonGetBifPlantFlags(statsCommon_s* stats) {
  return &StatsAs<statsAvatarBifPlant_s>(stats)->plantMask;
}

uint32_t statsCommonGetCastsShadow(const statsCommon_s* stats) {
  return static_cast<uint32_t>(StatsAs<statsAvatarBifPlant_s>(stats)->isBigEnoughToCastShadow);
}

int32_t statsCommonGetPlantTag(const statsCommon_s* stats) {
  return StatsAs<statsAvatarBifPlant_s>(stats)->vegetable.tagDb;
}

int32_t statsCommonGetObjectProjectileTag(const statsCommon_s* stats) {
  return StatsAs<statsAvatarBifPlant_s>(stats)->weed.venusflytrap.tagDb;
}

int32_t statsCommonGetProduceTag(const statsCommon_s* common) {
  return StatsAs<statsAvatarBifTree_s>(common)->produceTagDb;
}

// A plant's or tree's float icon height (+920, past the bif common part's anim blending).
float statsCommonGetObjectFloatIconHeight(const statsCommon_s* stats) {
  return StatsAs<statsAvatarBifCommon_s>(stats)->floatIconHeight;
}

// A flower head's colour displacement (+840) and its rest timer (+892, the default a placed head gets). Without stats
// the original reads guest addresses 840 and 892 (zeros).
const bifColourDispStats_s& statsAvatarFlowerHeadGetColourDispSpec(const statsCommon_s* stats) {
  static const bifColourDispStats_s kNone{};
  return stats != nullptr ? StatsAs<statsAvatarFlowerHead_s>(stats)->colourDisp : kNone;
}

float statsAvatarFlowerHeadGetTimer(const statsCommon_s* stats) {
  return stats != nullptr ? StatsAs<statsAvatarFlowerHead_s>(stats)->restTimer : 0.0f;
}

// A home's interior scene (+848, zero for none) and its interior's audio cue, the lullaby the house plays (+896).
const uint8_t* statsHouseGetInteriorAid(const statsCommon_s* stats) {
  return StatsAs<statsAvatarHome_s>(stats)->viewInteriorAid;
}

uint32_t* statsAvatarHomeGetLullabyCue(statsCommon_s* stats) {
  return &StatsAs<statsAvatarHome_s>(stats)->interiorAudioCue;
}

// A coin's value (+840).
uint32_t statsCommonGetMoneyValue(const statsCommon_s* stats) {
  return StatsAs<statsAvatarMoney_s>(stats)->credits;
}

// A projectile's hit effect (+848) and its scale (+860).
const uint8_t* statsCommonGetProjectileHitFxAid(const statsCommon_s* stats) {
  return StatsAs<statsAvatarProjectile_s>(stats)->hitflashEmitter;
}

float statsCommonGetProjectileHitFxScale(const statsCommon_s* stats) {
  return StatsAs<statsAvatarProjectile_s>(stats)->hitFlashEffectScale;
}

// A totem pole head's line (its prop stats' intro pip, +920) and a totem piece's own name: whether it names itself
// (+840) and the tag of its name (+844).
const uint8_t* statsCommonGetLineAid(const statsCommon_s* stats) {
  return StatsAs<statsAvatarProp_s>(stats)->introPip;
}

int32_t statsGetHasLocName(const statsCommon_s* stats) {
  return StatsAs<statsAvatarProp_s>(stats)->_whenOn.canWard;
}

int32_t statsGetLocNameTag(const statsCommon_s* stats) {
  return StatsAs<statsAvatarProp_s>(stats)->_whenOn.wardAwayAnimalTag;
}

// A seed's weed flag (+896) and its worth (+932).
uint32_t statsSeedGetIsWeed(const statsCommon_s* stats) {
  return static_cast<uint32_t>(StatsAs<statsAvatarSeed_s>(stats)->isWeed);
}

int32_t statsSeedGetPlayerPoints(const statsCommon_s* stats) {
  return static_cast<int32_t>(StatsAs<statsAvatarSeed_s>(stats)->playerPoints);
}

// A shopkeeper's gossip filter (+840; the gossip's class 30, which the stage 1 code calls the helper class), speech
// phrase filter (+968) and requirement text (+1096).
const char* statsActorHelperGetGossipPattern(const statsCommon_s* stats) {
  return StatsAs<statsAvatarShopKeeper_s>(stats)->gossipFilter;
}

const char* statsShopkeeperGetSpeechPhrasePattern(const statsCommon_s* stats) {
  return StatsAs<statsAvatarShopKeeper_s>(stats)->speechPhraseFilter;
}

const uint8_t* statsCommonGetShopKeeperReqTextAid(const statsCommon_s* common) {
  return StatsAs<statsAvatarShopKeeper_s>(common)->shopReqsLoctext;
}

// A tool's level (a spade part's, +844).
uint32_t statsCommonGetToolLevel(const statsCommon_s* common) {
  return StatsAs<statsAvatarSpadePart_s>(common)->level;
}

// A sweet's own stats (+840; a sweet's and a life sweet's records hold them at the same place).
const supportPinataAvatarSweetCommonStats_s* statsCommonGetSweetCommon(const statsCommon_s* stats) {
  return &StatsAs<statsAvatarSweet_s>(stats)->sweetStats;
}

// A toy's kind (+840): 1 a pod (a pod an animal stays for when ready), and the avatar viewer's animation set (0 default,
// 1 active, 2 on and off).
int32_t statsCommonGetStaysForObject(const statsCommon_s* stats) {
  return StatsAs<statsAvatarToy_s>(stats)->kind;
}

int32_t* statsCommonGetToyPodReady(statsCommon_s* stats) {
  return &StatsAs<statsAvatarToy_s>(stats)->kind;
}

uint32_t statsCommonGetViewerAnimSet(const statsCommon_s* stats) {
  return static_cast<uint32_t>(StatsAs<statsAvatarToy_s>(stats)->kind);
}

// ---------------------------------------------------------------------------------------------------------------------
// The units
// ---------------------------------------------------------------------------------------------------------------------

// An instance's stats data (its actor stats unit's record, null without a unit), a tag's unit opened, a unit's record
// and the unit let go again (its use count lowered, as the pinata code inlines it).
statsCommon_s* statsInstGetData(const avatar::avatarInst_s* inst) {
  statsManagerUnit_s* unit = avatar::avatarInstGetActorStatsUnit(inst);
  return unit != nullptr ? unit->common.get() : nullptr;
}

statsManagerUnit_s* statsOpenForTag(int32_t tag) {
  return meLoadStats(tag);
}

statsCommon_s* statsUnitGetData(const statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

void statsCloseUnit(statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

}  // namespace detip::native::stats
