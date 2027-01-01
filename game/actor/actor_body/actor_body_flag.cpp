// actor_body_flag, native: body flag ids by name, and the save of a body's flags.

#include "game/actor/actor_body/actor_body_support.h"
#include "game/ds/ds_serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The flag names (0x82BF6FD0): actorBodyFlagId_Null, then actorBodyFlagId_e 1 .. 69 sorted by name, which the search
// runs over (from 0x82BF6FD4).
constexpr const char* kFlagNames[kBodyFlagBits] = {
    "actorBodyFlagId_Null",
    "actorBodyFlagId_ActorDeflectionContact",
    "actorBodyFlagId_AnimTrigger",
    "actorBodyFlagId_AnimTriggerHitVolume",
    "actorBodyFlagId_AttackFinished",
    "actorBodyFlagId_ClimbIntent",
    "actorBodyFlagId_DebugMode",
    "actorBodyFlagId_DisableAlertTurning",
    "actorBodyFlagId_DisableDamage",
    "actorBodyFlagId_DisableDefensiveReactions",
    "actorBodyFlagId_DisableShields",
    "actorBodyFlagId_DroneAppear",
    "actorBodyFlagId_ForceFrostyBreath",
    "actorBodyFlagId_HitResolverAcuteV",
    "actorBodyFlagId_HitResolverDisableDeflectionReactions",
    "actorBodyFlagId_HitResolverFailed",
    "actorBodyFlagId_IntoStand",
    "actorBodyFlagId_IsAtWaterTop",
    "actorBodyFlagId_IsBeingHit",
    "actorBodyFlagId_IsCarrying",
    "actorBodyFlagId_IsCheering",
    "actorBodyFlagId_IsContactingWall",
    "actorBodyFlagId_IsCringing",
    "actorBodyFlagId_IsCrouching",
    "actorBodyFlagId_IsDizzy",
    "actorBodyFlagId_IsDropping",
    "actorBodyFlagId_IsDying",
    "actorBodyFlagId_IsFalling",
    "actorBodyFlagId_IsFightable",
    "actorBodyFlagId_IsFlying",
    "actorBodyFlagId_IsFrightened",
    "actorBodyFlagId_IsGettingUp",
    "actorBodyFlagId_IsGrabbingLedge",
    "actorBodyFlagId_IsHoldingWeapon",
    "actorBodyFlagId_IsInKnockDown",
    "actorBodyFlagId_IsJumping",
    "actorBodyFlagId_IsLookingAtSomething",
    "actorBodyFlagId_IsLyingOnTheFloor",
    "actorBodyFlagId_IsMounted",
    "actorBodyFlagId_IsOnClimbPole",
    "actorBodyFlagId_IsOnPiggyBack",
    "actorBodyFlagId_IsOnTheFloor",
    "actorBodyFlagId_IsOnTheFloorStuck",
    "actorBodyFlagId_IsPickingUp",
    "actorBodyFlagId_IsPushing",
    "actorBodyFlagId_IsReactingToShovelHit",
    "actorBodyFlagId_IsScared",
    "actorBodyFlagId_IsScaring",
    "actorBodyFlagId_IsShooting",
    "actorBodyFlagId_IsSliding",
    "actorBodyFlagId_IsStanding",
    "actorBodyFlagId_IsStandingNervously",
    "actorBodyFlagId_IsStunned",
    "actorBodyFlagId_IsSwimming",
    "actorBodyFlagId_IsSwimmingSurface",
    "actorBodyFlagId_IsThrowing",
    "actorBodyFlagId_IsTurned",
    "actorBodyFlagId_IsTurning",
    "actorBodyFlagId_IsWaking",
    "actorBodyFlagId_IsWalking",
    "actorBodyFlagId_IsWaterBased",
    "actorBodyFlagId_LockTargetCylinder",
    "actorBodyFlagId_NoAttackUntilLanded",
    "actorBodyFlagId_NoInvulnerableDamage",
    "actorBodyFlagId_SquashWanted",
    "actorBodyFlagId_SupressAlert",
    "actorBodyFlagId_SupressAlertInOthers",
    "actorBodyFlagId_SupressAttackBoost",
    "actorBodyFlagId_SupressAttackReactions",
    "actorBodyFlagId_SupressScaledVelocity",
};

constexpr int32_t kLastFlagName = 68;  // the search's last index, from kFlagNames + 1

}  // namespace

// actorBodyFlagGetFlagIdFromName(name): the flag's id (its index in the sorted names, plus one); 0 for an empty or
// unknown name.
uint32_t actorBodyFlagGetFlagIdFromName(const char* name) {
  if (name[0] == 0) {
    return 0;
  }
  const int32_t index = FindSortedName(kFlagNames + 1, kLastFlagName, name, gl::glStringCompare);
  return index == -1 ? 0 : static_cast<uint32_t>(index + 1);
}
DETIP_NATIVE(sub_821A1678, actorBodyFlagGetFlagIdFromName);

// actorBodyFlagGetName(id): the flag's name, as goals that wait on a flag take it. The guest reads the table in place.
const char* actorBodyFlagGetName(uint32_t id) {
  return id < kBodyFlagBits ? kFlagNames[id] : kFlagNames[0];
}

// actorBodyFlag_Serialise(stream, flag): a body's flags (24 bytes on the guest): its bit array, passed by the address
// of a local that holds it.
int32_t actorBodyFlag_Serialise(serialise::serialiseStream_s* stream, actorBodyFlag_s* flag) {
  SetSize<actorBodyFlag_s>(stream);
  Ptr<ds::dsBitArray_s> local = &flag->bitArray;
  ds::dsBitArraySerialise(stream, &local, "bitArray");
  return 1;
}
DETIP_NATIVE(sub_821A1708, actorBodyFlag_Serialise);

}  // namespace detip::native::actor
