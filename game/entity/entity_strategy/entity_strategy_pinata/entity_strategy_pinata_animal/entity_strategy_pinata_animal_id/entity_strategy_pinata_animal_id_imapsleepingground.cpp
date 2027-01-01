// entity_strategy_pinata_animal_id_imapsleepingground, native: the IMapSleepingGround strategy: a sleepy animal goes to
// its sleeping ground and sleeps (or perches) there.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateArrived = 43;
constexpr int32_t kSubStateSettle = 151;
constexpr uint32_t kNoMap = 0xFFFFFFFFu;
constexpr uint32_t kMsgCanSleepHere = 493;  // +4 set to 1, cleared by an avatar that does not let the animal sleep

constexpr int32_t kStrategyIdSleep = 1212;
constexpr int32_t kStrategyIdFlyToPerch = 1099;
constexpr int32_t kStrategyIdPerch = 1147;

constexpr uint32_t kFlagWantsToPerch = 5;  // +1045
constexpr float kWaitTime = 3.0f;          // 0x8212B3DC

}  // namespace

// entityStrategyPinataAnimalIdIMapSleepingGroundCanDo(strategy): 1 for a sleepy animal (tired, or a sour pest) with a
// sleeping ground it has not been to, that may answer the sleep call and has no parent relationship; else 0. Having
// no sleeping ground or a parent marks the ground as visited.
float entityStrategyPinataAnimalIdIMapSleepingGroundCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  uint8_t* flags = ActorBodyFlags(actor);
  bool checkTired = true;
  if (support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag)) {
    if (support::supportPinataMsg_Send_IsPestSour(actor) != 0) {
      return 0.0f;
    }
    checkTired = false;
  }
  if (checkTired && flags[kFlagResident] == 0) {
    return 0.0f;
  }
  if (mind->_imap.mapHandle == kNoMap) {
    flags[kFlagSleptOnGround] = 1;
    return 0.0f;
  }
  if (flags[kFlagSleepy] == 0 || (static_cast<avatar::avatarInst_s*>(strategy->_goHome.anyHome) != nullptr && flags[kFlagCanAnswerCall] == 0) || flags[kFlagSleptOnGround] != 0) {
    return 0.0f;
  }
  if (CountRelations(actor, kRelationParent) != 0) {
    flags[kFlagSleptOnGround] = 1;
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8246E340, entityStrategyPinataAnimalIdIMapSleepingGroundCanDo);

// entityStrategyPinataAnimalIdIMapSleepingGroundTick(strategy): the move to sleep until the animal arrives. Then, once
// its goals ran out, it asks itself whether it may sleep here (message 493): if not it waits 3 seconds; if so the
// ground is visited and it sleeps, or perches (flying there first) when it wants to, or does something else.
void entityStrategyPinataAnimalIdIMapSleepingGroundTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t state = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  uint8_t* flags = ActorBodyFlags(actor);
  if (state == kSubStateArrived) {
    strategy->subState = kSubStateSettle;
    return;
  }
  if (state != kSubStateSettle) {
    entityStrategyPinataAnimalMoveToSleepTick(strategy);
    return;
  }
  if (!GoalListEmpty(mind)) {
    return;
  }
  entityStrategyMsgWord_s msg;
  obj::objMsgInit(&msg.header, kMsgCanSleepHere);
  msg.value = 1;
  actor::SendMsg(actor, &msg.header);
  if (msg.value == 0) {
    AddWaitSeconds(mind, kWaitTime);
    return;
  }
  flags[kFlagSleptOnGround] = 1;
  if (TryToDo(strategy, kStrategyIdSleep) != 0) {
    return;
  }
  if (flags[kFlagWantsToPerch] == 0) {
    DoSomething(strategy);
    return;
  }
  if (TryToDo(strategy, kStrategyIdFlyToPerch) != 0) {
    return;
  }
  TryToDo(strategy, kStrategyIdPerch);
}
DETIP_NATIVE(sub_8246E470, entityStrategyPinataAnimalIdIMapSleepingGroundTick);

}  // namespace detip::native::entity
