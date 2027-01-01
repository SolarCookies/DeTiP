// actor_body_state_id, native: body state ids by name.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The state names (0x82BF6D60): actorBodyStateId_Null, then actorBodyStateId_e 1 .. 155 sorted without case, which the
// search runs over (from 0x82BF6D64).
constexpr uint32_t kStateNameCount = 156;

constexpr const char* kStateNames[kStateNameCount] = {
    "actorBodyStateId_Null",
    "actorBodyStateId_BurstFromWall",
    "actorBodyStateId_CameraCrane",
    "actorBodyStateId_CameraCut",
    "actorBodyStateId_CameraMove",
    "actorBodyStateId_Cheer",
    "actorBodyStateId_Cringe",
    "actorBodyStateId_Dizzy",
    "actorBodyStateId_DroneAppearIn",
    "actorBodyStateId_DroneAppearOut",
    "actorBodyStateId_DroneCheer",
    "actorBodyStateId_DroneWait",
    "actorBodyStateId_FaintFromStanding",
    "actorBodyStateId_Fright",
    "actorBodyStateId_GetUp",
    "actorBodyStateId_Hit",
    "actorBodyStateId_KnockDown",
    "actorBodyStateId_Pinata_Anim2Stand",
    "actorBodyStateId_Pinata_BagWalkEmpty",
    "actorBodyStateId_Pinata_Beg",
    "actorBodyStateId_Pinata_BendDown",
    "actorBodyStateId_Pinata_Call",
    "actorBodyStateId_Pinata_Cheer",
    "actorBodyStateId_Pinata_Clap",
    "actorBodyStateId_Pinata_ClawDoor",
    "actorBodyStateId_Pinata_ClickFingers",
    "actorBodyStateId_Pinata_Climb",
    "actorBodyStateId_Pinata_CloseGate",
    "actorBodyStateId_Pinata_Cocoon",
    "actorBodyStateId_Pinata_CoinGrab",
    "actorBodyStateId_Pinata_CollectSweets",
    "actorBodyStateId_Pinata_Concentrate",
    "actorBodyStateId_Pinata_Confused",
    "actorBodyStateId_Pinata_CoughUp",
    "actorBodyStateId_Pinata_Cry",
    "actorBodyStateId_Pinata_Cutscene2Stand",
    "actorBodyStateId_Pinata_Dance",
    "actorBodyStateId_Pinata_DestroyKick",
    "actorBodyStateId_Pinata_DestroyPunch",
    "actorBodyStateId_Pinata_Disappoint",
    "actorBodyStateId_Pinata_Dizzied",
    "actorBodyStateId_Pinata_Drink",
    "actorBodyStateId_Pinata_EarAche",
    "actorBodyStateId_Pinata_Eat",
    "actorBodyStateId_Pinata_Explode",
    "actorBodyStateId_Pinata_Fidget",
    "actorBodyStateId_Pinata_Fight",
    "actorBodyStateId_Pinata_Flirt",
    "actorBodyStateId_Pinata_Float",
    "actorBodyStateId_Pinata_FloatTurn",
    "actorBodyStateId_Pinata_Fly",
    "actorBodyStateId_Pinata_FlyInto",
    "actorBodyStateId_Pinata_FlyIntoQuick",
    "actorBodyStateId_Pinata_FlyPath",
    "actorBodyStateId_Pinata_GiveDrugsOnGround",
    "actorBodyStateId_Pinata_GiveProp",
    "actorBodyStateId_Pinata_Groom",
    "actorBodyStateId_Pinata_Harvest",
    "actorBodyStateId_Pinata_HarvestMiss",
    "actorBodyStateId_Pinata_Hidden",
    "actorBodyStateId_Pinata_Hiding",
    "actorBodyStateId_Pinata_HidingOutOf",
    "actorBodyStateId_Pinata_Hit",
    "actorBodyStateId_Pinata_Howl",
    "actorBodyStateId_Pinata_Impact",
    "actorBodyStateId_Pinata_Investigate",
    "actorBodyStateId_Pinata_JumpInHat",
    "actorBodyStateId_Pinata_KillAnimal",
    "actorBodyStateId_Pinata_KnockAndHide",
    "actorBodyStateId_Pinata_KnockBack",
    "actorBodyStateId_Pinata_KnockOnDoor",
    "actorBodyStateId_Pinata_Laugh",
    "actorBodyStateId_Pinata_Listen",
    "actorBodyStateId_Pinata_Mow",
    "actorBodyStateId_Pinata_MowInto",
    "actorBodyStateId_Pinata_MowOut",
    "actorBodyStateId_Pinata_MowStand",
    "actorBodyStateId_Pinata_MowTurn",
    "actorBodyStateId_Pinata_OpenGate",
    "actorBodyStateId_Pinata_Patrol",
    "actorBodyStateId_Pinata_Perch",
    "actorBodyStateId_Pinata_PerchOnPath",
    "actorBodyStateId_Pinata_PickUp",
    "actorBodyStateId_Pinata_PickUpNothing",
    "actorBodyStateId_Pinata_PlantSeed",
    "actorBodyStateId_Pinata_Point",
    "actorBodyStateId_Pinata_PointAndLaugh",
    "actorBodyStateId_Pinata_PointToAlert",
    "actorBodyStateId_Pinata_ProduceReady",
    "actorBodyStateId_Pinata_Puzzled",
    "actorBodyStateId_Pinata_Rest",
    "actorBodyStateId_Pinata_RiseFromGround",
    "actorBodyStateId_Pinata_Scare",
    "actorBodyStateId_Pinata_Scared",
    "actorBodyStateId_Pinata_ShakeFist",
    "actorBodyStateId_Pinata_ShakeHead",
    "actorBodyStateId_Pinata_Shrug",
    "actorBodyStateId_Pinata_Sick",
    "actorBodyStateId_Pinata_SideStepLeft",
    "actorBodyStateId_Pinata_SideStepRight",
    "actorBodyStateId_Pinata_Sleep",
    "actorBodyStateId_Pinata_SleepPerch",
    "actorBodyStateId_Pinata_SneakToTarget",
    "actorBodyStateId_Pinata_SpecialOnTarget",
    "actorBodyStateId_Pinata_Squash",
    "actorBodyStateId_Pinata_Stamp",
    "actorBodyStateId_Pinata_Stand",
    "actorBodyStateId_Pinata_Strafe",
    "actorBodyStateId_Pinata_Study",
    "actorBodyStateId_Pinata_Stunned",
    "actorBodyStateId_Pinata_Swim",
    "actorBodyStateId_Pinata_TakeProp",
    "actorBodyStateId_Pinata_Talk",
    "actorBodyStateId_Pinata_TalkToRuffians",
    "actorBodyStateId_Pinata_Taunt",
    "actorBodyStateId_Pinata_TestAnim",
    "actorBodyStateId_Pinata_Throw",
    "actorBodyStateId_Pinata_Tinker",
    "actorBodyStateId_Pinata_Tiptoe",
    "actorBodyStateId_Pinata_TouchPlant",
    "actorBodyStateId_Pinata_Turn",
    "actorBodyStateId_Pinata_Vandalise",
    "actorBodyStateId_Pinata_WagFinger",
    "actorBodyStateId_Pinata_Walk",
    "actorBodyStateId_Pinata_WalkBackwards",
    "actorBodyStateId_Pinata_WalkPath",
    "actorBodyStateId_Pinata_Water",
    "actorBodyStateId_Pinata_Wave",
    "actorBodyStateId_Pinata_WeedMistake",
    "actorBodyStateId_Pinata_WeedOk",
    "actorBodyStateId_Pinata_Whisper",
    "actorBodyStateId_Scare",
    "actorBodyStateId_Shuffle",
    "actorBodyStateId_Stand",
    "actorBodyStateId_StandAlert",
    "actorBodyStateId_StandIdle",
    "actorBodyStateId_Stunned",
    "actorBodyStateId_Walk",
    "actorBodyStateId_WalkAlert",
    "actorBodyStateId_zzPinata_aaaV1MAX",
    "actorBodyStateId_zzPinata_CoughUpSoil",
    "actorBodyStateId_zzPinata_Dig",
    "actorBodyStateId_zzPinata_DryUpTarget",
    "actorBodyStateId_zzPinata_HeadButt",
    "actorBodyStateId_zzPinata_HumanRocket",
    "actorBodyStateId_zzPinata_MakeCoins",
    "actorBodyStateId_zzPinata_Paralysed",
    "actorBodyStateId_zzPinata_PerformTrick",
    "actorBodyStateId_zzPinata_PretendAttack",
    "actorBodyStateId_zzPinata_PretendDie",
    "actorBodyStateId_zzPinata_RemoveSurface",
    "actorBodyStateId_zzPinata_Roar",
    "actorBodyStateId_zzPinata_RotTarget",
    "actorBodyStateId_zzPinata_TimeBomb",
    "actorBodyStateId_zzPinata_Victory",
    "actorBodyStateId_zzPinata_zzzV2MAX",
};

constexpr int32_t kLastStateName = 154;  // the search's last index, from kStateNames + 1

}  // namespace

// actorBodyStateIdGetIdFromName(name): the state's id (its index in the sorted names, plus one), compared without
// case; 0 for an empty or unknown name.
uint32_t actorBodyStateIdGetIdFromName(const char* name) {
  if (name[0] == 0) {
    return 0;
  }
  const int32_t index = FindSortedName(kStateNames + 1, kLastStateName, name, gl::glStringCompareI);
  return index == -1 ? 0 : static_cast<uint32_t>(index + 1);
}
DETIP_NATIVE(sub_821A5048, actorBodyStateIdGetIdFromName);

// The name of a state id (native only, unmarked: the guest reads the table inline), actorBodyStateId_Null for 0. The
// original does not bound the id.
const char* actorBodyStateIdGetName(uint32_t id) {
  return kStateNames[id];
}

}  // namespace detip::native::actor
