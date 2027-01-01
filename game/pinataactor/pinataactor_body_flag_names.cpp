// pinataactor body flag names, native only (pinataactor_body_flag_names.h).

#include "game/pinataactor/pinataactor_body_flag_names.h"

#include <algorithm>
#include <array>
#include <iterator>

#include "game/pinataactor/pinataactor_body_types.h"

namespace detip::native::pinataactor {

namespace {

// By flag. An empty name is one of the original's guards (ThisBitAlways...), which no flag uses.
constexpr std::array<std::string_view, kPinataBodyFlagBytes> kNames = {
    "", "", "IsBurning", "IsInLove", "IsWinner", "IsPerched", "IsEnteringGarden", "IsLeavingGarden",
    "IsSick", "IsStuckOnExcludedSurface", "IsAtDeath", "IsAtHome", "IsClaimed", "IsResident", "IsScared", "IsScaredDirectly",
    "IsScaredInitially", "IsCheered", "IsFlying", "IsFollowingParent", "IsSleeping", "IsTargetted", "IsAirborne", "IsAngry",
    "IsCursorSelected", "IsWatered", "IsSickInitially", "HasVisited", "HasJustBeenResting", "IsWhacked", "IsFighting", "IsHovering",
    "", "", "IsWhackedInitially", "IsDizzy", "IsBeingDeflected", "IsInvitingAudience", "TimeLineShouldSleep", "TimeLineShouldEat",
    "TimeLineShouldMate", "TimeLineShouldDrink", "TimeLineShouldBuild", "HasSpadePhobia", "PassedResidencyCheck", "DislikesWateringCan", "LikesWateringCan", "IsDisappointed",
    "", "IsGoingToSleep", "IsTrappedExiting", "IsEating", "IsPathing", "IsReadyToGrowUp", "IsTrapped", "IsWaitingBeforeTryingToEscape",
    "IsClimbing", "PathBlocked", "StartTalking", "IsAtBranchEnd", "ChildIsLost", "IsChild", "IsSquashed", "IsMoving",
    "", "", "ParentIsMoving", "IsPathFlying", "IsOrphaned", "IsBeingThreatened", "IsTryingToGetIntoFight", "StopTalking",
    "HadGrowBoost", "IsChangingColour", "CanCauseBreakages", "HeardLoudNoise", "IsPerchShaken", "InCocoon", "BreakOpenCocoon", "IsAtSleepPoint",
    "IsWantedResident", "HasFightAudienceInvite", "IsPoisoned", "IsBeingHunted", "SleepLookedForHomes", "SleepDoneIMap", "IsReadyToEscape", "IsTalking",
    "IsEnteringHome", "HasEgg", "EggHatchedNearby", "HasLostFight", "SweetExplosion", "ForceExit", "IsTiptoeing", "IsTrappedByGate",
    "", "", "IsBeingKnockedBack", "InRegionGarden", "InRegionPerimeter", "InRegionForest", "HappyMeterWretched", "HappyMeterSad",
    "HappyMeterMiserable", "HappyMeterNormal", "HappyMeterCheerful", "HappyMeterHappy", "HappyMeterOverjoyed", "IsWantedTame", "IsConcentrating", "IsHitByFallingAvatar",
    "IsPlayerControlled", "IsNewHire", "ReformArrived", "PlayerFocus", "IsReforming", "IsLeavingEmployment", "MustRunToExit", "WasSentHomeEarly",
    "DontTurnIfDestinationIsClose", "IsWorkingOvertime", "IsHeartbroken", "IgnoreStings", "HasSeenRival", "IsRandy", "DontHideAtEndOfPath", "SleepingOnTheJob",
    "", "", "", "IsParalysed", "ImmobiliseWanted", "SweetNSourMeterSour", "SweetNSourMeterBecomingSour", "SweetNSourMeterSweet",
    "InSubGarden", "HasTriggeredTrap", "WaitForPlayLeaderWanted", "IsConfused", "HasNearbyInterest", "StartFromRun", "TurnIntoCoins", "HasEverBeenResident",
    "DisableWaterBuoyancy", "IsLeavingScared", "HasRandyProblem", "FightBlockingInteractions", "WasScaredDirectly", "IsLandNowRequested", "HasLeftHomeToday", "IsBeingSentHome",
};

}  // namespace

std::string_view BodyFlagName(uint32_t flag) {
  return flag < kNames.size() ? kNames[flag] : std::string_view();
}

uint32_t BodyFlagFind(std::string_view name) {
  const auto it = std::find(kNames.begin(), kNames.end(), name);
  return it != kNames.end() && !name.empty() ? static_cast<uint32_t>(std::distance(kNames.begin(), it)) : kNoBodyFlag;
}

}  // namespace detip::native::pinataactor
