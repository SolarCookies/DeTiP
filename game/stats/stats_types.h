#pragma once

// stats, native (stage 2): the stats assets of the pinata tags as native records, and the manager that loads them.
//
// A stats asset (type statspinata, 1,354 in the retail build) is one record of a species', helper's, item's or
// garden object's stats. It is installed as content/statspinata/<name>.json by the installer's statspinata converter
// (install/converters/statspinata.cpp, docs/native_install.md 2.4 and 10.4): its name, aid and kind, then its
// fields nested as the records below nest, each named after its member. The statspinata loader
// (assets/loaders/statspinata.cpp) builds the kind's record from it by member name (stats_members.h lists every
// member the json must give), and the game's readers cast the unit's statsCommon_s to the record of the tag's kind.
//
// The records are the beta PDB's stats structs (their member names and nesting) as the retail build lays out its
// assets: an assetId_s is an 8 byte aid there (kept as the guest's eight bytes, as every native module keeps one), a
// tag a 32 bit word, a cue id a 32 bit hash. Every record starts with the record of its base (statsCommon_s, then
// statsActorCommon_s or statsAvatarCommon_s, then statsAvatarBifCommon_s for the plants and trees), so a pointer to a
// kind's record is also one to each of its bases. The comment of a member gives where the console's asset holds it.
// What a kind's asset holds past the members here (the fields the retail build moved, which no native reader reads
// yet) stays in the json as unnamed bytes; a reader that needs one names it in the converter and here.
//
// The records between the generated markers are written by tools/detip/stats_records (gen.py says how to run it) from
// the PDB and the assets, with stats_members.h and the converter's parts; edit them through it.

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::stats {

// The bytes of an assetId_s, and of the aid text buffers the getters print into.
inline constexpr uint32_t kAidSize = 8;
inline constexpr uint32_t kAidTextSize = 128;

// supportPinataTagClassify's answer for a tag of no class.
inline constexpr int32_t kClassNone = 46;

// statsAvatarAccessory_BonusType_e: a bonus of this effect is a penalty.
inline constexpr int32_t kBonusTypePenalty = 1;

// ---------------------------------------------------------------------------------------------------------------------
// The records (generated)
// ---------------------------------------------------------------------------------------------------------------------

// ---- generated: begin ----
struct statsCommon_AssetFilters_s {
  char animFilter[128];
  char animEventsFilter[128];
  char requirementsFilter[128];
  char defaultModel[128];
};

struct statsCommon_Pricing_s {
  int32_t price;
  int32_t booty;
  float buyRate;
};

struct statsCommon_s {
  int32_t ownTag;  // +0
  char name[32];  // +4
  char assetModel[32];  // +36
  statsCommon_AssetFilters_s assetFilters;
  uint8_t icon[kAidSize];  // +584
  uint8_t callout[kAidSize];  // +592
  uint8_t actionAbilities[kAidSize];  // +600
  uint8_t actionInterface[kAidSize];  // +608
  uint8_t expression[kAidSize];  // +616
  int32_t useOwnModel;  // +624
  int32_t canBeAttackedByRuffian;  // +628
  statsCommon_Pricing_s pricing;
  int32_t inheritParentModelScale;  // +648
  float drawnScale;  // +652
  uint8_t reactionAid[kAidSize];  // +656
  int32_t numberSweets;  // +664
  int32_t gameLevel;  // +668
  int32_t objectStrength;  // +672
  float noveltyTime;  // +676
  int32_t hasPathObjectButNoAStarOccupancy;  // +680
  int32_t hasAStarOccupancy;  // +684
  int32_t aStarOccupancyModel;  // +688
  uint32_t aStarVolumeMask;  // +692
  int32_t canConstrainAStarFreeSpace;  // +696
  int32_t aStarRepresentation;  // +700
  int32_t food;  // +704
  int32_t trading;  // +708
  int32_t hasTrigger;  // +712
  float triggerRange;  // +716
  int32_t activateTriggers;  // +720
  float activateTriggerRange;  // +724
  int32_t effectsAStarWhenPickedUp;  // +728
  int32_t excludeFromJournal;  // +736
};

struct statsAvatarCommon_AssetFilters_s {
  uint8_t objParamsFilter[kAidSize];
};

struct statsCommonAvatarViewer_ViewportOffsetParams_s {
  int32_t overrideX;
  float viewportOffsetX;
  int32_t overrideY;
  float viewportOffsetY;
};

struct statsCommonAvatarViewer_OffsetToAvatarOriginParams_s {
  int32_t overrideX;
  float offsetToAvatarOriginX;
  int32_t overrideY;
  float offsetToAvatarOriginY;
  int32_t overrideZ;
  float offsetToAvatarOriginZ;
};

struct statsCommonAvatarViewer_RotationParams_s {
  int32_t overridePitch;
  float pitch;
  int32_t overrideYaw;
  float yaw;
  int32_t overrideRoll;
  float roll;
};

struct statsCommonAvatarViewer_ScaleParams_s {
  int32_t overrideScale;
  float scale;
};

struct statsCommonAvatarViewer_s {
  statsCommonAvatarViewer_ViewportOffsetParams_s viewportOffsetParams;
  statsCommonAvatarViewer_OffsetToAvatarOriginParams_s offsetToAvatarOriginParams;
  statsCommonAvatarViewer_RotationParams_s rotationParams;
  statsCommonAvatarViewer_ScaleParams_s scaleParams;
  statsCommonAvatarViewer_ViewportOffsetParams_s accessoryViewportOffsetParams;  // the accessory shop's own offset, which only the actors give
};

struct statsAvatarCommon_s {
  statsCommon_s common;
  statsAvatarCommon_AssetFilters_s assetFilters;
  statsCommonAvatarViewer_s avatarViewerOverrides;
};

struct bifGroundpatchStats_s {
  float scale;
  int16_t scaleJointRef;
};

struct statsAvatarBifCommon_Value_s {
  float young;
  float mature;
  float old;
};

struct statsAvatarBifCommon_AnimBlending_s {
  float nearDist;
  float midDist;
  float farDist;
  float nearBlendThreshold;
  float midBlendThreshold;
  float farBlendThreshold;
  float furthestBlendThreshold;
};

struct statsAvatarBifCommon_s {
  statsAvatarCommon_s avatarCommon;
  bifGroundpatchStats_s groundPatch;
  statsAvatarBifCommon_Value_s value;
  float seedHoleGrowthScale;  // +860
  float waitForWaterTime;  // +864
  int32_t numGrowthStages;  // +868
  int32_t seedTag;  // +872
  uint8_t miscAid[kAidSize];  // +880
  float journalAnimCycleDurScale;  // +888
  statsAvatarBifCommon_AnimBlending_s animBlending;
  float floatIconHeight;  // +920
};

struct statsActorCommon_AssetFilters_s {
  uint8_t objParamsFilter[kAidSize];
  uint8_t turningCircleFilter[kAidSize];
  uint8_t sleepFxEmitter[kAidSize];
  uint8_t entryPoint[kAidSize];
  uint8_t mateHouseScriptAid[kAidSize];
  uint8_t mateHouseMarkerAid[kAidSize];
  uint8_t viewHouseScriptAid[kAidSize];
  uint8_t viewHouseMarkerAid[kAidSize];
  uint8_t projectileStatsAid[kAidSize];
};

struct statsActorMovementAnimSpeedsWalk_s {
  float tiptoeAnimSpeedMin;
  float tiptoeAnimSpeedMax;
  float walkAnimSpeedMin;
  float walkAnimSpeedMax;
  float runAnimSpeedMin;
  float runAnimSpeedMax;
};

struct statsActorMovementAnimSpeedsSwim_s {
  float walkAnimSpeedMin;
  float walkAnimSpeedMax;
  float runAnimSpeedMin;
  float runAnimSpeedMax;
};

struct statsActorMovementAnimSpeedsClimb_s {
  float walkAnimSpeedMin;
  float walkAnimSpeedMax;
};

struct statsActorMovementAnimSpeedsTurn_s {
  float turnAnimSpeedMin;
  float turnAnimSpeedMax;
};

struct statsActorMovementAnimSpeeds_s {
  statsActorMovementAnimSpeedsWalk_s walk;
  statsActorMovementAnimSpeedsSwim_s swim;
  statsActorMovementAnimSpeedsClimb_s climb;
  statsActorMovementAnimSpeedsTurn_s turn;
};

struct statsActorMovementWalk_s {
  float acceleration;
  float turnRate;
  float minDistance;
  float maxDistance;
  int32_t resetCycle;
  int32_t pathSize;
};

struct statsActorMovementSwim_s {
  float acceleration;
  float turnRate;
};

struct statsActorMovementClimb_s {
  float acceleration;
  int32_t climbSize;
  float turnRate;
  int32_t perchUprightOnly;
};

struct statsActorMovementFlightModel_s {
  float maxPitch;
  float maxRoll;
  float rollSpeedFactor;
  float rollSlowdown;
  float glideSlowdown;
  float glideTolerance;
  float glideDropRate;
  float glideMinSpeed;
  float hoverTolerance;
  float flySpeedMax;
  float glideSpeedMax;
  float hoverSpeedMax;
  float flyAnimSpeedMin;
  float flyAnimSpeedMax;
  float hoverAnimSpeedMax;
};

struct statsActorMovementFlyAround_s {
  float maxHeight;
  float maxHeightTolerance;
  float maxYawRate;
  float minSpeedTolerance;
  float maxSpeedTolerance;
  float stopHoverProb;
  float minVertAccel;
  float maxVertAccel;
  float maxTimer;
  float minAscentSpeed;
  float swoopSpeedup;
};

struct statsActorMovementFly_s {
  float acceleration;
  float turnRate;
  float walkSpeed;
  float chaseSpeed;
  float minimumFlyDistance;
  int32_t pathSize;
  int32_t canPerch;
  statsActorMovementFlightModel_s flightModel;
  statsActorMovementFlyAround_s flyAround;
  float noFlyTimerMin;
  float noFlyTimerMax;
};

struct statsActorMovementPlayerControlledWalk_s {
  float acceleration;
  int32_t overrideWalkMinSpeed;
  float walkAnimSpeedMin;
  float walkAnimSpeedMax;
  float runAnimSpeedMax;
  float turnRate;
};

struct statsActorMovementPlayerControlledSwim_s {
  float acceleration;
  float walkAnimSpeedMax;
  float runAnimSpeedMax;
  float turnRate;
};

struct statsActorMovementPlayerControlledFly_s {
  float acceleration;
  float flyAnimSpeedMax;
  float turnRate;
};

struct statsActorMovementPlayerControlled_s {
  statsActorMovementPlayerControlledWalk_s walk;
  statsActorMovementPlayerControlledSwim_s swim;
  statsActorMovementPlayerControlledFly_s fly;
  int32_t useRegularWalkValues;
};

struct statsActorMovementTurn_s {
  float turnSpeedUp;
  float turnInToSpeedUp;
  float turnOutOfSpeedUp;
};

struct statsActorMovementMeander_DirectionVariation_s {
  float min;
  float max;
};

struct statsActorMovementMeander_WaitDuration_s {
  float min;
  float max;
};

struct statsActorMovementMeander_s {
  float minDistance;
  statsActorMovementMeander_DirectionVariation_s directionVariation;
  statsActorMovementMeander_WaitDuration_s waitDuration;
};

struct statsActorMovementDirectionVariation_s {
  float min;
  float max;
};

struct statsActorMovementVariation_Tiptoe_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_Walk_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_Jog_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_Run_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_Old_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_Baby_s {
  uint16_t percentMin;
  uint16_t percentMax;
};

struct statsActorMovementVariation_s {
  statsActorMovementVariation_Tiptoe_s _tiptoe;
  statsActorMovementVariation_Walk_s _walk;
  statsActorMovementVariation_Jog_s _jog;
  statsActorMovementVariation_Run_s _run;
  statsActorMovementVariation_Old_s _old;
  statsActorMovementVariation_Baby_s _baby;
};

struct statsActorMovementSurfacePreferenceTableEntry_s {
  int32_t preference;
};

struct statsActorMovementSurfacePreferenceTable_s {
  statsActorMovementSurfacePreferenceTableEntry_s data[14];
  int32_t tiptoeOnReluctantSurfaces;
};

struct statsActorMovement_Db_s {
  statsActorMovementAnimSpeeds_s animSpeeds;
  statsActorMovementWalk_s walk;
  statsActorMovementSwim_s swim;
  statsActorMovementClimb_s climb;
  statsActorMovementFly_s fly;
  statsActorMovementPlayerControlled_s playerControlled;
  statsActorMovementTurn_s turn;
  statsActorMovementMeander_s meander;
  statsActorMovementDirectionVariation_s directionVariation;
  statsActorMovementVariation_s speedVariation;
  statsActorMovementSurfacePreferenceTable_s surfacePreferences;
};

struct statsActorMovementRuntimeSpeedsWalk_s {
  float defaultTiptoe;
  float defaultWalk;
  float defaultJog;
  float defaultRun;
  int32_t hasJogAnim;
};

struct statsActorMovementRuntimeSpeedsSwim_s {
  float defaultWalk;
  float defaultRun;
};

struct statsActorMovementRuntimeSpeedsClimb_s {
  float defaultWalk;
};

struct statsActorMovementRuntimeSpeeds_s {
  statsActorMovementRuntimeSpeedsWalk_s walk;
  statsActorMovementRuntimeSpeedsSwim_s swim;
  statsActorMovementRuntimeSpeedsClimb_s climb;
};

struct statsActorMovementRuntime_Fly_s {
  float takeOffDistance;
  float landingHeight;
  float landingDistance;
  float turningCircleRadius;
  int32_t isSet;
};

struct statsActorMovementRuntime_s {
  int32_t initialised;
  statsActorMovementRuntimeSpeeds_s speeds;
  statsActorMovementRuntime_Fly_s fly;
};

struct statsActorMovement_s {
  statsActorMovement_Db_s db;
  statsActorMovementRuntime_s runTime;
};

struct statsActorSenses_Eyesight_s {
  float range;
};

struct statsActorSenses_Hearing_s {
  float range;
};

struct statsActorSenses_PathMovement_s {
  float personalSpaceRadius;
};

struct statsActorSenses_s {
  statsActorSenses_Eyesight_s eyesight;
  statsActorSenses_Hearing_s hearing;
  statsActorSenses_PathMovement_s pathMovement;
};

struct statsActorTrample_s {
  uint32_t optionMask;
};

struct statsActorCommon_Attributes_Illness_s {
  float minRecoveryTime;
  float maxRecoveryTime;
  uint8_t recoveryValue;
  int32_t neverGetsSick;
};

struct statsActorCommon_Attributes_Wait_Longer_s {
  float probability;
  float minTime;
  float maxTime;
};

struct statsActorCommon_Attributes_Wait_s {
  float minTime;
  float maxTime;
  statsActorCommon_Attributes_Wait_Longer_s longer;
};

struct statsActorCommon_FightData_s {
  int32_t projectileTag;
  float standApart;
  float audienceDistance;
  float attackTimePeriod;
  float gravityValue;
  float blockProbability;
  uint8_t fightAbility;
  uint8_t aggression;
};

struct statsActorCommon_Attributes_Watered_s {
  int32_t response;
};

struct statsActorCommon_Attributes_HitByFallingAvatar_s {
  int32_t response;
};

struct statsActorCommon_Attributes_BodyRadius_s {
  uint32_t volumeLabelMask;
  float volumeScaleFactor;
};

struct statsActorCommon_Attributes_s {
  uint8_t logicalSize;
  statsActorCommon_Attributes_Illness_s illness;
  statsActorCommon_Attributes_Wait_s wait;
  statsActorCommon_FightData_s fightData;
  statsActorCommon_Attributes_Watered_s watered;
  statsActorCommon_Attributes_HitByFallingAvatar_s hitByFallingAvatar;
  float walkIntoHomeSize;
  float walkIntoHomeScale;
  int32_t canTalkToPlayer;
  uint16_t requiredFreeNodes;
  float eggReactionDistance;
  float bodyWidthScale;
  statsActorCommon_Attributes_BodyRadius_s _bodyRadius;
  int32_t disableHappyMeter;
};

struct statsActorCommonHitTriangle_s {
  float width;
  float length;
  float forwardsOffset;
  float frontSphereRadius;
  float backSphereRadius;
  float pitchMaxRange;
  float rollMaxRange;
};

struct statsActorCommon_SpecialAbility_s {
  uint8_t abilityParamsAID[kAidSize];
  int32_t hasUnlimitedUses;
  uint8_t usesPerDay;
  int32_t automaticAbility;
  int32_t automaticAbilityId;
};

struct statsActorCursorAbilities_Resident_s {
  int32_t selectedByCursor;
  int32_t direct;
};

struct statsActorCursorAbilities_NonResident_s {
  int32_t selectedByCursor;
  int32_t direct;
};

struct statsActorCursorAbilities_s {
  statsActorCursorAbilities_Resident_s resident;
  statsActorCursorAbilities_NonResident_s nonResident;
};

struct statsActorCommon_WanderStrategy_DestinationRange_s {
  float min;
  float max;
};

struct statsActorCommon_WanderStrategy_RetryRange_s {
  float min;
  float max;
};

struct statsActorCommon_WanderStrategy_s {
  statsActorCommon_WanderStrategy_DestinationRange_s destinationRange;
  statsActorCommon_WanderStrategy_RetryRange_s retryRange;
  int32_t neverUseRunAnim;
};

struct statsActorCommon_CycleOffset_s {
  float min;
  float max;
};

struct statsActorCommon_s {
  statsCommon_s common;
  statsActorCommon_AssetFilters_s assetFilters;
  statsActorMovement_s movement;
  statsActorSenses_s senses;
  statsActorTrample_s trample;
  statsActorCommon_Attributes_s attributes;
  float fxScale;  // +1424
  float floatIconHeight;  // +1428
  statsActorCommonHitTriangle_s hitTriangle;
  statsActorCommon_SpecialAbility_s specialAbility;
  statsActorCursorAbilities_s cursorAbilities;
  statsActorCommon_WanderStrategy_s wander;
  float waterLevel;  // +1524
  statsActorCommon_CycleOffset_s cycleOffset;
  int32_t canBurn;  // +1536
  statsCommonAvatarViewer_s avatarViewerOverrides;
};

struct statsActorAnimal_Model_s {
  float aStarRadius;
};

struct statsActorAnimal_MateData_s {
  int32_t eggTag;
  int32_t homeTag;
  uint32_t mateTune;
  int32_t transformToTag;
  uint8_t miniGameData[kAidSize];
  float heartBrokenDuration;
  float distanceScale;
};

struct statsActorAnimal_MateDataSpec_s {
  int32_t partnerTag;
  uint8_t mateAid[kAidSize];
  statsActorAnimal_MateData_s mateData;
};

struct statsActorAnimal_Producers_s {
  int32_t canProduceByDefault;
  int32_t usesPartSwitch;
  float startBlendShapeValue;
  float endBlendShapeValue;
  int32_t flashes;
  float delayTime;
};

struct statsActorAnimal_Emotions_s {
  float dizzyTime;
  float angryTime;
};

struct statsActorAnimal_Growth_s {
  float distanceFromParent;
  float timeTakenToGrowUp;
  float timeTakenForCocoonToGrow;
  float timeTakenToBreakCocoon;
  int32_t replacementTag;
};

struct statsActorAnimalLifecycle_s {
  int32_t neverAges;
  float defaultLifespan;
  float overjoyedDaysAdded;
  float wretchedDaysSubtracted;
  float oldAgeDaysWarning;
  float oldAgeHoursDeterioration;
  float illnessInitialProbability;
  float illnessProbabilityIncrement;
  float valueAddedPerDay;
};

struct statsActorAnimal_ImapInfluences_s {
  float foodPositive;
  float foodNegative;
  float friendFoePositive;
  float friendFoeNegative;
};

struct statsActorAnimal_ImapStrategies_ImapWander_s {
  float staleDuration;
  float donutMin;
  float donutMax;
  float foodWeight;
  float friendFoeWeight;
  float freshnessWeight;
};

struct statsActorAnimal_ImapStrategies_ImapExplore_s {
  float staleDuration;
};

struct statsActorAnimal_ImapStrategies_ImapFeedingGround_s {
  float suitabilityThreshold;
  float staleDuration;
  float foodWeight;
  float friendFoeWeight;
  float freshnessWeight;
};

struct statsActorAnimal_ImapStrategies_ImapSleepingGround_s {
  float suitabilityThreshold;
  float staleDuration;
  float foodWeight;
  float friendFoeWeight;
  float freshnessWeight;
};

struct supportPinataAnimalImapSuitabilityParams_s {
  float suitabilityThreshold;
  float staleDuration;
  float foodWeight;
  float friendFoeWeight;
  float freshnessWeight;
};

struct statsActorAnimal_ImapStrategies_ImapHerd_s {
  int32_t canHerd;
  supportPinataAnimalImapSuitabilityParams_s params;
};

struct statsActorAnimal_ImapStrategies_s {
  statsActorAnimal_ImapStrategies_ImapWander_s imapWander;
  statsActorAnimal_ImapStrategies_ImapExplore_s imapExplore;
  statsActorAnimal_ImapStrategies_ImapFeedingGround_s imapFeedingGround;
  statsActorAnimal_ImapStrategies_ImapSleepingGround_s imapSleepingGround;
  statsActorAnimal_ImapStrategies_ImapHerd_s imapHerd;
};

struct statsActorAnimal_ImapAStarOverlay_s {
  float friendFoeExtraCostThreshold;
};

struct statsActorAnimal_InvestigationStrategy_Memories_s {
  float memoryDuration;
  int32_t numMemoriesMax;
};

struct statsActorAnimal_InvestigationStrategy_s {
  statsActorAnimal_InvestigationStrategy_Memories_s memories;
};

struct statsActorAnimal_Hunter_Sneak_s {
  uint16_t surfaceMask;
  float badNodeCost;
  float hideTime;
  float tiptoeDist;
  float minRunDist;
  float maxRunDist;
  float maxFailRadius;
};

struct statsActorAnimal_Hunter_Chase_s {
  float minTime;
  float maxTime;
  float tauntDistance;
  float approachUrgency;
  float pursueDelayTime;
  float closeUrgency;
  float closeDistance;
  float farUrgency;
  float farDistance;
};

struct statsActorAnimal_Hunter_s {
  float successProbability;
  statsActorAnimal_Hunter_Sneak_s sneak;
  statsActorAnimal_Hunter_Chase_s chase;
};

struct statsActorAnimal_Prey_Chase_s {
  float closeUrgency;
  float closeDistance;
  float farUrgency;
  float farDistance;
};

struct statsActorAnimal_Prey_s {
  float chaseProbability;
  statsActorAnimal_Prey_Chase_s chase;
};

struct statsActorAnimal_HuntStrategy_s {
  statsActorAnimal_Hunter_s hunter;
  statsActorAnimal_Prey_s prey;
};

struct statsActorAnimal_BabyTrappedStrategy_s {
  float reduceHappyMeterEvery;
};

struct statsActorAnimal_GroomStrategy_s {
  int32_t prefersWater;
};

struct statsActorAnimal_Eat_s {
  int32_t treatToadstoolAsPoisonous;
  float drinkingTime;
};

struct statsActorAnimal_Evolve_s {
  float frogBurpTimer;
  float evolveTimer;
  int32_t frogNumBurpsNeeded;
  float chanceOfSuccess;
  uint32_t variant1BasicCost;
  uint32_t variant2BasicCost;
  uint32_t variant3BasicCost;
  uint32_t variant1ColourDisplacement;
  uint32_t variant2ColourDisplacement;
  uint32_t variant3ColourDisplacement;
};

struct statsActorAnimal_Pest_s {
  int32_t totemHeadTag;
  float badBehaviourInitialDelay;
  float badBehaviourLockOutDuration;
  int32_t coughUpLimitPerVisit;
  int32_t badBehaviourLimitPerVisit;
  int32_t secondaryBehaviourLimitPerVisit;
  int32_t numFillInPondAttempts;
  int32_t numRemoveSurfaceAttempts;
};

struct statsActorAnimal_FightAudienceStrategy_s {
  int32_t disableStrategy;
};

struct statsActorAnimal_Tricks_s {
  int32_t primaryTrickNumLoops;
};

struct statsActorAnimal_Traps_s {
  int32_t ignoreExtraCost;
  float scale;
};

struct statsActorAnimal_Perchable_s {
  int32_t perchIsOnHead;
  int32_t perchIsOnBodyBack;
};

struct statsActorAnimal_s {
  statsActorCommon_s actorCommon;
  statsActorAnimal_Model_s model;
  statsActorAnimal_MateData_s mateData;
  statsActorAnimal_MateDataSpec_s mateDataSpecials[1];
  int32_t evolutionTag;  // +1720
  float evolutionSuccessProb;  // +1724
  int32_t produceTag;  // +1728
  int32_t produceShedTag;  // +1732
  statsActorAnimal_Producers_s producers;
  statsActorAnimal_Emotions_s emotions;
  uint8_t enterProbability;  // +1768
  uint8_t matingSuccess;  // +1769
  int32_t colourWithFloor;  // +1772
  statsActorAnimal_Growth_s growth;
  statsActorAnimalLifecycle_s lifecycle;
  float maximumParentUrgency;  // +1832
  statsActorAnimal_ImapInfluences_s imapInfluences;
  statsActorAnimal_ImapStrategies_s imapStrategies;
  statsActorAnimal_ImapAStarOverlay_s imapAStarOverlay;
  statsActorAnimal_InvestigationStrategy_s investigationStrategy;
  statsActorAnimal_HuntStrategy_s huntStrategy;
  statsActorAnimal_BabyTrappedStrategy_s babyTrappedStrategy;
  statsActorAnimal_GroomStrategy_s groomStrategy;
  statsActorAnimal_Eat_s eat;
  statsActorAnimal_Evolve_s evolve;
  statsActorAnimal_Pest_s pest;
  uint8_t firstSightingId[kAidSize];  // +2136
  char firstSightingAudioCue[128];  // +2144
  uint8_t bedroomPropsAid[kAidSize];  // +2272
  uint8_t mateAid[kAidSize];  // +2280
  uint8_t eggTextureAid[kAidSize];  // +2288
  int32_t petShopAnimal;  // +2296
  int32_t evolvedAnimal;  // +2300
  float overjoyedValueIncrease;  // +2304
  statsActorAnimal_FightAudienceStrategy_s fightAudienceStrategy;
  statsActorAnimal_Tricks_s tricks;
  float happiestValueScale;  // +2316
  int32_t competitionRank;  // +2320
  int32_t competitionRankAlt;  // +2324
  float racerScale;  // +2328
  float standScale;  // +2332
  int32_t fightsOwnKind;  // +2336
  int32_t dislikesBadSmells;  // +2348
  statsActorAnimal_Traps_s traps;
  statsActorAnimal_Perchable_s perchable;
  char tagName[256];  // +2368
  uint8_t characterAid[kAidSize];  // +2624
  int32_t textureVariant;  // +2640
};

struct statsActorHelper_Model_s {
  float aStarRadius;
};

struct statsActorHelper_Seed_s {
  float maxLaunchingYaw;
  int32_t numTrgPosToLookFor;
  float exclusionRadius;
};

struct statsActorHelper_SpeedModification_s {
  float isAngry;
  float isWorkingOvertime;
};

struct statsActorHelper_GiveMoney_s {
  int32_t division0;
  int32_t division1;
  int32_t division2;
  int32_t division3;
};

struct statsActorHelper_DroppedCoins_s {
  int32_t min;
  int32_t max;
};

struct statsActorHelper_s {
  statsActorCommon_s actorCommon;
  statsActorHelper_Model_s model;
  statsActorHelper_Seed_s seed;
  int32_t canPathThroughGates;  // +1648
  int32_t closeGateAfterPassing;  // +1652
  char gossipFilter[128];  // +1656
  uint8_t introPip[kAidSize];  // +1784
  uint8_t outOfWorkPip[kAidSize];  // +1792
  uint8_t cantReachWorkPip[kAidSize];  // +1800
  uint8_t isTrappedPip[kAidSize];  // +1808
  uint8_t isTrappedExitingPip[kAidSize];  // +1816
  statsActorHelper_SpeedModification_s speedModification;
  statsActorHelper_GiveMoney_s giveMoney;
  statsActorHelper_DroppedCoins_s droppedCoins;
  char speechPhraseFilter[128];  // +1856
  uint8_t introCutsceneId[kAidSize];  // +1984
  char introCueId[128];  // +1992
  int32_t canInteractWithAnimals;  // +2120
};

struct statsAccessory_BonusEffectOffset_s {
  int32_t effect;
  int32_t value;
};

struct statsAccessory_BonusEffectValue_s {
  int32_t value;
};

struct statsAccessory_BonusEffect_s {
  statsAccessory_BonusEffectOffset_s fightValue;
  statsAccessory_BonusEffectOffset_s baseValue;
  statsAccessory_BonusEffectOffset_s trainingLevel;
  statsAccessory_BonusEffectOffset_s happyMeter;
  statsAccessory_BonusEffectOffset_s aggressionValue;
  statsAccessory_BonusEffectOffset_s lifespan;
  statsAccessory_BonusEffectValue_s immortality;
  statsAccessory_BonusEffectOffset_s mateRequirement;
  statsAccessory_BonusEffectValue_s healthcare;
};

struct statsAvatarAccessory_s {
  statsCommon_s common;
  float lifespanExtendFactor;  // +744
  uint32_t accessoryPos;  // +748
  uint8_t appearParticle[kAidSize];  // +752
  statsAccessory_BonusEffect_s bonuses;
  statsCommonAvatarViewer_s avatarViewerOverrides;
};

struct bifWatermeterStats_s {
  float waterLevel;
  float waterOutRate;
  float doseLevel;
  float dryDeathLevel;
  float dryDeathWarningLevel;
  float dryLevel;
  float dryWarningLevel;
  float wetWarningLevel;
  float wetLevel;
  float wetDeathWarningLevel;
  float wetDeathLevel;
  int32_t dryDeathWarningScale;
  int32_t dryScale;
};

struct bifLifespanStats_s {
  float bestPossibleGrowthTime;
  float standardGrowthTime;
  float oldAgeTime;
  float dieTime;
  float deadTime;
  float excludedSurfaceTime;
};

struct bifColourDispStatsReason_s {
  int32_t displacementId;
  float blendDuration;
};

struct bifColourDispStats_s {
  bifColourDispStatsReason_s reasonArray[6];
  float warningTimer;
};

struct statsAvatarBifPlant_Vegetable_s {
  int32_t tagDb;
  int16_t cutOffJoint;
  int32_t switchId;
  int32_t noHead;
};

struct injureOutcome_s {
  int32_t fightValueComparison;
  float injureProbability;
};

struct statsAvatarBifPlant_Weed_Venusflytrap_s {
  float delayTime;
  uint8_t headRegrowthAid[kAidSize];
  int32_t tagDb;
  int32_t oldAgeNumVolumes;
  int32_t matureNumVolumes;
  int32_t fightAbility;
  injureOutcome_s outCome[21];
};

struct statsAvatarBifPlant_Weed_s {
  int32_t matureMin;
  int32_t matureMax;
  int32_t oldMin;
  int32_t oldMax;
  float seedDist;
  float matureRadius;
  float oldAgeRadius;
  int32_t specialAbility;
  statsAvatarBifPlant_Weed_Venusflytrap_s venusflytrap;
};

struct statsAvatarBifPlant_s {
  statsAvatarBifCommon_s bifcommon;
  float startGrowingFXDuration;  // +928
  uint8_t specAid[kAidSize];  // +936
  uint32_t plantMask;  // +944
  int32_t startsHappy;  // +948
  int32_t lookAtSun;  // +952
  int32_t isBigEnoughToCastShadow;  // +956
  bifWatermeterStats_s waterMeter;
  bifLifespanStats_s lifespan;
  bifColourDispStats_s colourDisp;
  statsAvatarBifPlant_Vegetable_s vegetable;
  statsAvatarBifPlant_Weed_s weed;
  float biteStrength;  // +1336
  uint8_t stingTexture[kAidSize];  // +1344
  int32_t tinkeredInTo;  // +1352
};

struct statsAvatarBifTree_s {
  statsAvatarBifCommon_s bifcommon;
  bifWatermeterStats_s waterMeter;
  bifLifespanStats_s lifespan;
  bifColourDispStats_s colourDisp;
  float startGrowingFXDuration;  // +1056
  float autoGrowthHeight;  // +1060
  int32_t startsHappy;  // +1064
  uint8_t specAid[kAidSize];  // +1072
  float pathObjectUpdateDelay;  // +1080
  int32_t produceTagDb;  // +1084
  int32_t isABush;  // +1088
};

struct statsAvatarBud_s {
  statsAvatarCommon_s avatarCommon;
  bifColourDispStats_s colourDisp;
  int32_t type;  // +892
  float restTime;  // +896
  float rotTime;  // +900
  float sproutDelayDuration;  // +904
  float damping;  // +908
};

struct statsAvatarCrate_s {
  statsAvatarCommon_s avatarCommon;
  int32_t kind;  // +840
};

struct statsAvatarCursor_Texture_s {
  uint8_t aid[kAidSize];
  float defaultSize;
};

struct statsAvatarCursor_Alpha_s {
  float min;
  float max;
  float blendRate;
};

struct statsAvatarCursor_Height_s {
  float defaultHeight;
  float rate;
};

struct statsAvatarCursor_s {
  statsAvatarCommon_s avatarCommon;
  statsAvatarCursor_Texture_s texture;
  int32_t type;  // +856
  statsAvatarCursor_Alpha_s alpha;
  float rotRate;  // +872
  float scaleRate;  // +876
  char sfxId[128];  // +880
  uint8_t emitterAid[kAidSize];  // +1008
  statsAvatarCursor_Height_s height;
  uint8_t appearanceAid[kAidSize];  // +1024
};

struct statsAvatarEgg_Hatch_s {
  float time;
  int32_t noAutoHatch;
  int32_t cantBeSmashed;
};

struct statsAvatarEgg_s {
  statsAvatarCommon_s avatarCommon;
  statsAvatarEgg_Hatch_s hatch;
  int32_t produceDb;  // +852
  int32_t specialProduceDb;  // +856
  float specialProduceProb;  // +860
  float specialProduceIdleTime;  // +864
  int32_t hasProduceTextureChange;  // +868
};

struct statsAvatarFence_s {
  statsAvatarCommon_s avatarCommon;
  int32_t isFixed;  // +840
  int32_t isAGate;  // +844
};

struct statsAvatarFertiliser_s {
  statsAvatarCommon_s avatarCommon;
  float pourMoveSpeed;  // +840
  float pourSpeed;  // +844
  uint32_t fertiliserEffectMask;  // +848
  uint32_t catalystMask;  // +852
  int32_t switchId;  // +856
  int32_t colour;  // +860
};

struct statsAvatarFertiliserPile_s {
  statsAvatarCommon_s avatarCommon;
  int32_t fertiliserToolLevel;  // +840
  int32_t colourDisp;  // +844
  float lifeDuration;  // +848
  float rotBlendDuration;  // +852
  float rotDuration;  // +856
  float fadeDuration;  // +860
};

struct statsAvatarFlowerHead_s {
  statsAvatarCommon_s avatarCommon;
  bifColourDispStats_s colourDisp;
  float restTimer;  // +892
  float fadeTimer;  // +896
  float damping;  // +900
  int32_t tinkeredInTo;  // +904
};

struct mlV2_s {
  float x;
  float y;
};

struct statsAvatarFruit_Timers_s {
  float matureTime;
  mlV2_s matureVariation;
  float standTime;
  float rotTime;
  float dieTime;
  float ripenTime;
  float rottingTime;
};

struct statsAvatarFruit_s {
  statsAvatarCommon_s avatarCommon;
  int32_t doesntDrop;  // +840
  statsAvatarFruit_Timers_s timers;
  float velocityScale;  // +876
  float oldAgeScale;  // +880
  int32_t tinkeredInTo;  // +884
  int32_t acidBreathInTo;  // +888
  float damping;  // +892
};

struct statsAvatarHomeBed_s {
  int32_t beds;
};

struct statsAvatarHomeProduceShed_s {
  uint8_t produceFlyEmitterAid[kAidSize];
  uint8_t produceHitEmitterAid[kAidSize];
  float initialVelocity;
  float maxFXHeight;
};

struct statsAvatarHome_s {
  statsAvatarCommon_s avatarCommon;
  float soilSkirtRadius;  // +840
  statsAvatarHomeBed_s bedding;
  uint8_t viewInteriorAid[kAidSize];  // +848
  uint8_t usersAid[kAidSize];  // +856
  uint8_t locatorEmitterAid[kAidSize];  // +864
  statsAvatarHomeProduceShed_s produceShed;
  uint32_t interiorAudioCue;  // +896
};

struct mlVec {
  float x;
  float y;
  float z;
};

struct statsAvatarHouseBlock_s {
  statsAvatarCommon_s avatarCommon;
  int32_t buildingTime;  // +840
  uint32_t switchMask;  // +844
  mlVec shift;
  float yaw;  // +860
  int32_t specialBuilding;  // +864
};

struct supportPinataAvatarSweetCommonStats_s {
  float healthyTimePeriod;
  float rottenTimePeriod;
  float hiddenFromAiTime;
  float damping;
  int32_t useFX;
  char sweetFX[128];
  char sweetCue[128];
  int32_t hasBadSmell;
  float badSmellRange;
};

struct statsAvatarLifeSweet_Effect_s {
  int32_t effectValue;
  int32_t effectPests;
};

struct statsAvatarLifeSweet_s {
  statsAvatarCommon_s avatarCommon;
  supportPinataAvatarSweetCommonStats_s sweetStats;
  statsAvatarLifeSweet_Effect_s priceIncrease;
};

struct statsAvatarMoney_s {
  statsAvatarCommon_s avatarCommon;
  uint32_t credits;  // +840
};

struct statsAvatarPacket_s {
  statsAvatarCommon_s avatarCommon;
  int32_t contentsTagDb;  // +840
  int32_t uses;  // +844
};

struct statsAvatarProduce_s {
  statsAvatarCommon_s avatarCommon;
  int32_t tinkeredInTo;  // +840
  int32_t canBeSquashed;  // +844
};

struct statsAvatarProjectile_RotationSpeed_s {
  float p;
  float y;
  float r;
};

struct statsAvatarProjectile_s {
  statsAvatarCommon_s avatarCommon;
  uint8_t particleEmitter[kAidSize];  // +840
  uint8_t hitflashEmitter[kAidSize];  // +848
  float tailEffectScale;  // +856
  float hitFlashEffectScale;  // +860
  uint32_t projectileHitSfx;  // +864
  uint32_t projectileMovementSfx;  // +868
  int32_t explodeProjectileId;  // +872
  float fadeOutTime;  // +876
  statsAvatarProjectile_RotationSpeed_s projectileRotationSpeed;
};

struct statsAvatarPropAbilities_s {
  int32_t canWard;
  int32_t wardAwayAnimalTag;
  int32_t canBeRepositioned;
};

struct perimeterStone_s {
  float risingVelocity;
  uint8_t appearingEmitterAid[kAidSize];
  uint8_t movingEmitterAid[kAidSize];
};

struct statsAvatarPropGlobalEffects_s {
  uint32_t effectsMask;
};

struct statsAvatarProp_s {
  statsAvatarCommon_s avatarCommon;
  statsAvatarPropAbilities_s _whenOn;
  float lifespanExtendFactor;  // +852
  int32_t isGardenJunk;  // +856
  int32_t isTotemPiece;  // +860
  perimeterStone_s perimeterStone;
  statsAvatarPropGlobalEffects_s globalEffects;
  int32_t canBurn;  // +892
  int32_t canSwitchOnOff;  // +896
  int32_t isWeatherController;  // +900
  uint8_t locatorEmitterAid[kAidSize];  // +904
  uint8_t sparkEmitterAid[kAidSize];  // +912
  uint8_t introPip[kAidSize];  // +920
};

struct statsAvatarSeed_Timers_s {
  float stand;
  float plant;
  float rot;
  float die;
};

struct statsAvatarSeed_Weed_s {
  int32_t specialAbility;
};

struct statsAvatarSeed_s {
  statsAvatarCommon_s avatarCommon;
  bifColourDispStats_s colourDisp;
  int32_t produceDb;  // +892
  int32_t isWeed;  // +896
  int32_t selfSeed;  // +900
  statsAvatarSeed_Timers_s timers;
  uint32_t preferredSurfaces;  // +920
  float exclusionRadiusScale;  // +924
  int32_t maxNumTrgPosToLookFor;  // +928
  uint32_t playerPoints;  // +932
  float oldAgeScale;  // +936
  float damping;  // +940
  statsAvatarSeed_Weed_s weed;
};

struct statsAvatarSeedHole_s {
  statsAvatarCommon_s avatarCommon;
  float fxTimer;  // +840
  float delayTimer;  // +844
  uint8_t golfHoleWonAid[kAidSize];  // +848
};

struct statsAvatarShopKeeper_s {
  statsAvatarCommon_s avatarCommon;
  char gossipFilter[128];  // +840
  char speechPhraseFilter[128];  // +968
  uint8_t shopReqsLoctext[kAidSize];  // +1096
  uint8_t introCutsceneId[kAidSize];  // +1104
  char introCueId[128];  // +1112
};

struct statsAvatarSlotMachine_s {
  statsAvatarCommon_s avatarCommon;
  int32_t shopType;  // +840
};

struct statsAvatarSpade_PondHole_s {
  float depth;
  float radius;
};

struct statsAvatarSpade_SeedHole_s {
  float depth;
  float radius;
  uint32_t preferredSurfaces;
};

struct statsAvatarSpade_s {
  statsAvatarCommon_s avatarCommon;
  statsAvatarSpade_PondHole_s pondHole;
  statsAvatarSpade_SeedHole_s seedHole;
  float hitHoldDuration;  // +860
  float multiSpankMoveSpeed;  // +864
};

struct statsAvatarSpadePart_s {
  statsAvatarCommon_s avatarCommon;
  int32_t type;  // +840
  uint32_t level;  // +844
  int32_t attachToLocator;  // +848
};

struct statsAvatarSurface_s {
  statsAvatarCommon_s avatarCommon;
  uint8_t texture[kAidSize];  // +840
};

struct statsAvatarSweet_Effect_s {
  int32_t effectValue;
  int32_t effectNonPests;
  int32_t effectPests;
};

struct statsAvatarSweet_s {
  statsAvatarCommon_s avatarCommon;
  supportPinataAvatarSweetCommonStats_s sweetStats;
  statsAvatarSweet_Effect_s dizzy;
  statsAvatarSweet_Effect_s sick;
  statsAvatarSweet_Effect_s poison;
  statsAvatarSweet_Effect_s angry;
  statsAvatarSweet_Effect_s scared;
  statsAvatarSweet_Effect_s cheered;
  statsAvatarSweet_Effect_s whacked;
  statsAvatarSweet_Effect_s becomeResident;
  statsAvatarSweet_Effect_s becomeNonResident;
  statsAvatarSweet_Effect_s growUp;
  statsAvatarSweet_Effect_s becomeYoung;
  statsAvatarSweet_Effect_s explode;
  statsAvatarSweet_Effect_s sleep;
  statsAvatarSweet_Effect_s eat;
  statsAvatarSweet_Effect_s makeExit;
  int32_t happyMeterEventId;  // +1304
  statsAvatarSweet_Effect_s priceIncrease;
};

struct statsAvatarVegetable_s {
  statsAvatarCommon_s avatarCommon;
  bifColourDispStats_s colourDisp;
  bifLifespanStats_s lifespan;
  int32_t hasAStem;  // +916
  float fadeDelay;  // +920
  int32_t tinkeredInTo;  // +924
  int32_t acidBreathInTo;  // +928
  float damping;  // +932
};

struct statsAvatarWateringCan_s {
  statsAvatarCommon_s avatarCommon;
  float pourMoveSpeed;  // +840
  float pourSpeed;  // +844
  float pourPause;  // +848
  float refillRate;  // +852
  uint32_t numDoses;  // +856
  int32_t infiniteWater;  // +860
  int32_t doseType;  // +864
};

struct entityAvatarPinataBagRingParams_s {
  float height;
};

struct statsAvatarBag_s {
  statsAvatarCommon_s avatarCommon;
  int32_t contentsClass;  // +840
  uint8_t contentsGroup[kAidSize];  // +848
  uint32_t toolLevel;  // +856
  entityAvatarPinataBagRingParams_s ringParams;
};

struct uiXuiLoadListEntry_Structure_s {
  int32_t type;
};

struct uiXuiLoadListEntry_Scene_Structure_s {
  uiXuiLoadListEntry_Structure_s entry;
  uint32_t sizeOf;
  char scene[256];
};

struct statsAvatarSignpost_s {
  statsAvatarCommon_s avatarCommon;
  uiXuiLoadListEntry_Scene_Structure_s xuiScene;
  uint8_t subGardenScriptAid[kAidSize];  // +1104
  int32_t threadId;  // +1112
  int32_t playsDefaultAnim;  // +1116
  uint8_t texture[kAidSize];  // +1120
  char textureOverride[32];  // +1128
};

struct statsAvatarToySpeeds_s {
  float base;
  float lowest;
  float highest;
  float riderShare;
  float gardenValueTop;
};

struct statsAvatarToy_s {
  statsAvatarCommon_s avatarCommon;
  int32_t kind;  // +840
  int32_t hasActions;  // +844
  int32_t canBeSquashed;  // +848
  int32_t snapsToSurface;  // +852
  uint8_t maxUserSize;  // +856
  uint8_t squashSize;  // +857
  statsAvatarToySpeeds_s speeds;
  uint32_t engineCue;  // +884
  int32_t makesSweets;  // +888
  uint8_t sweetPickUpFx[kAidSize];  // +896
  uint8_t sweetDropFx[kAidSize];  // +904
  int32_t sweetTag;  // +912
  float sweetTime;  // +916
  int32_t pinatasReact;  // +920
  uint8_t reactTurns;  // +924
  uint32_t podValue;  // +928
};

struct statsAvatarTrap_s {
  statsAvatarCommon_s avatarCommon;
  float wibbleTime;  // +840
  float wobbleTime;  // +844
};
// ---- generated: end ----

// The record of a kind, from the statsCommon_s every kind starts with (the caller knows the kind, by the tag's class).
template <typename Kind>
const Kind* StatsAs(const statsCommon_s* common) {
  static_assert(std::is_standard_layout_v<Kind>);
  return reinterpret_cast<const Kind*>(common);
}

// The same for a record the caller writes through (the accessors that answer a pointer into it).
template <typename Kind>
Kind* StatsAs(statsCommon_s* common) {
  static_assert(std::is_standard_layout_v<Kind>);
  return reinterpret_cast<Kind*>(common);
}

// A value read from the record of a kind, or the value's zero without a record (where the original read the guest's
// low memory):  StatsRead<statsActorAnimal_s>(common, [](const statsActorAnimal_s& s) { return s.evolutionTag; })
template <typename Kind, typename Read>
auto StatsRead(const statsCommon_s* common, Read read) -> decltype(read(std::declval<const Kind&>())) {
  using Value = decltype(read(std::declval<const Kind&>()));
  return common != nullptr ? read(*StatsAs<Kind>(common)) : Value{};
}

// ---------------------------------------------------------------------------------------------------------------------
// The manager
// ---------------------------------------------------------------------------------------------------------------------

// One row of the chance tables statsAvatarBifTreeRollChance searches: a venus flytrap's injure outcomes (the fight
// value compared and the chance it injures).
using statsAvatarBifTreeChance_s = injureOutcome_s;

// statsManagerUnit_s: one loaded stats asset.
struct statsManagerUnit_s {
  Ptr<statsCommon_s> common;  // the asset's record (the record of its kind, which starts with this)
  int32_t tag;                // supportPinataTag_e
  uint32_t refCount;
};

// The manager's lookup has a slot a tag id: statsManagerLookupEntries(), that is tags::End() (2,260 on the guest, 9040
// bytes of pointers), made at statsManagerInit and cleared by statsManagerClearLookup (docs/native_tags.md 3.3).

// statsManager_s: the loaded stats, in a memory container and by tag.
struct statsManager_s {
  int32_t initialised;
  ds::dsMemoryContainer_s list;         // the units
  Ptr<Ptr<statsManagerUnit_s>> lookup;  // statsManagerLookupEntries() units by tag
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/stats/stats_types.h).
static_assert(sizeof(statsManagerUnit_s) == 0xC && sizeof(statsManager_s) == 0x28);
#endif

}  // namespace detip::native::stats
