#pragma once

// entity_strategy_params, native: the records of the strategy parameter assets that carry fields past the flags
// (aid_misc_pinata_actor_animal_strategyid_<name>; docs/native_install.md 10.4, Misc as native records). Each record
// starts with the flags every strategy's parameters have (entityStrategyPinataAnimalIdParams_s, which the selectors
// read through their entries' params pointer), then the fields its strategy reads, each filled by the misc loader from
// the json's field of the same name (assets/loaders/misc/misc_strategy.cpp). A strategy casts
// entityStrategyPinataAnimalIdParamsGet's pointer to its record. The texts took the bytes of their array on the
// console; what no native reader reads stays in the json.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::entity {

// A group of the go mining booty: its weight and its stats name.
struct GoMiningBootyGroup_s {
  int32_t weight;
  char statsName[128];
};

// A tinker outcome of a service level: the chances it improves, breaks or destroys the item, and its effect's aid.
struct entityStrategyPinataAnimalIdTinkerOutcome_s {
  int32_t improve;
  int32_t breakIt;
  int32_t destroy;
  char effectAid[128];
};

// The approachgarden strategy's parameters (aid_misc_pinata_actor_animal_strategyid_approachgarden).
struct entityStrategyPinataAnimalIdApproachGardenParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float waitMin;
  float waitMax;
};

// The becomeresident strategy's parameters (aid_misc_pinata_actor_animal_strategyid_becomeresident).
struct entityStrategyPinataAnimalIdBecomeResidentParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float investigateMin;
  float investigateMax;
  float waitTime;
  uint8_t cheersFirst;
  uint8_t cheersAgain;
};

// The burning strategy's parameters (aid_misc_pinata_actor_animal_strategyid_burning).
struct entityStrategyPinataAnimalIdBurningParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char fireTag[128];
};

// The evolve strategy's parameters (aid_misc_pinata_actor_animal_strategyid_evolve).
struct evolveParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char burnEmitter[128];
  char trailParams[128];
};

// The excludedsurfacepanic strategy's parameters (aid_misc_pinata_actor_animal_strategyid_excludedsurfacepanic).
struct explodeParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char explosion[128];
};

// The exercise strategy's parameters (aid_misc_pinata_actor_animal_strategyid_exercise).
struct exerciseParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float timeMin;
  float timeMax;
};

// The exit strategy's parameters (aid_misc_pinata_actor_animal_strategyid_exit).
struct exitParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float alertInterval;
  int32_t alertCount;
};

// The getcaught strategy's parameters (aid_misc_pinata_actor_animal_strategyid_getcaught).
struct GetCaughtParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float shrinkTime;
  float regrowTime;
};

// The getromancesweets strategy's parameters (aid_misc_pinata_actor_animal_strategyid_getromancesweets).
struct GetRomanceSweetsParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float blockMinutes;
};

// The gogym strategy's parameters (aid_misc_pinata_actor_animal_strategyid_gogym).
struct GoGymParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char sceneLabel[128];
};

// The gohome strategy's parameters (aid_misc_pinata_actor_animal_strategyid_gohome).
struct GoHomeParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float approachTime;
  float landTime;
};

// The gomining strategy's parameters (aid_misc_pinata_actor_animal_strategyid_gomining).
struct GoMiningParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  GoMiningBootyGroup_s booty[4];
  GoMiningBootyGroup_s bootyNearHome[4];
  float digTime;
  float bootyTime;
  float safeRadiusMin;
  float safeRadiusMax;
  float throwSpeedY;
  float gravity;
  uint32_t bootyStat;
  float bootyChance;
  char mudFlyFx[128];
  char mudHitFx[128];
};

// The groom strategy's parameters (aid_misc_pinata_actor_animal_strategyid_groom).
struct GroomParams {
  entityStrategyPinataAnimalIdParams_s header;
  float timeMin;
  float timeMax;
};

// The guard strategy's parameters (aid_misc_pinata_actor_animal_strategyid_guard).
struct GuardParams {
  entityStrategyPinataAnimalIdParams_s header;
  float searchInterval;
  float cornerMargin;
  float patrolChance;
  float patrolInterval;
  int32_t scareRandomLevel;
  int32_t scareLevel;
};

// The harvest strategy's parameters (aid_misc_pinata_actor_animal_strategyid_harvest).
struct HarvestParams {
  entityStrategyPinataAnimalIdParams_s header;
  float homeScale;
  float distance;
};

// The helperentergarden strategy's parameters (aid_misc_pinata_actor_animal_strategyid_helperentergarden).
struct HelperEnterGardenParams {
  entityStrategyPinataAnimalIdParams_s header;
  int32_t contractTries;
  int32_t retryWait;
};

// The hunt strategy's parameters (aid_misc_pinata_actor_animal_strategyid_hunt): how much a chase's chance drops for a
// prey being forced to attack.
struct HuntParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float chanceDrop;
};

// The interactwithhelper strategy's parameters (aid_misc_pinata_actor_animal_strategyid_interactwithhelper).
struct InteractWithHelperParams {
  entityStrategyPinataAnimalIdParams_s header;
  float approachTime;
};

// The investigate strategy's parameters (aid_misc_pinata_actor_animal_strategyid_investigate).
struct InvestigateParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float hoverTime;
};

// The lookingarden strategy's parameters (aid_misc_pinata_actor_animal_strategyid_lookingarden).
struct LookInGardenParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float waitMin;
  float waitMax;
};

// The nap strategy's parameters (aid_misc_pinata_actor_animal_strategyid_nap).
struct DozeParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float timeMin;
  float timeMax;
};

// The peek strategy's parameters (aid_misc_pinata_actor_animal_strategyid_peek).
struct PeekWaitParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float shortest;
  float longest;
};

// The performtrick strategy's parameters (aid_misc_pinata_actor_animal_strategyid_performtrick).
struct PerformTrickParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float performWait;
  float afterWait;
};

// The pestblowup strategy's parameters (aid_misc_pinata_actor_animal_strategyid_pestblowup).
struct PestBlowUpParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  uint32_t itemCount;
};

// The pestkillthemood strategy's parameters (aid_misc_pinata_actor_animal_strategyid_pestkillthemood).
struct PestKillTheMoodParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float heartbreakMinutes;
  char fxTag[128];
  uint16_t fxLocator;
};

// The pestpoisonanimal strategy's parameters (aid_misc_pinata_actor_animal_strategyid_pestpoisonanimal): the model of
// the drops its bite draws from the victim (effectPinataVampire).
struct PestPoisonAnimalParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char dropModel[128];
};

// The playcopycat strategy's parameters (aid_misc_pinata_actor_animal_strategyid_playcopycat).
struct PlayCopycatParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  int32_t actionsToWin;
};

// The playwaitforleader strategy's parameters (aid_misc_pinata_actor_animal_strategyid_playwaitforleader).
struct PlayWaitForLeaderParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float joinChance[5];
};

// The reacttospadehit strategy's parameters (aid_misc_pinata_actor_animal_strategyid_reacttospadehit).
struct ReactToSpadeHitParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float flagTime;
  float confiscateTime;
};

// The reconstructing strategy's parameters (aid_misc_pinata_actor_animal_strategyid_reconstructing).
struct ReconstructingParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  char explode[128];
};

// The rest strategy's parameters (aid_misc_pinata_actor_animal_strategyid_rest).
struct RestParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float turnChance;
};

// The roamsubgarden strategy's parameters (aid_misc_pinata_actor_animal_strategyid_roamsubgarden).
struct RoamSubGardenParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  int32_t spotCount;
  float baitInterval;
  float spotClose;
  float spotFar;
};

// The ruffianpickfight strategy's parameters (aid_misc_pinata_actor_animal_strategyid_ruffianpickfight).
struct RuffianPickFightParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float animalShare;
};

// The ruffiansteal strategy's parameters (aid_misc_pinata_actor_animal_strategyid_ruffiansteal).
struct RuffianStealParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  int32_t sneakSteps;
  float sweetRadius;
  float approachDistance;
  char collectSweetEmitterAid[128];
  float ticksToEat;
  int32_t valuableChance;
};

// The seedosinspectplants strategy's parameters (aid_misc_pinata_actor_animal_strategyid_seedosinspectplants).
struct SeedosInspectPlantsParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  int32_t plantsToInspect;
};

// The seedoslookforseeds strategy's parameters (aid_misc_pinata_actor_animal_strategyid_seedoslookforseeds).
struct SeedosLookForSeedsParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float lookTimeMin;
  float lookTimeMax;
};

// The seedoswaitforplayertalk strategy's parameters (aid_misc_pinata_actor_animal_strategyid_seedoswaitforplayertalk).
struct SeedosWaitForPlayerTalkParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float idleTimeMin;
  float idleTimeMax;
};

// The sick strategy's parameters (aid_misc_pinata_actor_animal_strategyid_sick).
struct SickParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float illnessTimeMin;
  float illnessTimeMax;
};

// The sleep strategy's parameters (aid_misc_pinata_actor_animal_strategyid_sleep).
struct SleepParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float groggyTime;
  float wakeTime;
};

// The storkdeliveregg strategy's parameters (aid_misc_pinata_actor_animal_strategyid_storkdeliveregg).
struct StorkDeliverEggParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float arriveTime;
};

// The tinker strategy's parameters (aid_misc_pinata_actor_animal_strategyid_tinker).
struct entityStrategyPinataAnimalIdTinkerParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  entityStrategyPinataAnimalIdTinkerOutcome_s outcomes[3];
};

// The trampled strategy's parameters (aid_misc_pinata_actor_animal_strategyid_trampled).
struct entityStrategyPinataAnimalIdMoveParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  uint8_t avoidStep;
};

// The trappedattract strategy's parameters (aid_misc_pinata_actor_animal_strategyid_trappedattract).
struct entityStrategyPinataAnimalIdTrappedAttractParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float warningInterval;
  int32_t maxWarnings;
};

// The trappedbygate strategy's parameters (aid_misc_pinata_actor_animal_strategyid_trappedbygate).
struct entityStrategyPinataAnimalIdTrappedByGateParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float alertTime;
  int32_t alerts;
};

// The turnanimalintocoins strategy's parameters (aid_misc_pinata_actor_animal_strategyid_turnanimalintocoins).
struct entityStrategyPinataAnimalIdTurnAnimalIntoCoinsParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float coinsWait;
};

// The visit strategy's parameters (aid_misc_pinata_actor_animal_strategyid_visit).
struct VisitParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float waitLeast;
  float waitMost;
  float sweetRadius;
  float scaredDistance;
  float scaredSpread;
  float boldDistance;
  float boldSpread;
  uint8_t bravery;
  int32_t visitChances[10][6];  // per visit count: the chances in percent of staying
  int32_t quickVisitChances[10];
  float visitTimeLimit;
};

// The wander strategy's parameters (aid_misc_pinata_actor_animal_strategyid_wander).
struct WanderParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float walkSpeedMin;
  float walkSpeedMax;
  float runSpeedMin;
  float runSpeedMax;
  float fixedSpeed;
};

// The water strategy's parameters (aid_misc_pinata_actor_animal_strategyid_water).
struct WaterParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float wanderNear;
  float wanderFar;
  int32_t rounds;
};

// The weed strategy's parameters (aid_misc_pinata_actor_animal_strategyid_weed).
struct WeedParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  float mistakeChance;
  float rowStepZ;
  float rowStepX;
  int32_t maxWeeds;
};

// The wretched strategy's parameters (aid_misc_pinata_actor_animal_strategyid_wretched).
struct WretchedParams_s {
  entityStrategyPinataAnimalIdParams_s header;
  uint32_t leaveChance;
  uint32_t wretchedTimeAdded;
  float sulkHours;
  float sulkWaitLeast;
  float sulkWaitMost;
  float blockTime;
};

}  // namespace detip::native::entity
