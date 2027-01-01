// entity_strategy_pinata_animal_controller, native: the controller (a hunt, a fight) a pinata animal's strategy
// follows. The pinata juice's pinatajuiceGetPickedUp lives here too, as the PDB places it.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The message the ui gets when the actor its cursor directs is taken over.
constexpr uint32_t kMsgDirectedActorControlled = 661;

// The cursor is this box's (its object id's box key is a signed in local user's).
bool IsLocal(cursor::cursorInst_s* cursor) {
  const obj::gameIdComplete_s& id = reinterpret_cast<obj::objInst_s*>(cursor)->_id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

}  // namespace

// entityStrategyPinataAnimalControllerSet(strategy, controller): the strategy follows controller and forgets its decoy
// reaction; when the local player's cursor is directing this animal, the ui is told (message 661).
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller) {
  strategy->_controller = controller;
  strategy->_lookAt.next = nullptr;  // the word stage 1 names decoyReaction
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorDirectingActor(Actor(strategy));
  if (cursor == nullptr || !IsLocal(cursor)) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgDirectedActorControlled);
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_82436E60, entityStrategyPinataAnimalControllerSet);

// entityStrategyPinataAnimalGetSubState(actor): the sub state of the actor's animal strategy (actor +2408, its +4904),
// which the vertex path branches read inline. Native only.
int32_t entityStrategyPinataAnimalGetSubState(const avatar::avatarInst_s* actor) {
  return reinterpret_cast<const entityStrategyPinataAnimalInst_s*>(actor::ActorOf(actor)->strategy.get())->subState;
}

// entityStrategyPinataAnimalSetPriorityNextStrategy(actor, id): the strategy the actor's main selector tries next
// (actor +2408, its +156), which a flower head sets inline. Native only.
void entityStrategyPinataAnimalSetPriorityNextStrategy(avatar::avatarInst_s* actor, int32_t id) {
  reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(actor)->strategy.get())->_selector.priorityNextStrategy = id;
}

// entityStrategyPinataAnimalGetController(strategy): the controller the strategy follows (its +0x6E4), null for none;
// the scene controllers compare it with themselves. Native only: the original reads the field inline.
const void* entityStrategyPinataAnimalGetController(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_controller;
}

// entityStrategyPinataAnimalTakeController(strategy, controller): the strategy follows the controller and forgets its
// decoy reaction (+1764, +2696 cleared), as entityStrategyPinataAnimalControllerSet does without telling the ui (the
// mate controller tells it itself). Written inline by the original's controllers; native only.
void entityStrategyPinataAnimalTakeController(entityStrategyPinataAnimalInst_s* strategy, void* controller) {
  strategy->_controller = static_cast<avatar::avatarInst_s*>(controller);
  strategy->_lookAt.next = nullptr;
}

// The strategy's fields the scene controllers (the builder, the mate, the meet, the stork, the doctor, the tinker, Dedos)
// read and write inline. Native only, unmarked: its main selector (+0x80), the avatar a TryToDo is offered (+0x68C), its
// unhandled interrupts (+0x69C, two words), the target of its now record (+0x6BC), the current directed command's type
// and target (+0xAC4, +0xAC8), the approach garden mode (+0xED8), the doctor's "directed to the patient" flag (+0x1684)
// and the tinker's job (its service level, +0x16CC), the avatar the job is for (+0x16D0) and its "directed to the
// avatar" flag (+0x16D4).
entityStrategyPinataSelector_s* entityStrategyPinataAnimalGetSelector(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_selector;
}

void entityStrategyPinataAnimalSetSelectorTargetAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  strategy->_selectorTryToDoTargets.avatar = avatar;
}

const uint32_t* entityStrategyPinataAnimalGetUnhandledInterrupts(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_interrupt.unhandledInterruptMask.subMasks;
}

avatar::avatarInst_s* entityStrategyPinataAnimalGetNowTarget(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_now.target;
}

void entityStrategyPinataAnimalSetNowTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  strategy->_now.target = target;
}

int32_t entityStrategyPinataAnimalGetDirectedCurrentType(const entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<int32_t>(strategy->_directed.current.isSet);
}

avatar::avatarInst_s* entityStrategyPinataAnimalGetDirectedCurrentTarget(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_directed.current.target;
}

void entityStrategyPinataAnimalSetApproachGardenMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode) {
  strategy->_approachGarden.approachMode = mode;
}

uint32_t* entityStrategyPinataAnimalHealIsCurrent(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_doctorCallout.doctorWasDirectedtoPatient;
}

uint32_t* entityStrategyPinataAnimalTinkerJob(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<uint32_t*>(&strategy->_tinker.serviceLevel);
}

avatar::avatarInst_s* entityStrategyPinataAnimalGetTinkerInterrupted(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_tinker.target;
}

void entityStrategyPinataAnimalSetTinkerInterrupted(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  strategy->_tinker.target = avatar;
}

uint32_t* entityStrategyPinataAnimalTinkerIsCurrent(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_tinker.tinkerWasDirectedToTinkerAvatar;
}

// The home walk's fields the mate controller sends its pair home with, read and written inline by the original
// (meInitEnter, sub_823EC030, and meTickActorEntering): the home the walk is for (the now record's target, +0x6BC), the
// walk's progress (the strategy's sub state, +0x1328), the entry target it heads for (+0x14EC) and its reserved handle
// (+0x14F0).
void entityStrategyPinataAnimalSetHome(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home) {
  strategy->_now.target = home;
}

avatar::avatarInst_s* entityStrategyPinataAnimalGetHome(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_now.target;
}

int32_t entityStrategyPinataAnimalGetHomeState(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->subState;
}

void entityStrategyPinataAnimalSetHomeState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  strategy->subState = state;
}

avatar::avatarInst_s* entityStrategyPinataAnimalGetHomeTarget(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_home.target;
}

void entityStrategyPinataAnimalSetHomeTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  strategy->_home.target = target;
}

Ptr<ds::dsHandleUnit_s>* entityStrategyPinataAnimalGetHomeHandle(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_home.handle;
}

// A fresh walk in: no beds asked for, not entered yet, no one kicked off the entry target, and ahead of the queue.
void entityStrategyPinataAnimalResetHomeWalk(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_home.requiredBeds = 0;
  strategy->_home.hasEntered = 0;
  strategy->_home.canKickEntryTargetUsers = 0;
  strategy->_home.highPriority = 1;
}

// Whether the animal walks off to free space when it comes out again (the garden family helpers do not).
void entityStrategyPinataAnimalSetHomeWalkToFreeSpaceOnExit(entityStrategyPinataAnimalInst_s* strategy, uint32_t walk) {
  strategy->_home.walkToFreeSpaceOnExit = walk;
}

}  // namespace detip::native::entity

namespace detip::native::pinatajuice {

// pinatajuiceGetPickedUp(juice): the avatar that picked the juice up, looked up from its game id the first time and
// kept (null while it has none).
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice) {
  pinatajuiceCarrier_s& carrier = juice->pickup.pickedUpBy;
  if (carrier.avatar == nullptr && carrier.id.id != 0) {
    carrier.avatar = game::gameIdFindOwner(&carrier.id, 1, 1);
  }
  return carrier.avatar;
}
DETIP_NATIVE(sub_82519E50, pinatajuiceGetPickedUp);

}  // namespace detip::native::pinatajuice
