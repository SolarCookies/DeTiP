// entity_strategy_pinata_animal_id_peststing, native: the PestSting strategy: a pest stings an animal, paralysing it
// (run through the mood killing pest's sub states). The yoink both share sits here too.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr int32_t kStrategyPestSting = 1170;
constexpr int32_t kStrategyNext = 1066;
constexpr uint32_t kStrategyRomance = 1131;
constexpr int32_t kTagStingImmune = 9;

// The mood killing pest's sub states the sting runs through.
constexpr uint32_t kStateWalk = 3;
constexpr uint32_t kStateSting = 8;
constexpr uint32_t kStateDone = 24;
constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStatePath = 134;
constexpr uint32_t kStateArrived = 140;

// Messages.
constexpr uint32_t kMsgAction = 11;    // an action done: its kind says which goal of the pest finished
constexpr uint32_t kMsgYoinkA = 160;   // +4: the avatar to take
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgReact = 517;    // sent to the stung animal: +4 the reaction, +8 its strength
constexpr uint16_t kActionSting = 87;  // the action whose end delivers the sting
constexpr int32_t kReactionStung = 41;
constexpr int32_t kReactionStrength = 32000;

// The body flags that make an animal not worth stinging.
constexpr uint32_t kBusyFlags[] = {1058, 1096, 1051, 1092, 1071, 1070, 1045, 1171, 1048};

// A message naming an avatar (the yoink messages).
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// Message 517: a reaction asked of an animal.
struct MsgReact_s {
  obj::objMsg_s header;
  int32_t reaction;  // +4
  int32_t strength;  // +8
};

// entityStrategyPinataAnimalIdPestSting_meIsValidCallback(search, avatar): an animal worth stinging: none of nine body
// flags set, not tag 9, no controller on its strategy and not running the romance strategy.
int32_t meIsValidCallback(void* search, avatar::avatarInst_s* avatar) {
  actor::actorBodyInst_s* body = ActorBody(avatar);
  entityStrategyPinataAnimalInst_s* avatarStrategy = ActorStrategy(avatar);
  for (const uint32_t flag : kBusyFlags) {
    if (BodyFlag(body, flag) != 0) {
      return 0;
    }
  }
  if (avatar->_pinata.tag == kTagStingImmune || avatarStrategy->_controller != nullptr) {
    return 0;
  }
  return avatarStrategy->_strategy.strategyId != kStrategyRomance ? 1 : 0;
}
DETIP_NATIVE(sub_82480AE8, meIsValidCallback);

}  // namespace

// meEntityStrategyPinataAnimalIdPestKillTheMoodYoinkAvatar(strategy, avatar): the avatar taken out of the item list;
// when it was the target, the target is cleared and the mood killing pest gives up.
void meEntityStrategyPinataAnimalIdPestKillTheMoodYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  const bool wasTarget = avatar == strategy->_pestTargetItem.selectedItem;
  entityStrategyPinataAnimalIdPestCommonRemoveItem(strategy, avatar);
  if (wasTarget) {
    strategy->_pestTargetItem.selectedItem = nullptr;
    entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, kStateGiveUp);
  }
}
DETIP_NATIVE(sub_82480B90, meEntityStrategyPinataAnimalIdPestKillTheMoodYoinkAvatar);

// entityStrategyPinataAnimalIdPestStingTick(strategy): the sting run through the mood killing pest's sub states: 134
// paths to the next candidate (3 on the way; none left blocks the harms when strategy 1066 can be done, else gives up),
// 3 walks to it (140 when it arrives and the target is still valid), 140 and 8 play out their goals (8, then 24), and
// 24 and 40 end the harm once the goals ran out.
void entityStrategyPinataAnimalIdPestStingTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t out = 0;  // the move and path results' flag
  actor::actorMindInst_s* mind = Mind(strategy);
  const auto setSubState = [&](uint32_t state) { entityStrategyPinataAnimalIdPestKillTheMood_meSetSubState(strategy, state); };
  const auto targetValid = [&] { return meIsValidCallback(nullptr, strategy->_pestTargetItem.selectedItem) != 0; };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &out) == 0) {
        return;
      }
      setSubState(out != 0 && targetValid() ? kStateArrived : kStateGiveUp);
      return;
    case kStateSting:
      if (GoalListEmpty(mind)) {
        setSubState(kStateDone);
      }
      return;
    case kStateDone:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        strategy->_pestSelectBehaviour.leaveTimer = 0.0f;  // 0x8215C724
        meBadBehaviourDone(strategy);
      }
      return;
    case kStatePath:
      out = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &out) != 0 && targetValid()) {
        setSubState(kStateWalk);
        return;
      }
      if (out == 0) {
        return;
      }
      if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyNext, &strategy->_selector) != 0) {
        // Retail reads the delay at guest address 2108 for an actor without stats.
        BlockHarmStrategies(strategy);
        return;
      }
      setSubState(kStateGiveUp);
      return;
    case kStateArrived:
      if (GoalListEmpty(mind)) {
        setSubState(kStateSting);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824800E0, entityStrategyPinataAnimalIdPestStingTick);

// entityStrategyPinataAnimalIdPestStingIntendToDo(strategy): 1 when there is an animal to sting, else 0.
float entityStrategyPinataAnimalIdPestStingIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestSting, 0, 0, meIsValidCallback, 1, 0, 0, 0, 1);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82480060, entityStrategyPinataAnimalIdPestStingIntendToDo);

// entityStrategyPinataAnimalIdPestStingMessage(strategy, msg): when the sting action ends the target is paralysed and
// told it was stung; the yoink messages take the avatar they name.
void entityStrategyPinataAnimalIdPestStingMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) {
    meEntityStrategyPinataAnimalIdPestKillTheMoodYoinkAvatar(strategy, reinterpret_cast<MsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (id != kMsgAction || static_cast<const actor::actorStrategyActionData_s*>(reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action)->kind != kActionSting) {
    return;
  }
  avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
  if (target == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_Paralyse(target);
  MsgReact_s react{};
  obj::objMsgInit(&react.header, kMsgReact);
  react.reaction = kReactionStung;
  react.strength = kReactionStrength;
  obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(target), &react.header);
}
DETIP_NATIVE(sub_824804C0, entityStrategyPinataAnimalIdPestStingMessage);

}  // namespace detip::native::entity
