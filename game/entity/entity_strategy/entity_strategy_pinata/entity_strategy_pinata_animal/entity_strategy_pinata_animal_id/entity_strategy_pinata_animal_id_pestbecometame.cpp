// entity_strategy_pinata_animal_id_pestbecometame, native: the pest that wraps itself in a cocoon and comes out tame,
// with the plant filter of the plant attacking pest and the exit the linker folded here.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateCocoon = 11;

// Messages.
constexpr uint32_t kMsgQueryAttackable = 430;  // answered at +4: zero when the plant can be attacked
constexpr uint32_t kMsgTamedA = 455;
constexpr uint32_t kMsgTamedB = 456;
constexpr uint32_t kMsgOpponentTamed = 467;    // +8: the actor whose opponent is told
constexpr uint32_t kMsgTellOpponent = 633;     // +4: the tamed actor

// The pinata body flag the cocoon waits on.
constexpr int32_t kBodyFlagCocooned = 77;

constexpr uint32_t kHappyEventTamed = 31;
constexpr uint32_t kHappyAmount = 32000;

// Message 467: the actor whose opponent tamed it.
struct MsgOpponentTamed_s {
  obj::objMsg_s header;
  uint32_t unknown_04;
  Ptr<avatar::avatarInst_s> actor;
};

}  // namespace

// entityStrategyPinataAnimalIdPestAttackPlant_meIsValidCallback(search, plant) (stage 1 meIsValidPlantCallback; the
// plant attacking pest's item filter): the plant answers query 430 with zero.
int32_t entityStrategyPinataAnimalIdPestAttackPlant_meIsValidCallback(void* search, avatar::avatarInst_s* plant) {
  MsgWords_s msg;
  obj::objMsgInit(&msg.header, kMsgQueryAttackable);
  msg.arg[0] = 0;
  SendToAvatar(plant, &msg.header);
  return msg.arg[0] == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82475FE0, entityStrategyPinataAnimalIdPestAttackPlant_meIsValidCallback);

// entityStrategyPinataAnimalIdPestBecomeTameInit(strategy): stand, play the cocoon transition and wait for body flag
// 77 to clear.
void entityStrategyPinataAnimalIdPestBecomeTameInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kStateCocoon;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionGoal(mind, kTransitionCocoon);
  auto* wait = GoalAs<actor::actorMindGoal_WaitForPinataBodyFlag_s>(AddGoal(mind, actor::actorMindGoalId_WaitForPinataBodyFlag));
  wait->extra.flag = kBodyFlagCocooned;
  wait->extra.value = 0;
}
DETIP_NATIVE(sub_82476040, entityStrategyPinataAnimalIdPestBecomeTameInit);

// entityStrategyPinataAnimalIdPestBecomeTameMessage(strategy, msg): tamed, the body's happy meter gets the tamed event
// and the body is marked tame; when the actor's opponent tamed it, the opponent is told and the body marked tame.
void entityStrategyPinataAnimalIdPestBecomeTameMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t id = static_cast<int32_t>(msg->id);
  entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  if (id < static_cast<int32_t>(kMsgTamedA)) {
    return;
  }
  if (id <= static_cast<int32_t>(kMsgTamedB)) {
    entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), &body->pinataBody._happyMeter, kHappyEventTamed, kHappyAmount);
    BodyFlag(actor, kBodyTamed) = 1;
    return;
  }
  if (id != static_cast<int32_t>(kMsgOpponentTamed) || static_cast<avatar::avatarInst_s*>(reinterpret_cast<MsgOpponentTamed_s*>(msg)->actor) != actor) {
    return;
  }
  avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
  MsgAvatar_s tell;
  obj::objMsgInit(&tell.header, kMsgTellOpponent);
  tell.avatar = actor;
  SendToAvatar(opponent, &tell.header);
  BodyFlag(actor, kBodyTamed) = 1;
}
DETIP_NATIVE(sub_824760C8, entityStrategyPinataAnimalIdPestBecomeTameMessage);

// entityStrategyPinataAnimalIdGetCaughtExitInterrupted(strategy): sub state 48 (the linker folded the strategies that
// exit this way onto one function).
void entityStrategyPinataAnimalIdGetCaughtExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 48;
}
DETIP_NATIVE(sub_824873E8, entityStrategyPinataAnimalIdGetCaughtExitInterrupted);

}  // namespace detip::native::entity
