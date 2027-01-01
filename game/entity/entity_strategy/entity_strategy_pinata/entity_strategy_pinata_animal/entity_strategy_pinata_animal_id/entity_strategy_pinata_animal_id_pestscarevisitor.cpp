// entity_strategy_pinata_animal_id_pestscarevisitor, native: the pest strategy that scares visitors out of the garden,
// with the produce filter of the rotting pest.

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestScareVisitor = 1167;
constexpr int32_t kStrategyIdFallback = 1066;

constexpr int32_t kStateApproach = 3;
constexpr int32_t kStateFailed = 40;
constexpr int32_t kStateScare = 126;
constexpr int32_t kStateFindVisitor = 134;

constexpr float kMoveUrgency = 2.0f;         // 0x820E6F80
constexpr float kNoRadiusThreshold = -1.0f;  // 0x820F5ABC
constexpr float kTurnSeconds = 1.0f;         // 0x8215C734
constexpr float kScareRange = 150.0f;        // 0x82161730
constexpr float kScareAmount = 8.0f;         // 0x82152408

constexpr uint32_t kMsgQueryRottable = 367;  // answered at +4: nonzero when the produce can rot
constexpr uint32_t kTagClassFruit = 17;
constexpr uint32_t kTagClassVegetable = 36;

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdPestScareVisitor_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

// entityStrategyPinataAnimalIdPestScareVisitor_meCanScare(search, avatar) (stage 1 meCanScare): a visitor that can be
// scared: not a wildcard animal, and not a resident (body +1053).
int32_t meCanScare(void* search, avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return 0;
  }
  if (IsWildcardAnimal(avatar)) {
    return 0;
  }
  return BodyFlag(avatar, kBodyResident) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8247F1C8, meCanScare);

}  // namespace

// entityStrategyPinataAnimalIdPestRotFruitVeg_meIsValidCallback(search, avatar) (stage 1 meIsValidProduceCallback; the
// rotting pest's item filter): fruit or vegetables (tag classes 17 and 36) that answer query 367 with nonzero.
int32_t entityStrategyPinataAnimalIdPestRotFruitVeg_meIsValidCallback(void* search, avatar::avatarInst_s* avatar) {
  const uint32_t tagClass = avatar->_pinata.tagClass;
  if (tagClass != kTagClassFruit && tagClass != kTagClassVegetable) {
    return 0;
  }
  MsgWords_s msg;
  obj::objMsgInit(&msg.header, kMsgQueryRottable);
  msg.arg[0] = 0;
  SendToAvatar(avatar, &msg.header);
  return msg.arg[0] != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8247E788, entityStrategyPinataAnimalIdPestRotFruitVeg_meIsValidCallback);

// entityStrategyPinataAnimalIdPestScareVisitorIntendToDo(strategy): 1 when there is a visitor to scare, else 0.
float entityStrategyPinataAnimalIdPestScareVisitorIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestScareVisitor, 0, 0, meCanScare, 1, 0, 0, 1, 0);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247E808, entityStrategyPinataAnimalIdPestScareVisitorIntendToDo);

// entityStrategyPinataAnimalIdPestScareVisitorInit(strategy): looking for a visitor.
void entityStrategyPinataAnimalIdPestScareVisitorInit(entityStrategyPinataAnimalInst_s* strategy) {
  SetSubState(strategy, kStateFindVisitor);
}
DETIP_NATIVE(sub_8247E878, entityStrategyPinataAnimalIdPestScareVisitorInit);

// entityStrategyPinataAnimalIdPestScareVisitorRelease(strategy): the item list dropped.
void entityStrategyPinataAnimalIdPestScareVisitorRelease(entityStrategyPinataAnimalInst_s* strategy) {
  DropItemList(strategy);
}
DETIP_NATIVE(sub_8247E880, entityStrategyPinataAnimalIdPestScareVisitorRelease);

// entityStrategyPinataAnimalIdPestScareVisitorTick(strategy): looking (134) the pest paths to the next visitor (then
// approaches, 3); with none left after trying it tries strategy 1066, or failing that is disappointed (40), else the
// harm strategies wait their delay. Arrived (a failed walk disappoints) it howls (126), and once the howl is done every
// visitor within 150 that is not a resident is scared away from it, and the bad behaviour is done.
void entityStrategyPinataAnimalIdPestScareVisitorTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t tried = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kStateFindVisitor:
      tried = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &tried) != 0) {
        SetSubState(strategy, kStateApproach);
        return;
      }
      if (tried == 0) {
        return;
      }
      if (TryToDo(strategy, kStrategyIdFallback) == 0) {
        SetSubState(strategy, kStateFailed);
        return;
      }
      BlockHarm(strategy);
      return;
    case kStateApproach:
      if (strategy->_pestTargetItem.selectedItem != nullptr) {
        if (entityStrategyPinataAnimalMoveTickX(strategy, &tried) == 0) {
          return;
        }
        if (tried != 0) {
          SetSubState(strategy, kStateScare);
          return;
        }
      }
      SetSubState(strategy, kStateFailed);
      return;
    case kStateScare: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      // meFindClose's class list (no class, the kind 4, none) and its match data (any class, kind 1).
      const scene::scenePinataSearchFlags_s classes = {0, scene::kSearchLocationGarden, 0};
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const uint32_t match[2] = {0, 1};
      ds::dsList2_s list;
      ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
      // The original tests the class it just stored against 46 (a tag still to classify) and reads the type of class
      // 0 from the class types table: always 1.
      const uint32_t kindIsOne = scene::kScenePinataClassTypes[0] == 1 ? 1u : 0u;
      scene::meFindClose(actor->scene, actor, nullptr, kindIsOne, scene::meMatchPinataClass, match, &classes, 0, kScareRange, nullptr, 1, nullptr, nullptr, &list);
      uint8_t* end = list.top;
      uint8_t* begin = list.base;
      if (begin != end) {
        for (uint8_t* entry = begin; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
          avatar::avatarInst_s* visitor = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
          if (BodyFlag(visitor, kBodyResident) == 0) {
            support::supportPinataMsg_Send_SetScared(visitor, &pos, actor, 1, kScareAmount);
          }
        }
      }
      ds::dsList2Destruct(&list);
      meBadBehaviourDone(strategy);
      return;
    }
    case kStateFailed:
      if (GoalListEmpty(mind)) {
        meBadBehaviourDone(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247E898, entityStrategyPinataAnimalIdPestScareVisitorTick);

// entityStrategyPinataAnimalIdPestScareVisitor_meSetSubState(strategy, subState): 134 starts looking (stands); 3 runs
// to the visitor; 126 turns to it and howls; 40 is disappointed.
void entityStrategyPinataAnimalIdPestScareVisitor_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kStateFindVisitor:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateApproach: {
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.moveMask = 3;
      move.urgency = kMoveUrgency;
      move.radiusThreshold = kNoRadiusThreshold;
      entityStrategyPinataAnimalMoveToActorX(&move, strategy->_pestTargetItem.selectedItem);
      return;
    }
    case kStateScare:
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_pestTargetItem.selectedItem, kTurnSeconds);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionHowl);
      return;
    case kStateFailed:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247EDA0, entityStrategyPinataAnimalIdPestScareVisitor_meSetSubState);

}  // namespace detip::native::entity
