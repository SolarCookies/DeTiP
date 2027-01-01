// support_pinata_actor_state, native: what the pinata states share: the state transitions by name and the state each one
// leads to from standing, the buttons a stand transition offers, the stand, tiptoe and turn checks on the stick, and the
// serialisers of the state parameter structures.

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <string>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/entity/entity_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kTurnSpeedBase = std::bit_cast<float>(0x3DCCCCCDu);   // 0x8215C720, 0.1
constexpr float kTurnSpeedScale = std::bit_cast<float>(0x3F8D1EB7u);  // 0x821616D0, about 1.1025 (1.05 squared)

// The state transitions by name (supportPinataActorStateTransition_e, 127 names of 128 bytes from 0x820D6048), each
// "supportPinataActorStateTransition_" and the name below.
constexpr const char* kTransitionPrefix = "supportPinataActorStateTransition_";
constexpr std::array<const char*, 127> kTransitionNames = {
    "None", "BagWalkEmpty", "Beg", "BendDown", "Call", "Cheer", "Clap", "ClawDoor", "ClickFingers", "CloseGate", "Cocoon", "CoinGrab", "CollectSweets", "Concentrate", "Confused", "CoughUp",
    "CoughUpSoil", "Cry", "Dance", "DestroyKick", "DestroyPunch", "Dig", "Disappoint", "Dizzied", "Drink", "DryUpTarget", "EarAche", "Eat", "Explode", "Fidget", "Fight", "Flirt",
    "Fly", "FlyQuick", "GiveDrugs", "GiveProp", "Groom", "Harvest", "HarvestMiss", "HeadButt", "Hiding", "HidingOutOf", "Hit", "Hidden", "Howl", "HumanRocket", "Investigate", "JumpInHat",
    "Impact", "KillAnimal", "KnockAndHide", "KnockBack", "KnockOnDoor", "Laugh", "Listen", "MakeCoins", "Mow", "MowInto", "MowOut", "MowStand", "MowTurn", "OpenGate", "Paralysed", "Path",
    "PathQuick", "Patrol", "Perch", "PerchQuick", "PerformTrick", "PickUp", "PickUpNothing", "PlantSeed", "Point", "PointAndLaugh", "PointToAlert", "PopState", "PretendAttack", "PretendDie", "ProduceReady", "Puzzled",
    "RemoveSurface", "Rest", "RiseFromGround", "Roar", "RotTarget", "Scare", "Scared", "ShakeFist", "ShakeHead", "Shrug", "Sick", "SideStepLeft", "SideStepRight", "Sleep", "SneakToTarget", "SpecialOnTarget",
    "Squash", "Stamp", "Stand", "StandQuick", "Strafe", "Study", "Stunned", "TakeProp", "Talk", "TalkToRuffians", "Taunt", "TestAnim", "Throw", "TimeBomb", "Tinker", "Tiptoe",
    "TouchPlant", "Turn", "Vandalise", "Victory", "WagFinger", "Walk", "WalkBackwards", "Water", "Wave", "WeedMistake", "WeedOk", "Whisper", "Max", "Achieved", "Failed",
};

// The stand transitions (1 to 123) the two tables below cover.
constexpr uint32_t kStandTransitionCount = 123;

// The buttons each stand transition offers (the message's value), by transition id less 1. The zero entries are
// handled apart.
constexpr std::array<uint16_t, kStandTransitionCount> kStandTransitionButtons = {
    0x2108, 0x8304, 0x6004, 0x1302, 0x1009, 0xA001, 0x8009, 0xA008, 0x4201, 0x8100, 0x0108, 0x1104,
    0x8108, 0x2302, 0x1201, 0x7108, 0x8200, 0x1301, 0x0104, 0x0101, 0x9108, 0x2009, 0x4005, 0x2005,
    0x310C, 0x4200, 0x1005, 0xC008, 0x9004, 0x400A, 0x100A, 0x0000, 0x0000, 0x9008, 0x2200, 0x6002,
    0x8204, 0x8201, 0x9109, 0x4300, 0x8300, 0x9001, 0x1204, 0x1304, 0x510C, 0xA002, 0x2301, 0x2006,
    0x2104, 0x2300, 0xF108, 0x4108, 0xC001, 0x2102, 0x910C, 0x1202, 0x4104, 0x8104, 0x2202, 0x4202,
    0x2201, 0x3108, 0x0000, 0x0000, 0x4102, 0x0000, 0x0000, 0x3109, 0xA004, 0xC004, 0x8202, 0x4304,
    0x1101, 0x1200, 0x0000, 0x5109, 0x510A, 0x4100, 0x6008, 0xB108, 0x8005, 0x4301, 0x5108, 0x310A,
    0x1300, 0x4009, 0x2208, 0x3004, 0x2308, 0x800A, 0x3002, 0x5002, 0x1006, 0x8308, 0x1308, 0x5001,
    0x4302, 0x0000, 0x0000, 0x5008, 0x5004, 0x2101, 0x4208, 0x1102, 0x8101, 0x200A, 0x3008, 0x6001,
    0x0102, 0x8301, 0x1100, 0x4101, 0x4000, 0x4308, 0x910A, 0x1208, 0x0000, 0x9002, 0x1108, 0x8102,
    0x2204, 0x4204, 0x2304,
};

// The state each stand transition leads to, by transition id less 1 (0: none). The path and flag entries (62, 63, 97,
// 98 and 116) are handled apart.
constexpr std::array<uint8_t, kStandTransitionCount> kStandTransitionStates = {
    18, 19, 20, 21, 22, 23, 24, 25, 27, 28, 29, 30,
    31, 32, 33, 140, 34, 36, 37, 38, 141, 39, 40, 41,
    142, 42, 43, 44, 45, 46, 47, 51, 52, 54, 55, 56,
    57, 58, 143, 60, 61, 62, 59, 63, 144, 65, 66, 64,
    67, 68, 69, 70, 71, 72, 145, 73, 74, 75, 76, 77,
    78, 146, 0, 0, 79, 0, 0, 147, 82, 83, 84, 85,
    86, 87, 0, 148, 149, 88, 89, 150, 90, 91, 151, 152,
    92, 93, 94, 95, 96, 97, 98, 99, 100, 102, 103, 104,
    105, 0, 0, 107, 108, 109, 111, 112, 113, 114, 115, 116,
    153, 117, 118, 119, 120, 121, 154, 122, 0, 124, 126, 127,
    128, 129, 130,
};

// The message ids the handler answers with.
constexpr uint32_t kMsgNotAvailable = 125;
constexpr uint32_t kMsgNoButtons = 126;
constexpr uint32_t kMsgHostOnly = 127;

constexpr uint32_t kButtonsPathOnly = 0x1000;  // the buttons of transitions 32 and 33 on an actor allowed paths
constexpr uint32_t kButtonsTiptoe = 0x1100;
constexpr uint32_t kButtonsTurn = 0x4000;
constexpr uint32_t kJuiceFlagsPaths = 2;      // the juice's runtime flags: the pinata may take the path transitions

// The states transitions 98 and 99, and 117, lead to under water and on land.
constexpr uint32_t kStateSwimStand = 48;
constexpr uint32_t kStateStand = 106;
constexpr uint32_t kStateSwimTurn = 110;
constexpr uint32_t kStateTurn = 123;

// A state's actor (its body's actor).
avatar::avatarInst_s* StateActor(const actor::actorStateInst_s* state) {
  return state->body->actor;
}

float SlowestSpeed(const actor::actorStateInst_s* state) {
  return entity::entityBodyPinataGetSlowestSpeed(PinataBody(static_cast<actor::actorBodyInst_s*>(state->body)));
}

// The body's speed scale the stick checks use: its actor's scale times the slowest speed.
float CheckSpeed(const actor::actorStateInst_s* state, float slowest) {
  return AvatarScale(StateActor(state)) * slowest;
}

}  // namespace

// supportPinataActorStateGetTransitionFromDb(name): the id of the state transition called name, 0 when there is none.
uint32_t supportPinataActorStateGetTransitionFromDb(const char* name) {
  const size_t prefixLength = std::strlen(kTransitionPrefix);
  for (uint32_t id = 0; id < kTransitionNames.size(); ++id) {
    if (std::strncmp(name, kTransitionPrefix, prefixLength) == 0 && gl::glStringCompare(name + prefixLength, kTransitionNames[id]) == 0) {
      return id;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82553BF0, supportPinataActorStateGetTransitionFromDb);

// supportPinataActorStateTransitionGetName(transition): the full name of a state transition
// ("supportPinataActorStateTransition_" and its name), which the goals that ask for a transition carry. The original
// indexes the 128 byte names at 0x820D6048 inline. Native only.
const char* supportPinataActorStateTransitionGetName(uint32_t transition) {
  static const std::array<std::string, kTransitionNames.size()> names = [] {
    std::array<std::string, kTransitionNames.size()> full;
    for (size_t id = 0; id < full.size(); ++id) {
      full[id] = std::string(kTransitionPrefix) + kTransitionNames[id];
    }
    return full;
  }();
  return transition < names.size() ? names[transition].c_str() : "";
}

// supportPinataActorStateGetWorkspace(body, input, workspace): the stick workspace of the input's current frame: its
// buttons, the squared lengths of its two sticks, the squared speed of the body's actor across the ground and whether
// the body is under water. Returns the body's under water word, which the original leaves in r3.
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* input, supportPinataActorStateWorkspace_s* workspace) {
  const avatar::avatarInst_s* actor = body->actor;
  const float* sticks = pad::padInfoGetCurrentFrameSticks(input);
  const float speedX = actor->velocity.x;
  const float mainX = sticks[0];
  const float mainY = sticks[1];
  const float secondX = sticks[2];
  const float secondY = sticks[3];
  workspace->speedSqr = speedX * speedX + actor->velocity.z * actor->velocity.z;
  workspace->buttons = pad::padInfoGetCurrentFrameButtonsDown(input);
  workspace->mainStickSqr = mainX * mainX + mainY * mainY;
  workspace->secondStickSqr = secondX * secondX + secondY * secondY;
  const uint32_t underWater = body->_hit.water.isUnderWater;
  workspace->controlled = underWater != 0 ? 1u : 0u;
  return underWater;
}
DETIP_NATIVE(sub_82553C60, supportPinataActorStateGetWorkspace);

// supportPinataActorStateProcessStandStateTransitionMsg(state, msg): the buttons the stand transition the message names
// offers, put in its value. Transitions 32 and 33 need the actor's path flag (else no buttons, 126); 63, 64, 66 and 67
// ask the path; 75, 98, 99 and 117 are not available (125); an unknown id becomes 127 on the host. Returns the path's
// answer or the host test; 1 where the original leaves the state (never null) in r3.
uint32_t supportPinataActorStateProcessStandStateTransitionMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg) {
  auto* transition = reinterpret_cast<entity::entityMsgStateTransition_s*>(msg);
  const uint32_t index = transition->transition - 1u;
  if (index >= kStandTransitionCount) {
    const uint32_t hosting = live::liveSessionInstIsHosting(live::kSessionKeyCurrent);
    if (hosting != 0) {
      transition->transition = kMsgHostOnly;
    }
    return hosting;
  }
  switch (index) {
    case 31:
    case 32:
      if ((Juice(StateActor(state))->runtime.hasFlagsTo & kJuiceFlagsPaths) != 0) {
        transition->value = static_cast<int32_t>(kButtonsPathOnly);
      } else {
        transition->value = 0;
        transition->transition = kMsgNoButtons;
      }
      return 1;
    case 62:
    case 63:
    case 65:
    case 66:
      return supportPinataActorStatePathProcessGetButtonsMsg(state, msg, 0);
    case 74:
    case 97:
    case 98:
    case 116:
      transition->value = 0;
      transition->transition = kMsgNotAvailable;
      return 1;
    default:
      transition->value = kStandTransitionButtons[index];
      return 1;
  }
}
DETIP_NATIVE(sub_82553D10, supportPinataActorStateProcessStandStateTransitionMsg);

// supportPinataActorStateStandGetStateFromTransition(state, transition): the state a stand transition leads to (0 for
// none). The path transitions (63, 64) take the path's state, else 106; transitions 98 and 99 lead to 48 or 106, 117 to
// 110 or 123, by whether the body is under water.
uint32_t supportPinataActorStateStandGetStateFromTransition(actor::actorStateInst_s* state, uint32_t transition) {
  actor::actorBodyInst_s* body = state->body;
  const uint32_t index = transition - 1u;
  if (index >= kStandTransitionCount) {
    return 0;
  }
  switch (index) {
    case 62:
    case 63: {
      const uint32_t id = supportPinataActorStatePathGetStateId(body, transition);
      return id != 0 ? id : kStateStand;
    }
    case 97:
    case 98:
      return body->_hit.water.isUnderWater != 0 ? kStateSwimStand : kStateStand;
    case 116:
      return body->_hit.water.isUnderWater != 0 ? kStateSwimTurn : kStateTurn;
    default:
      return kStandTransitionStates[index];
  }
}
DETIP_NATIVE(sub_82554CE8, supportPinataActorStateStandGetStateFromTransition);

// supportPinataActorStateCheckForStand(state, workspace, stand): the stick matches a stand: the same buttons, the main
// stick within the stand's stick tolerance (squared) and the speed within its speed tolerance scaled by the body.
uint32_t supportPinataActorStateCheckForStand(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace, const supportPinataActorStateStand_s* stand) {
  const float slowest = SlowestSpeed(state);
  const uint32_t wanted = stand->buttonState;
  const float speed = CheckSpeed(state, slowest);
  if (workspace->buttons != wanted) {
    return 0;
  }
  const float stick = stand->stickTolerance;
  if (workspace->mainStickSqr > stick * stick) {
    return 0;
  }
  const float tolerance = stand->speedTolerance;
  return workspace->speedSqr > tolerance * tolerance * (speed * speed) ? 0u : 1u;
}
DETIP_NATIVE(sub_82555878, supportPinataActorStateCheckForStand);

// supportPinataActorStateCheckForTiptoe(state, workspace, tiptoe): the tiptoe buttons held and the speed under the
// tiptoe's tolerance scaled by the body.
uint32_t supportPinataActorStateCheckForTiptoe(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace, const supportPinataActorStateTiptoe_s* tiptoe) {
  const float slowest = SlowestSpeed(state);
  const float speed = CheckSpeed(state, slowest);
  if (workspace->buttons != kButtonsTiptoe) {
    return 0;
  }
  const float tolerance = tiptoe->speedTolerance;
  return workspace->speedSqr < tolerance * tolerance * (speed * speed) ? 1u : 0u;
}
DETIP_NATIVE(sub_82555908, supportPinataActorStateCheckForTiptoe);

// supportPinataActorStateCheckForTurn(state, workspace): the turn buttons held and the speed no more than the turn
// speed ((body scale * slowest + 0.1) squared, times about 1.1025).
uint32_t supportPinataActorStateCheckForTurn(actor::actorStateInst_s* state, const supportPinataActorStateWorkspace_s* workspace) {
  const float slowest = SlowestSpeed(state);
  const float speed = workspace->speedSqr;
  const float limit = AvatarScale(StateActor(state)) * slowest + kTurnSpeedBase;
  if (speed > limit * limit * kTurnSpeedScale) {
    return 0;
  }
  return workspace->buttons == kButtonsTurn ? 1u : 0u;
}
DETIP_NATIVE(sub_82555980, supportPinataActorStateCheckForTurn);

// supportPinataActorStateTransitionDb_Serialise(stream, transition): the transition's 64 byte name. Returns 1.
int32_t supportPinataActorStateTransitionDb_Serialise(serialise::serialiseStream_s* stream, char* transition) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateTransitionDb_s)));
  serialise::RWString(stream, transition, static_cast<uint32_t>(sizeof(supportPinataActorStateTransitionDb_s)), "transition");
  return 1;
}
DETIP_NATIVE(sub_82555A18, supportPinataActorStateTransitionDb_Serialise);

// supportPinataActorStateWalk_Serialise(stream, walk): the walk state's buttons and stick tolerance. Returns 1.
int32_t supportPinataActorStateWalk_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateWalk_s* walk) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateWalk_s)));
  serialise::RWInt(stream, &walk->buttonState, "buttonState");
  serialise::RWFloat(stream, &walk->stickTolerance, "stickTolerance");
  return 1;
}
DETIP_NATIVE(sub_82555A70, supportPinataActorStateWalk_Serialise);

// supportPinataActorStateStand_Serialise(stream, stand): the stand state's buttons, stick and speed tolerances. Returns
// 1.
int32_t supportPinataActorStateStand_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateStand_s* stand) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateStand_s)));
  serialise::RWInt(stream, &stand->buttonState, "buttonState");
  serialise::RWFloat(stream, &stand->stickTolerance, "stickTolerance");
  serialise::RWFloat(stream, &stand->speedTolerance, "speedTolerance");
  return 1;
}
DETIP_NATIVE(sub_82555B60, supportPinataActorStateStand_Serialise);

// supportPinataActorStateTiptoe_Serialise(stream, tiptoe): the tiptoe state's speed tolerance. Returns 1.
int32_t supportPinataActorStateTiptoe_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateTiptoe_s* tiptoe) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateTiptoe_s)));
  serialise::RWFloat(stream, &tiptoe->speedTolerance, "speedTolerance");
  return 1;
}
DETIP_NATIVE(sub_82555CA0, supportPinataActorStateTiptoe_Serialise);

// supportPinataActorStateLocation_Serialise(stream, location): the location id. Returns 1.
int32_t supportPinataActorStateLocation_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateLocation_s* location) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateLocation_s)));
  serialise::RWInt(stream, &location->location, "location");
  return 1;
}
DETIP_NATIVE(sub_82555D38, supportPinataActorStateLocation_Serialise);

// supportPinataActorStateSwim_Serialise(stream, swim): the swim state's stick tolerance. Returns 1.
int32_t supportPinataActorStateSwim_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateSwim_s* swim) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateSwim_s)));
  serialise::RWFloat(stream, &swim->stickTolerance, "stickTolerance");
  return 1;
}
DETIP_NATIVE(sub_82555DD0, supportPinataActorStateSwim_Serialise);

// supportPinataActorStateButtonTransition_Serialise(stream, transition): the buttons of a button transition. Returns 1.
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateButtonTransition_s* transition) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateButtonTransition_s)));
  serialise::RWInt(stream, &transition->buttonState, "buttonState");
  return 1;
}
DETIP_NATIVE(sub_82555E68, supportPinataActorStateButtonTransition_Serialise);

}  // namespace detip::native::support
