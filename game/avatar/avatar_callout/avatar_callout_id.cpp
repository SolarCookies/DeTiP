// avatar_callout_id, native: callouts by id: an id from its name, and every record of an avatar's callout with an id
// carried out.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/avatar/avatar_pending.h"

namespace detip::native::avatar {

using namespace callout;

namespace {

// The callout id names, sorted (the table at off_82BF5868, its first name at +4).
constexpr int32_t kIdCount = 171;
constexpr const char* kIdNames[kIdCount] = {
    "avatarCalloutId_Accept", "avatarCalloutId_ActorBaddieHitPlayer", "avatarCalloutId_ActorBaddieHitPlayerFinish",
    "avatarCalloutId_ActorHitNoDamage", "avatarCalloutId_ActorHitNoDamageFinish",
    "avatarCalloutId_ActorPlayerHitBaddie", "avatarCalloutId_ActorPlayerHitBaddieFinish",
    "avatarCalloutId_ActorReaperHit", "avatarCalloutId_Appear", "avatarCalloutId_Blast",
    "avatarCalloutId_BlastPowerup", "avatarCalloutId_Bounce", "avatarCalloutId_Break", "avatarCalloutId_Bump",
    "avatarCalloutId_BurstOut", "avatarCalloutId_BurstOutScared", "avatarCalloutId_CrashLand",
    "avatarCalloutId_Decline", "avatarCalloutId_DroneAppear", "avatarCalloutId_DroneDisappear",
    "avatarCalloutId_Explode", "avatarCalloutId_ExplodeAlt", "avatarCalloutId_ExplodeBegin",
    "avatarCalloutId_Extinguished", "avatarCalloutId_Fall", "avatarCalloutId_FeedBack_BOB",
    "avatarCalloutId_FeedBack_Bitten", "avatarCalloutId_FeedBack_Faint", "avatarCalloutId_FeedBack_FaintFloor",
    "avatarCalloutId_FeedBack_FallCrashLand", "avatarCalloutId_FeedBack_Grabbed",
    "avatarCalloutId_FeedBack_GunFired", "avatarCalloutId_FeedBack_HeartBeat",
    "avatarCalloutId_FeedBack_HeartBeatLight", "avatarCalloutId_FeedBack_HiddenGhouly",
    "avatarCalloutId_FeedBack_JumpedOn", "avatarCalloutId_FeedBack_KnockBack", "avatarCalloutId_FeedBack_KnockDown",
    "avatarCalloutId_FeedBack_Pickup", "avatarCalloutId_FeedBack_PowerupBad", "avatarCalloutId_FeedBack_PowerupGood",
    "avatarCalloutId_FeedBack_Scare", "avatarCalloutId_FeedBack_Shocked", "avatarCalloutId_FireGun",
    "avatarCalloutId_FurnaceDeath", "avatarCalloutId_Grabbed", "avatarCalloutId_HitByBody",
    "avatarCalloutId_HitByCoffin", "avatarCalloutId_HitByKick", "avatarCalloutId_HitByKickFinish",
    "avatarCalloutId_HitByPunch", "avatarCalloutId_HitByPunchFinish", "avatarCalloutId_HitImpact",
    "avatarCalloutId_HitStream", "avatarCalloutId_HitWall", "avatarCalloutId_InvisibilityBegin",
    "avatarCalloutId_InvisibilityEnd", "avatarCalloutId_JumpAir", "avatarCalloutId_JumpSpring",
    "avatarCalloutId_JumpTrail", "avatarCalloutId_KnockDown", "avatarCalloutId_KnockDownAlternate",
    "avatarCalloutId_KnockDownImpact", "avatarCalloutId_KnockDownImpactWall", "avatarCalloutId_Laugh",
    "avatarCalloutId_LimbLoss", "avatarCalloutId_PermanentEffect", "avatarCalloutId_Pickup",
    "avatarCalloutId_Pinata_AcidBreathTransmute", "avatarCalloutId_Pinata_AppleThud",
    "avatarCalloutId_Pinata_BabyBorn", "avatarCalloutId_Pinata_BuilderDrill",
    "avatarCalloutId_Pinata_BuilderGrinder", "avatarCalloutId_Pinata_BuilderHammer",
    "avatarCalloutId_Pinata_BuilderSander", "avatarCalloutId_Pinata_BuilderSaw",
    "avatarCalloutId_Pinata_CaptureInPhoto", "avatarCalloutId_Pinata_Cocoon", "avatarCalloutId_Pinata_CocoonBuild",
    "avatarCalloutId_Pinata_CocoonExplode", "avatarCalloutId_Pinata_CreatureAppear",
    "avatarCalloutId_Pinata_DustMagicMax", "avatarCalloutId_Pinata_Error", "avatarCalloutId_Pinata_Expell",
    "avatarCalloutId_Pinata_FightFanfare", "avatarCalloutId_Pinata_FightFinalBlow",
    "avatarCalloutId_Pinata_FightHitLarge", "avatarCalloutId_Pinata_FightHitMedium",
    "avatarCalloutId_Pinata_FightHitSmall", "avatarCalloutId_Pinata_GateLatch",
    "avatarCalloutId_Pinata_GateSwingClose", "avatarCalloutId_Pinata_GateSwingOpen",
    "avatarCalloutId_Pinata_GolfTrailAmber", "avatarCalloutId_Pinata_GolfTrailBlue",
    "avatarCalloutId_Pinata_GolfTrailGreen", "avatarCalloutId_Pinata_GolfTrailRed",
    "avatarCalloutId_Pinata_HappyMeterDown", "avatarCalloutId_Pinata_HappyMeterUp",
    "avatarCalloutId_Pinata_HitByRhino", "avatarCalloutId_Pinata_HumanRocket", "avatarCalloutId_Pinata_LoseFur",
    "avatarCalloutId_Pinata_LoveHearts", "avatarCalloutId_Pinata_MilkBottleSmash",
    "avatarCalloutId_Pinata_ObstructionBreak", "avatarCalloutId_Pinata_OpenTool",
    "avatarCalloutId_Pinata_PlantPetals", "avatarCalloutId_Pinata_PlayerGuide",
    "avatarCalloutId_Pinata_Race_Boost_HaveIt", "avatarCalloutId_Pinata_Race_Boost_Ready",
    "avatarCalloutId_Pinata_Race_Crash", "avatarCalloutId_Pinata_Race_Fly_Into",
    "avatarCalloutId_Pinata_Race_Fly_Outof", "avatarCalloutId_Pinata_Race_Footstep_Grass",
    "avatarCalloutId_Pinata_Race_Footstep_Sand", "avatarCalloutId_Pinata_Race_Footstep_Snow",
    "avatarCalloutId_Pinata_Race_Footstep_Soil", "avatarCalloutId_Pinata_Race_Footstep_Water",
    "avatarCalloutId_Pinata_Race_Hustle_Into", "avatarCalloutId_Pinata_Race_Hustle_Lose",
    "avatarCalloutId_Pinata_Race_Hustle_Win", "avatarCalloutId_Pinata_Race_RearEnded",
    "avatarCalloutId_Pinata_Race_WaterSplash_Into", "avatarCalloutId_Pinata_Race_WaterSplash_Outof",
    "avatarCalloutId_Pinata_Race_Weapon_Fire", "avatarCalloutId_Pinata_Race_Weapon_HitPlayer",
    "avatarCalloutId_Pinata_Race_Weapon_Pickup", "avatarCalloutId_Pinata_Rot", "avatarCalloutId_Pinata_ScareAnimal",
    "avatarCalloutId_Pinata_ScoreGolfHole", "avatarCalloutId_Pinata_Soil", "avatarCalloutId_Pinata_SpadeImpact",
    "avatarCalloutId_Pinata_SpadeImpact_NoEffect", "avatarCalloutId_Pinata_SpadeScytheGrass",
    "avatarCalloutId_Pinata_SpadeScytheGrassDry", "avatarCalloutId_Pinata_SpadeTap",
    "avatarCalloutId_Pinata_SpadeTap_NoEffect", "avatarCalloutId_Pinata_SpadeWhackFloor",
    "avatarCalloutId_Pinata_SpadeWhackFloor_NoEffect", "avatarCalloutId_Pinata_SquashSpring",
    "avatarCalloutId_Pinata_SquashThud", "avatarCalloutId_Pinata_StoneMove", "avatarCalloutId_Pinata_Tears",
    "avatarCalloutId_Pinata_TrainCrash", "avatarCalloutId_Pinata_TreeGrowth",
    "avatarCalloutId_Pinata_TrickPostPlayLearnWindow", "avatarCalloutId_Pinata_TrickPrePlayLearnWindow",
    "avatarCalloutId_Pinata_WaterPour", "avatarCalloutId_Pinata_WeedMatureGas",
    "avatarCalloutId_Pinata_WeedPoisonPlants", "avatarCalloutId_Pinata_WoodSmash", "avatarCalloutId_Powerup",
    "avatarCalloutId_ProjectileTrail", "avatarCalloutId_Repair", "avatarCalloutId_Reset", "avatarCalloutId_Slam",
    "avatarCalloutId_Slide", "avatarCalloutId_SpawnTrail", "avatarCalloutId_SwimKickLeft",
    "avatarCalloutId_SwimKickRight", "avatarCalloutId_TakeOffTrail", "avatarCalloutId_Throw",
    "avatarCalloutId_Vehicle_BlockAttach", "avatarCalloutId_Vehicle_FireGun", "avatarCalloutId_Vehicle_JetThrust",
    "avatarCalloutId_Vehicle_SkidBig", "avatarCalloutId_Vehicle_SkidSmall", "avatarCalloutId_VocalAttack",
    "avatarCalloutId_WaterBubbles", "avatarCalloutId_WaterSplash", "avatarCalloutId_WeaponHitConnected",
    "avatarCalloutId_WeaponSwing",
};
constexpr int32_t kIdLast = kIdCount - 1;

}  // namespace

// avatarCalloutIdGetId(name): the id of a callout name (1 and up, by a binary search of the sorted names), 0 for an
// empty or unknown name.
int32_t avatarCalloutIdGetId(const char* name) {
  const char* end = name;
  while (*end != 0) {
    ++end;
  }
  if (end - name == 0 || *name == 0) {
    return 0;
  }
  int32_t low = 0;
  int32_t high = kIdLast;
  do {
    const int32_t middle = (low + high) >> 1;
    const int32_t order = gl::glStringCompare(kIdNames[middle], name);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return middle == -1 ? 0 : middle + 1;
    }
  } while (low <= high);
  return 0;
}
DETIP_NATIVE(sub_821DFE90, avatarCalloutIdGetId);

// avatarCalloutExec(callout, id, exec, runTime, inst, other): every record of the callout with id carried out by exec
// (avatarCalloutExecOnce without one), walking the records and, at each block's Null record, on into the linked asset's
// while no record of the id was found or the last one found chains to its parent. 1 when one was carried out. Nothing
// happens for an avatar outside a scene.
int32_t avatarCalloutExec(avatarCallout_s* callout, int32_t id, avatarCalloutExecFunc exec, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other) {
  if (callout == nullptr || inst->scene == nullptr) {
    return 0;
  }
  const db::dbCallout_CommonAndSize_s* record = callout->head;
  const avatarCalloutExecFunc executor = exec != nullptr ? exec : avatarCalloutExecOnce;
  int32_t found = 0;
  int32_t chain = 0;
  while (record != nullptr) {
    if (avatarCalloutIdGetId(record->avCalloutId) == id) {
      executor(record, runTime, inst, other);
      found = 1;
      if (record->chainToParent != 0) {
        chain = 1;
      }
    }
    if (record->calloutDb != db::kCalloutNull) {
      record = db::dbCalloutNextInBlock(record);
      continue;
    }
    if (found != 0 && chain == 0) {
      break;
    }
    const db::dbCallout_s* const link = db::dbCalloutRecord(record)->calloutLink;
    record = link != nullptr ? &link->common : nullptr;
    chain = 0;
  }
  return found;
}
DETIP_NATIVE(sub_821DFF48, avatarCalloutExec);

}  // namespace detip::native::avatar
