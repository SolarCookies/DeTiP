// The misc loader's kinds of the strategies' parameters and tables (misc_kinds.h): the escape wait times, the directed
// priority list, and every asset
// aid_misc_pinata_actor_animal_strategyid_<name>. Each starts with the flags the selectors read
// (entity::entityStrategyPinataAnimalIdParams_s, game/entity/entity_strategy/entity_strategy_types.h, the json's
// required and forbidden); the strategies that read fields past them have a record of their own
// (game/entity/entity_strategy/entity_strategy_params_types.h), its kind named "strategy params <name>" by the converter,
// its fields filled here by name (the converter's kinds of the same names list the same fields, in the records' order).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

void Flags(Fields& fields, entity::entityStrategyPinataAnimalIdParams_s& flags) {
  fields.Read("required", flags.required);
  fields.Read("forbidden", flags.forbidden);
}

bool EscapeWaitTimes(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::escapeWaitTimesTable_s table;
  table.levels.resize(fields.Count("levels"));
  for (uint32_t i = 0; i < table.levels.size(); ++i) {
    fields.Read(Fields::Item("levels", i, "tightest"), table.levels[i].tightest);
    fields.Read(Fields::Item("levels", i, "loosest"), table.levels[i].loosest);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.levels);
  return fields.Give(std::move(table), bytes, out, problem);
}

// The strategy tables: plain runs of values (entityStrategyPinataAnimalTable_s reads the record as its array).
bool StrategyScoutAttempts(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalScoutAttempts_s table{};
  fields.Read("attempts", table.attempts);
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool StrategyInvestigateOrder(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalInvestigateOrder_s table{};
  fields.Read("order", table.order);
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool StrategyIllness(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIllness_s table{};
  fields.Read("chances", table.chances);
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool StrategyAggressionInvestigate(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalAggressionInvestigate_s table{};
  fields.Read("reactions", table.reactions);
  return fields.Give(std::move(table), sizeof(table), out, problem);
}

bool DirectedPriority(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalDirectedPriority_s priority;
  priority.ids.resize(fields.Count("records"));
  for (uint32_t i = 0; i < priority.ids.size(); ++i) {
    fields.Read(Fields::Item("records", i, "directedId"), priority.ids[i]);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(priority)) + BytesOf(priority.ids);
  return fields.Give(std::move(priority), bytes, out, problem);
}

// A strategy that reads only the flags.
bool Params(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdParams_s params{};
  Flags(fields, params);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyApproachgarden(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdApproachGardenParams_s params{};
  Flags(fields, params.header);
  fields.Read("waitMin", params.waitMin);
  fields.Read("waitMax", params.waitMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyBecomeresident(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdBecomeResidentParams_s params{};
  Flags(fields, params.header);
  fields.Read("investigateMin", params.investigateMin);
  fields.Read("investigateMax", params.investigateMax);
  fields.Read("waitTime", params.waitTime);
  fields.Read("cheersFirst", params.cheersFirst);
  fields.Read("cheersAgain", params.cheersAgain);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyBurning(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdBurningParams_s params{};
  Flags(fields, params.header);
  fields.Text("fireTag", params.fireTag);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyEvolve(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::evolveParams_s params{};
  Flags(fields, params.header);
  fields.Text("burnEmitter", params.burnEmitter);
  fields.Text("trailParams", params.trailParams);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyExcludedsurfacepanic(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::explodeParams_s params{};
  Flags(fields, params.header);
  fields.Text("explosion", params.explosion);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyExercise(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::exerciseParams_s params{};
  Flags(fields, params.header);
  fields.Read("timeMin", params.timeMin);
  fields.Read("timeMax", params.timeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyExit(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::exitParams_s params{};
  Flags(fields, params.header);
  fields.Read("alertInterval", params.alertInterval);
  fields.Read("alertCount", params.alertCount);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGetcaught(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GetCaughtParams_s params{};
  Flags(fields, params.header);
  fields.Read("shrinkTime", params.shrinkTime);
  fields.Read("regrowTime", params.regrowTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGetromancesweets(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GetRomanceSweetsParams_s params{};
  Flags(fields, params.header);
  fields.Read("blockMinutes", params.blockMinutes);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGogym(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GoGymParams_s params{};
  Flags(fields, params.header);
  fields.Text("sceneLabel", params.sceneLabel);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGohome(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GoHomeParams_s params{};
  Flags(fields, params.header);
  fields.Read("approachTime", params.approachTime);
  fields.Read("landTime", params.landTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGomining(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GoMiningParams_s params{};
  Flags(fields, params.header);
  for (uint32_t i = 0; i < 4; ++i) {
    fields.Read(Fields::Item("booty", i, "weight"), params.booty[i].weight);
    fields.Text(Fields::Item("booty", i, "statsName"), params.booty[i].statsName);
  }
  for (uint32_t i = 0; i < 4; ++i) {
    fields.Read(Fields::Item("bootyNearHome", i, "weight"), params.bootyNearHome[i].weight);
    fields.Text(Fields::Item("bootyNearHome", i, "statsName"), params.bootyNearHome[i].statsName);
  }
  fields.Read("digTime", params.digTime);
  fields.Read("bootyTime", params.bootyTime);
  fields.Read("safeRadiusMin", params.safeRadiusMin);
  fields.Read("safeRadiusMax", params.safeRadiusMax);
  fields.Read("throwSpeedY", params.throwSpeedY);
  fields.Read("gravity", params.gravity);
  fields.Read("bootyStat", params.bootyStat);
  fields.Read("bootyChance", params.bootyChance);
  fields.Text("mudFlyFx", params.mudFlyFx);
  fields.Text("mudHitFx", params.mudHitFx);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGroom(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GroomParams params{};
  Flags(fields, params.header);
  fields.Read("timeMin", params.timeMin);
  fields.Read("timeMax", params.timeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyGuard(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::GuardParams params{};
  Flags(fields, params.header);
  fields.Read("searchInterval", params.searchInterval);
  fields.Read("cornerMargin", params.cornerMargin);
  fields.Read("patrolChance", params.patrolChance);
  fields.Read("patrolInterval", params.patrolInterval);
  fields.Read("scareRandomLevel", params.scareRandomLevel);
  fields.Read("scareLevel", params.scareLevel);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyHarvest(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::HarvestParams params{};
  Flags(fields, params.header);
  fields.Read("homeScale", params.homeScale);
  fields.Read("distance", params.distance);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyHelperentergarden(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::HelperEnterGardenParams params{};
  Flags(fields, params.header);
  fields.Read("contractTries", params.contractTries);
  fields.Read("retryWait", params.retryWait);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyHunt(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::HuntParams_s params{};
  Flags(fields, params.header);
  fields.Read("chanceDrop", params.chanceDrop);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyInteractwithhelper(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::InteractWithHelperParams params{};
  Flags(fields, params.header);
  fields.Read("approachTime", params.approachTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyInvestigate(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::InvestigateParams_s params{};
  Flags(fields, params.header);
  fields.Read("hoverTime", params.hoverTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyLookingarden(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::LookInGardenParams_s params{};
  Flags(fields, params.header);
  fields.Read("waitMin", params.waitMin);
  fields.Read("waitMax", params.waitMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyNap(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::DozeParams_s params{};
  Flags(fields, params.header);
  fields.Read("timeMin", params.timeMin);
  fields.Read("timeMax", params.timeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPeek(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PeekWaitParams_s params{};
  Flags(fields, params.header);
  fields.Read("shortest", params.shortest);
  fields.Read("longest", params.longest);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPerformtrick(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PerformTrickParams_s params{};
  Flags(fields, params.header);
  fields.Read("performWait", params.performWait);
  fields.Read("afterWait", params.afterWait);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPestblowup(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PestBlowUpParams_s params{};
  Flags(fields, params.header);
  fields.Read("itemCount", params.itemCount);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPestkillthemood(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PestKillTheMoodParams_s params{};
  Flags(fields, params.header);
  fields.Read("heartbreakMinutes", params.heartbreakMinutes);
  fields.Text("fxTag", params.fxTag);
  fields.Read("fxLocator", params.fxLocator);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPestpoisonanimal(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PestPoisonAnimalParams_s params{};
  Flags(fields, params.header);
  fields.Text("dropModel", params.dropModel);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPlaycopycat(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PlayCopycatParams_s params{};
  Flags(fields, params.header);
  fields.Read("actionsToWin", params.actionsToWin);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyPlaywaitforleader(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::PlayWaitForLeaderParams_s params{};
  Flags(fields, params.header);
  fields.Read("joinChance", params.joinChance);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyReacttospadehit(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::ReactToSpadeHitParams_s params{};
  Flags(fields, params.header);
  fields.Read("flagTime", params.flagTime);
  fields.Read("confiscateTime", params.confiscateTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyReconstructing(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::ReconstructingParams_s params{};
  Flags(fields, params.header);
  fields.Text("explode", params.explode);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyRest(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::RestParams_s params{};
  Flags(fields, params.header);
  fields.Read("turnChance", params.turnChance);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyRoamsubgarden(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::RoamSubGardenParams_s params{};
  Flags(fields, params.header);
  fields.Read("spotCount", params.spotCount);
  fields.Read("baitInterval", params.baitInterval);
  fields.Read("spotClose", params.spotClose);
  fields.Read("spotFar", params.spotFar);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyRuffianpickfight(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::RuffianPickFightParams_s params{};
  Flags(fields, params.header);
  fields.Read("animalShare", params.animalShare);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyRuffiansteal(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::RuffianStealParams_s params{};
  Flags(fields, params.header);
  fields.Read("sneakSteps", params.sneakSteps);
  fields.Read("sweetRadius", params.sweetRadius);
  fields.Read("approachDistance", params.approachDistance);
  fields.Text("collectSweetEmitterAid", params.collectSweetEmitterAid);
  fields.Read("ticksToEat", params.ticksToEat);
  fields.Read("valuableChance", params.valuableChance);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategySeedosinspectplants(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::SeedosInspectPlantsParams_s params{};
  Flags(fields, params.header);
  fields.Read("plantsToInspect", params.plantsToInspect);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategySeedoslookforseeds(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::SeedosLookForSeedsParams_s params{};
  Flags(fields, params.header);
  fields.Read("lookTimeMin", params.lookTimeMin);
  fields.Read("lookTimeMax", params.lookTimeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategySeedoswaitforplayertalk(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::SeedosWaitForPlayerTalkParams_s params{};
  Flags(fields, params.header);
  fields.Read("idleTimeMin", params.idleTimeMin);
  fields.Read("idleTimeMax", params.idleTimeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategySick(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::SickParams_s params{};
  Flags(fields, params.header);
  fields.Read("illnessTimeMin", params.illnessTimeMin);
  fields.Read("illnessTimeMax", params.illnessTimeMax);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategySleep(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::SleepParams_s params{};
  Flags(fields, params.header);
  fields.Read("groggyTime", params.groggyTime);
  fields.Read("wakeTime", params.wakeTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyStorkdeliveregg(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::StorkDeliverEggParams_s params{};
  Flags(fields, params.header);
  fields.Read("arriveTime", params.arriveTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyTinker(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdTinkerParams_s params{};
  Flags(fields, params.header);
  for (uint32_t i = 0; i < 3; ++i) {
    fields.Read(Fields::Item("outcomes", i, "improve"), params.outcomes[i].improve);
    fields.Read(Fields::Item("outcomes", i, "breakIt"), params.outcomes[i].breakIt);
    fields.Read(Fields::Item("outcomes", i, "destroy"), params.outcomes[i].destroy);
    fields.Text(Fields::Item("outcomes", i, "effectAid"), params.outcomes[i].effectAid);
  }
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyTrampled(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdMoveParams_s params{};
  Flags(fields, params.header);
  fields.Read("avoidStep", params.avoidStep);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyTrappedattract(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdTrappedAttractParams_s params{};
  Flags(fields, params.header);
  fields.Read("warningInterval", params.warningInterval);
  fields.Read("maxWarnings", params.maxWarnings);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyTrappedbygate(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdTrappedByGateParams_s params{};
  Flags(fields, params.header);
  fields.Read("alertTime", params.alertTime);
  fields.Read("alerts", params.alerts);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyTurnanimalintocoins(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityStrategyPinataAnimalIdTurnAnimalIntoCoinsParams_s params{};
  Flags(fields, params.header);
  fields.Read("coinsWait", params.coinsWait);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyVisit(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::VisitParams_s params{};
  Flags(fields, params.header);
  fields.Read("waitLeast", params.waitLeast);
  fields.Read("waitMost", params.waitMost);
  fields.Read("sweetRadius", params.sweetRadius);
  fields.Read("scaredDistance", params.scaredDistance);
  fields.Read("scaredSpread", params.scaredSpread);
  fields.Read("boldDistance", params.boldDistance);
  fields.Read("boldSpread", params.boldSpread);
  fields.Read("bravery", params.bravery);
  fields.Read("visitChances", params.visitChances);
  fields.Read("quickVisitChances", params.quickVisitChances);
  fields.Read("visitTimeLimit", params.visitTimeLimit);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyWander(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::WanderParams_s params{};
  Flags(fields, params.header);
  fields.Read("walkSpeedMin", params.walkSpeedMin);
  fields.Read("walkSpeedMax", params.walkSpeedMax);
  fields.Read("runSpeedMin", params.runSpeedMin);
  fields.Read("runSpeedMax", params.runSpeedMax);
  fields.Read("fixedSpeed", params.fixedSpeed);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyWater(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::WaterParams_s params{};
  Flags(fields, params.header);
  fields.Read("wanderNear", params.wanderNear);
  fields.Read("wanderFar", params.wanderFar);
  fields.Read("rounds", params.rounds);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyWeed(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::WeedParams_s params{};
  Flags(fields, params.header);
  fields.Read("mistakeChance", params.mistakeChance);
  fields.Read("rowStepZ", params.rowStepZ);
  fields.Read("rowStepX", params.rowStepX);
  fields.Read("maxWeeds", params.maxWeeds);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool StrategyWretched(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::WretchedParams_s params{};
  Flags(fields, params.header);
  fields.Read("leaveChance", params.leaveChance);
  fields.Read("wretchedTimeAdded", params.wretchedTimeAdded);
  fields.Read("sulkHours", params.sulkHours);
  fields.Read("sulkWaitLeast", params.sulkWaitLeast);
  fields.Read("sulkWaitMost", params.sulkWaitMost);
  fields.Read("blockTime", params.blockTime);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"strategy params", Params},
    {"escape wait times", EscapeWaitTimes},
    {"strategy scout attempts", StrategyScoutAttempts},
    {"strategy investigate order", StrategyInvestigateOrder},
    {"strategy illness", StrategyIllness},
    {"strategy aggression investigate", StrategyAggressionInvestigate},
    {"directed priority", DirectedPriority},
    {"strategy params approachgarden", StrategyApproachgarden},
    {"strategy params becomeresident", StrategyBecomeresident},
    {"strategy params burning", StrategyBurning},
    {"strategy params evolve", StrategyEvolve},
    {"strategy params excludedsurfacepanic", StrategyExcludedsurfacepanic},
    {"strategy params exercise", StrategyExercise},
    {"strategy params exit", StrategyExit},
    {"strategy params getcaught", StrategyGetcaught},
    {"strategy params getromancesweets", StrategyGetromancesweets},
    {"strategy params gogym", StrategyGogym},
    {"strategy params gohome", StrategyGohome},
    {"strategy params gomining", StrategyGomining},
    {"strategy params groom", StrategyGroom},
    {"strategy params guard", StrategyGuard},
    {"strategy params harvest", StrategyHarvest},
    {"strategy params helperentergarden", StrategyHelperentergarden},
    {"strategy params hunt", StrategyHunt},
    {"strategy params interactwithhelper", StrategyInteractwithhelper},
    {"strategy params investigate", StrategyInvestigate},
    {"strategy params lookingarden", StrategyLookingarden},
    {"strategy params nap", StrategyNap},
    {"strategy params peek", StrategyPeek},
    {"strategy params performtrick", StrategyPerformtrick},
    {"strategy params pestblowup", StrategyPestblowup},
    {"strategy params pestkillthemood", StrategyPestkillthemood},
    {"strategy params pestpoisonanimal", StrategyPestpoisonanimal},
    {"strategy params playcopycat", StrategyPlaycopycat},
    {"strategy params playwaitforleader", StrategyPlaywaitforleader},
    {"strategy params reacttospadehit", StrategyReacttospadehit},
    {"strategy params reconstructing", StrategyReconstructing},
    {"strategy params rest", StrategyRest},
    {"strategy params roamsubgarden", StrategyRoamsubgarden},
    {"strategy params ruffianpickfight", StrategyRuffianpickfight},
    {"strategy params ruffiansteal", StrategyRuffiansteal},
    {"strategy params seedosinspectplants", StrategySeedosinspectplants},
    {"strategy params seedoslookforseeds", StrategySeedoslookforseeds},
    {"strategy params seedoswaitforplayertalk", StrategySeedoswaitforplayertalk},
    {"strategy params sick", StrategySick},
    {"strategy params sleep", StrategySleep},
    {"strategy params storkdeliveregg", StrategyStorkdeliveregg},
    {"strategy params tinker", StrategyTinker},
    {"strategy params trampled", StrategyTrampled},
    {"strategy params trappedattract", StrategyTrappedattract},
    {"strategy params trappedbygate", StrategyTrappedbygate},
    {"strategy params turnanimalintocoins", StrategyTurnanimalintocoins},
    {"strategy params visit", StrategyVisit},
    {"strategy params wander", StrategyWander},
    {"strategy params water", StrategyWater},
    {"strategy params weed", StrategyWeed},
    {"strategy params wretched", StrategyWretched},
};

}  // namespace

std::span<const MiscKind> MiscKindsStrategy() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
