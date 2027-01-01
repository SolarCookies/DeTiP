// misc_check's kind checks of Strategy (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void Flags(Check& c, const entity::entityStrategyPinataAnimalIdParams_s& flags) {
  for (uint32_t i = 0; i < 8; ++i) c.U32(i * 4, flags.required[i], "required");
  for (uint32_t i = 0; i < 8; ++i) c.U32(0x20 + i * 4, flags.forbidden[i], "forbidden");
}

constexpr KindCheck kChecks[] = {
  {"strategy params", [](Check& c, const void* data) { Flags(c, *static_cast<const entity::entityStrategyPinataAnimalIdParams_s*>(data)); }},
  {"escape wait times", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::escapeWaitTimesTable_s*>(data);
    c.Count("levels", c.Size() / 8, r.levels.size());
    for (size_t i = 0; i < r.levels.size(); ++i) {
      c.U32(i * 8, r.levels[i].tightest, "tightest");
      c.U32(i * 8 + 4, r.levels[i].loosest, "loosest");
    }
  }},
  {"directed priority", [](Check& c, const void* data) {
    // entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks: records linked by their size (+4).
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalDirectedPriority_s*>(data);
    size_t n = 0;
    for (size_t at = 0; at + 8 <= c.Size() && n < r.ids.size(); ++n) {
      c.I32(at, r.ids[n], "directedId");
      if (c.Word(at + 4) == 0) { ++n; break; }
      at += c.Word(at + 4);
    }
    c.Count("records", n, r.ids.size());
  }},
  {"strategy params approachgarden", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdApproachGardenParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.waitMin, "waitMin");
    c.F32(0x44, r.waitMax, "waitMax");
  }},
  {"strategy params becomeresident", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdBecomeResidentParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.investigateMin, "investigateMin");
    c.F32(0x44, r.investigateMax, "investigateMax");
    c.F32(0x48, r.waitTime, "waitTime");
    c.U8(0x4C, r.cheersFirst, "cheersFirst");
    c.U8(0x4D, r.cheersAgain, "cheersAgain");
  }},
  {"strategy params burning", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdBurningParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.fireTag, "fireTag");
  }},
  {"strategy params evolve", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::evolveParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.burnEmitter, "burnEmitter");
    c.T(0xC0, 128, r.trailParams, "trailParams");
  }},
  {"strategy params excludedsurfacepanic", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::explodeParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.explosion, "explosion");
  }},
  {"strategy params exercise", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::exerciseParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.timeMin, "timeMin");
    c.F32(0x44, r.timeMax, "timeMax");
  }},
  {"strategy params exit", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::exitParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.alertInterval, "alertInterval");
    c.I32(0x44, r.alertCount, "alertCount");
  }},
  {"strategy params getcaught", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GetCaughtParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.shrinkTime, "shrinkTime");
    c.F32(0x44, r.regrowTime, "regrowTime");
  }},
  {"strategy params getromancesweets", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GetRomanceSweetsParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.blockMinutes, "blockMinutes");
  }},
  {"strategy params gogym", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GoGymParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.sceneLabel, "sceneLabel");
  }},
  {"strategy params gohome", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GoHomeParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.approachTime, "approachTime");
    c.F32(0x44, r.landTime, "landTime");
  }},
  {"strategy params gomining", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GoMiningParams_s*>(data);
    Flags(c, r.header);
    for (uint32_t i = 0; i < 4; ++i) {
      c.I32(0x40 + i * 132 + 0, r.booty[i].weight, "booty.weight");
      c.T(0x40 + i * 132 + 4, 128, r.booty[i].statsName, "booty.statsName");
    }
    for (uint32_t i = 0; i < 4; ++i) {
      c.I32(0x250 + i * 132 + 0, r.bootyNearHome[i].weight, "bootyNearHome.weight");
      c.T(0x250 + i * 132 + 4, 128, r.bootyNearHome[i].statsName, "bootyNearHome.statsName");
    }
    c.F32(0x460, r.digTime, "digTime");
    c.F32(0x464, r.bootyTime, "bootyTime");
    c.F32(0x468, r.safeRadiusMin, "safeRadiusMin");
    c.F32(0x46C, r.safeRadiusMax, "safeRadiusMax");
    c.F32(0x470, r.throwSpeedY, "throwSpeedY");
    c.F32(0x474, r.gravity, "gravity");
    c.U32(0x478, r.bootyStat, "bootyStat");
    c.F32(0x47C, r.bootyChance, "bootyChance");
    c.T(0x480, 128, r.mudFlyFx, "mudFlyFx");
    c.T(0x500, 128, r.mudHitFx, "mudHitFx");
  }},
  {"strategy params groom", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GroomParams*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.timeMin, "timeMin");
    c.F32(0x44, r.timeMax, "timeMax");
  }},
  {"strategy params guard", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::GuardParams*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.searchInterval, "searchInterval");
    c.F32(0x44, r.cornerMargin, "cornerMargin");
    c.F32(0x4C, r.patrolChance, "patrolChance");
    c.F32(0x50, r.patrolInterval, "patrolInterval");
    c.I32(0x54, r.scareRandomLevel, "scareRandomLevel");
    c.I32(0x58, r.scareLevel, "scareLevel");
  }},
  {"strategy params harvest", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::HarvestParams*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.homeScale, "homeScale");
    c.F32(0x44, r.distance, "distance");
  }},
  {"strategy params helperentergarden", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::HelperEnterGardenParams*>(data);
    Flags(c, r.header);
    c.I32(0x48, r.contractTries, "contractTries");
    c.I32(0x4C, r.retryWait, "retryWait");
  }},
  {"strategy params interactwithhelper", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::InteractWithHelperParams*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.approachTime, "approachTime");
  }},
  {"strategy params investigate", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::InvestigateParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.hoverTime, "hoverTime");
  }},
  {"strategy params lookingarden", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::LookInGardenParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.waitMin, "waitMin");
    c.F32(0x44, r.waitMax, "waitMax");
  }},
  {"strategy params nap", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::DozeParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.timeMin, "timeMin");
    c.F32(0x44, r.timeMax, "timeMax");
  }},
  {"strategy params peek", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PeekWaitParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.shortest, "shortest");
    c.F32(0x44, r.longest, "longest");
  }},
  {"strategy params performtrick", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PerformTrickParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.performWait, "performWait");
    c.F32(0x44, r.afterWait, "afterWait");
  }},
  {"strategy params pestblowup", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PestBlowUpParams_s*>(data);
    Flags(c, r.header);
    c.U32(0x40, r.itemCount, "itemCount");
  }},
  {"strategy params pestkillthemood", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PestKillTheMoodParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.heartbreakMinutes, "heartbreakMinutes");
    c.T(0x44, 128, r.fxTag, "fxTag");
    c.U16(0xC4, r.fxLocator, "fxLocator");
  }},
  {"strategy params pestpoisonanimal", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PestPoisonAnimalParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.dropModel, "dropModel");
  }},
  {"strategy params playcopycat", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PlayCopycatParams_s*>(data);
    Flags(c, r.header);
    c.I32(0x40, r.actionsToWin, "actionsToWin");
  }},
  {"strategy params playwaitforleader", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::PlayWaitForLeaderParams_s*>(data);
    Flags(c, r.header);
    for (uint32_t i = 0; i < 5; ++i) c.F32(0x40 + i * 4, r.joinChance[i], "joinChance");
  }},
  {"strategy params reacttospadehit", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::ReactToSpadeHitParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.flagTime, "flagTime");
    c.F32(0x44, r.confiscateTime, "confiscateTime");
  }},
  {"strategy params reconstructing", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::ReconstructingParams_s*>(data);
    Flags(c, r.header);
    c.T(0x40, 128, r.explode, "explode");
  }},
  {"strategy params rest", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::RestParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.turnChance, "turnChance");
  }},
  {"strategy params roamsubgarden", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::RoamSubGardenParams_s*>(data);
    Flags(c, r.header);
    c.I32(0x40, r.spotCount, "spotCount");
    c.F32(0x44, r.baitInterval, "baitInterval");
    c.F32(0x48, r.spotClose, "spotClose");
    c.F32(0x4C, r.spotFar, "spotFar");
  }},
  {"strategy params ruffianpickfight", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::RuffianPickFightParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.animalShare, "animalShare");
  }},
  {"strategy params ruffiansteal", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::RuffianStealParams_s*>(data);
    Flags(c, r.header);
    c.I32(0x40, r.sneakSteps, "sneakSteps");
    c.F32(0x44, r.sweetRadius, "sweetRadius");
    c.F32(0x48, r.approachDistance, "approachDistance");
    c.T(0x4C, 128, r.collectSweetEmitterAid, "collectSweetEmitterAid");
    c.F32(0xCC, r.ticksToEat, "ticksToEat");
    c.I32(0xD0, r.valuableChance, "valuableChance");
  }},
  {"strategy params seedosinspectplants", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::SeedosInspectPlantsParams_s*>(data);
    Flags(c, r.header);
    c.I32(0x40, r.plantsToInspect, "plantsToInspect");
  }},
  {"strategy params seedoslookforseeds", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::SeedosLookForSeedsParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.lookTimeMin, "lookTimeMin");
    c.F32(0x44, r.lookTimeMax, "lookTimeMax");
  }},
  {"strategy params seedoswaitforplayertalk", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::SeedosWaitForPlayerTalkParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.idleTimeMin, "idleTimeMin");
    c.F32(0x44, r.idleTimeMax, "idleTimeMax");
  }},
  {"strategy params sick", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::SickParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.illnessTimeMin, "illnessTimeMin");
    c.F32(0x44, r.illnessTimeMax, "illnessTimeMax");
  }},
  {"strategy params sleep", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::SleepParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x44, r.groggyTime, "groggyTime");
    c.F32(0x48, r.wakeTime, "wakeTime");
  }},
  {"strategy params storkdeliveregg", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::StorkDeliverEggParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.arriveTime, "arriveTime");
  }},
  {"strategy params tinker", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdTinkerParams_s*>(data);
    Flags(c, r.header);
    for (uint32_t i = 0; i < 3; ++i) {
      c.I32(0x40 + i * 140 + 0, r.outcomes[i].improve, "outcomes.improve");
      c.I32(0x40 + i * 140 + 4, r.outcomes[i].breakIt, "outcomes.breakIt");
      c.I32(0x40 + i * 140 + 8, r.outcomes[i].destroy, "outcomes.destroy");
      c.T(0x40 + i * 140 + 12, 128, r.outcomes[i].effectAid, "outcomes.effectAid");
    }
  }},
  {"strategy params trampled", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdMoveParams_s*>(data);
    Flags(c, r.header);
    c.U8(0x40, r.avoidStep, "avoidStep");
  }},
  {"strategy params trappedattract", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdTrappedAttractParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.warningInterval, "warningInterval");
    c.I32(0x44, r.maxWarnings, "maxWarnings");
  }},
  {"strategy params trappedbygate", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdTrappedByGateParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.alertTime, "alertTime");
    c.I32(0x44, r.alerts, "alerts");
  }},
  {"strategy params turnanimalintocoins", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::entityStrategyPinataAnimalIdTurnAnimalIntoCoinsParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.coinsWait, "coinsWait");
  }},
  {"strategy params visit", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::VisitParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.waitLeast, "waitLeast");
    c.F32(0x44, r.waitMost, "waitMost");
    c.F32(0x48, r.sweetRadius, "sweetRadius");
    c.F32(0x4C, r.scaredDistance, "scaredDistance");
    c.F32(0x50, r.scaredSpread, "scaredSpread");
    c.F32(0x54, r.boldDistance, "boldDistance");
    c.F32(0x58, r.boldSpread, "boldSpread");
    c.U8(0x5C, r.bravery, "bravery");
    for (uint32_t i = 0; i < 60; ++i) c.I32(0x60 + i * 4, (&r.visitChances[0][0])[i], "visitChances");
    for (uint32_t i = 0; i < 10; ++i) c.I32(0x150 + i * 4, r.quickVisitChances[i], "quickVisitChances");
    c.F32(0x178, r.visitTimeLimit, "visitTimeLimit");
  }},
  {"strategy params wander", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::WanderParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.walkSpeedMin, "walkSpeedMin");
    c.F32(0x44, r.walkSpeedMax, "walkSpeedMax");
    c.F32(0x48, r.runSpeedMin, "runSpeedMin");
    c.F32(0x4C, r.runSpeedMax, "runSpeedMax");
    c.F32(0x50, r.fixedSpeed, "fixedSpeed");
  }},
  {"strategy params water", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::WaterParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.wanderNear, "wanderNear");
    c.F32(0x44, r.wanderFar, "wanderFar");
    c.I32(0x48, r.rounds, "rounds");
  }},
  {"strategy params weed", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::WeedParams_s*>(data);
    Flags(c, r.header);
    c.F32(0x40, r.mistakeChance, "mistakeChance");
    c.F32(0x44, r.rowStepZ, "rowStepZ");
    c.F32(0x48, r.rowStepX, "rowStepX");
    c.I32(0x4C, r.maxWeeds, "maxWeeds");
  }},
  {"strategy params wretched", [](Check& c, const void* data) {
    const auto& r = *static_cast<const entity::WretchedParams_s*>(data);
    Flags(c, r.header);
    c.U32(0x40, r.leaveChance, "leaveChance");
    c.U32(0x44, r.wretchedTimeAdded, "wretchedTimeAdded");
    c.F32(0x48, r.sulkHours, "sulkHours");
    c.F32(0x4C, r.sulkWaitLeast, "sulkWaitLeast");
    c.F32(0x50, r.sulkWaitMost, "sulkWaitMost");
    c.F32(0x54, r.blockTime, "blockTime");
  }},
};

}  // namespace

std::span<const KindCheck> ChecksStrategy() {
  return kChecks;
}

}  // namespace detip::tests::misc
