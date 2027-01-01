// entity_strategy_pinata_animal_id_leavehome, native: the LeaveHome strategy: an animal comes out of its home (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_leavehome.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kMsgLeftHome = 288;

// The sub states of the home leaving (entityStrategyPinataAnimalHome_meSetSubState).
constexpr uint32_t kHomeStateLeave = 83;
constexpr int32_t kStateOutside = 56;
constexpr int32_t kStateWaiting = 85;

// The interrupts the LeaveHome handles (the two masks at 0x820E6E14) and the one that cuts it short.
constexpr interruptMask_s kLeaveHomeInterrupts = {{0x10040B8Bu, 0x20000000u}};
constexpr uint32_t kInterruptCutShort = 0x10000040u;
constexpr int32_t kStrategyLeaveHome = 1108;
constexpr int32_t kStrategyAfterInterrupt = 1083;
constexpr float kBlockSeconds = 2.0f;  // 0x820E6F80

constexpr float kLandSeconds = 60.0f;  // 0x821611C0
constexpr float kWaitLeast = 5.0f;     // 0x820E6E90
constexpr float kWaitMost = 10.0f;     // 0x8210A9F4

// The special characters that do their own thing once out (supportPinataTag_e, from 383).
constexpr int32_t kTagFirstSpecial = 383;
constexpr int32_t kStrategyResidentChoice = 1191;
constexpr int32_t kStrategyStorkLeave = 1217;

// objMsg_e 288: the home told an animal left it (+4 the animal, +8 and +12 as the original sets them).
struct MsgLeftHome_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;  // +0x04
  uint32_t unknown_08;               // +0x08 0
  uint32_t unknown_0C;               // +0x0C 1
};

}  // namespace

// meFinishedLeaving(strategy): an animal out of its home picks what is next. Tag 383 is made resident when it is
// rested (an animal or type 2 avatar whose body is not tired) or else tries strategy 1191; 385 tries 1217; 387 tries
// the strategy its garden's Seedos controller picks to get into the garden; 401 tells its building site it left;
// Dastardos (402) lets his controller decide when he is its actor. The others pick something to do once their goals
// are done.
static void meFinishedLeaving(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (actor->_pinata.tag - kTagFirstSpecial) {
    case 0:
      if (IsRested(actor)) {
        support::supportPinataMsg_Send_SetResident(actor, 1, 1);
        return;
      }
      TryToDo(strategy, kStrategyResidentChoice);
      return;
    case 2:
      TryToDo(strategy, kStrategyStorkLeave);
      return;
    case 4:
      TryToDo(strategy, static_cast<int32_t>(scenecontrol::entitySceneControlPinataSeedosGetInsideGardenStrategy(pinataactor::PinataActorOf(actor)->juice.garden)));
      return;
    case 18:
      scenecontrol::entitySceneControlPinataBuilderLeftBuildingSite(pinataactor::PinataActorOf(actor)->juice.garden, actor);
      return;
    case 19: {
      // The garden of the scene's pinata workspace (+2276), its Dastardos workspace (+19228) and the actor of its
      // controller (+160).
      scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = garden::gardenMainGetDastardosWorkspace(scene::appSceneGetPinataGarden(actor->scene));
      scenecontrol::entitySceneControlPinataDastardosInst_s* controller = workspace->dastardosControllerInst;
      avatar::avatarInst_s* controlled = controller != nullptr ? static_cast<avatar::avatarInst_s*>(controller->dastardosActor) : nullptr;
      if (controlled == actor) {
        scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
        return;
      }
      DoSomething(strategy);
      return;
    }
    default:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
  }
}
DETIP_NATIVE(sub_824717B0, meFinishedLeaving);

// entityStrategyPinataAnimalIdLeaveHomeTick(strategy): the animal comes out of its home. Out (sub state 56 or 85), the
// interrupt 0x10000040 cuts it short: it stands, the strategy is blocked for 2 seconds and it moves on. Otherwise the
// home leaving runs, and once out an animal that left flying lands, stands and waits 5 to 10 seconds; when it is out
// with no interrupt it finishes leaving.
void entityStrategyPinataAnimalIdLeaveHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  entityStrategyPinataAnimalInterruptHandleMask(strategy, &kLeaveHomeInterrupts);
  int32_t state = strategy->subState;
  if ((state == kStateOutside || state == kStateWaiting) && entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptCutShort) != 0) {
    support::supportPinataActorStrategyStandQuick(strategy);
    strategy->subState = kSubStateInterrupted;
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyLeaveHome, kBlockSeconds);
    if (TryToDo(strategy, kStrategyAfterInterrupt) == 0) {
      DoSomething(strategy);
    }
    return;
  }
  state = strategy->subState;
  if (state == kSubStateInterrupted) {
    return;
  }
  if (state == kStateOutside || state == kStateWaiting) {
    meFinishedLeaving(strategy);
    return;
  }
  entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
  state = strategy->subState;
  if ((state != kStateOutside && state != kStateWaiting) || strategy->_home.mustLandAfterExit == 0) {
    return;
  }
  AddLandAnywhere(mind, kLandSeconds, 0);
  AddGoal(mind, kGoalGetStanding);
  AddWaitGoal(mind, kWaitLeast, kWaitMost);
}
DETIP_NATIVE(sub_82471650, entityStrategyPinataAnimalIdLeaveHomeTick);

// entityStrategyPinataAnimalIdLeaveHomeInit(strategy): the animal unavailable (hired help taking its workplace
// abilities); it leaves the home picked (home sub state 83).
void entityStrategyPinataAnimalIdLeaveHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  if (support::supportPinataTagIsHiredHelp(actor->_pinata.tag) != 0) {
    support::supportPinataHelperSetWorkplaceAbilities(actor, 1);
  }
  strategy->_home.target = strategy->_now.target;
  entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeStateLeave);
}
DETIP_NATIVE(sub_82471570, entityStrategyPinataAnimalIdLeaveHomeInit);

// entityStrategyPinataAnimalIdLeaveHomeRelease(strategy): the home told the animal left (message 288); the landing
// forgotten and the animal available again.
void entityStrategyPinataAnimalIdLeaveHomeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* home = strategy->_now.target;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (home != nullptr) {
    MsgLeftHome_s msg{};
    obj::objMsgInit(&msg.header, kMsgLeftHome);
    msg.animal = actor;
    msg.unknown_08 = 0;
    msg.unknown_0C = 1;
    actor::SendMsg(home, &msg.header);
  }
  strategy->_home.mustLandAfterExit = 0;
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
}
DETIP_NATIVE(sub_824715E0, entityStrategyPinataAnimalIdLeaveHomeRelease);

// entityStrategyPinataAnimalIdLeaveHomeIntendToDo(strategy): 1 when the animal has a home to leave: the one its mind
// remembers, else the closest one meeting its requirements; kept as the next target.
float entityStrategyPinataAnimalIdLeaveHomeIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* home = AnimalMind(actor)->memoryHome;
  if (home == nullptr) {
    home = support::supportPinataAnimalFindClosestHomeMeetingRequirements(actor);
  }
  strategy->_next.target = home;
  return home != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824714F8, entityStrategyPinataAnimalIdLeaveHomeIntendToDo);

}  // namespace detip::native::entity
