// entity_strategy_pinata_animal_id_pesteatsickanimal, native: the pest strategy that attacks a sick animal and eats
// it, and the attack filter the seed eating pests share.

#include <cfloat>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestEatSickAnimal = 1160;
constexpr int32_t kStrategyIdEat = 1105;          // the eat strategy the prey's remains are offered to
constexpr int32_t kStrategyIdLeaveGarden = 1066;

// The sub states.
constexpr int32_t kStateApproach = 3;
constexpr int32_t kStateAttack = 4;
constexpr int32_t kStateFight = 8;
constexpr int32_t kStateDone = 40;
constexpr int32_t kStateEat = 46;
constexpr int32_t kStateFindPrey = 134;
constexpr int32_t kStateTaunt = 138;

constexpr float kAttackTime = 5.0f;        // 820E6E90
constexpr float kFightTime = 2.0f;         // 0x820E6F80
constexpr float kTauntTurnSeconds = 1.0f;  // 0x8215C734
constexpr float kNoRange = FLT_MAX;        // 0x82161304

// Messages.
constexpr uint32_t kMsgYoinkA = 160;   // +4: the avatar to take
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgReleased = 572;  // tells the prey it was let go: +4 cleared

constexpr uint32_t kTagClassEdible = 21;  // the tag class (+136) of what can be eaten
constexpr int32_t kFightOver = 8;         // supportPinataMsg_Send_GetFightState: the fight is over
constexpr int32_t kRequirementEat = 2;    // the eat requirement of the actor's requirements unit
constexpr int32_t kRequirementTarget = 8;  // the requirement a target must meet

void SetState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  entityStrategyPinataAnimalIdPestEatSickAnimal_meSetSubState(strategy, static_cast<uint32_t>(state));
}

// The prey made available for interaction again, when it was held.
void ReleasePrey(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* prey = strategy->_pestTargetItem.selectedItem;
  if (prey != nullptr && strategy->_pestTargetItem.lockedOutInteraction != 0) {
    support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(prey, 0);
  }
}

// meCanAttack(search, avatar): prey a pest can attack: available for interaction, sick (body +1048), and not a
// wildcard animal.
int32_t meCanAttack(void* search, avatar::avatarInst_s* avatar) {
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(avatar) == 0) {
    return 0;
  }
  if (BodyFlag(avatar, kBodySick) == 0) {
    return 0;
  }
  if (avatar->_pinata.tagClass != 0) {
    return 1;
  }
  return AnimalBody(avatar)->isWildcard == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8247AC78, meCanAttack);

// entityStrategyPinataAnimalIdPestEatSickAnimal_meIsEdible(source, data) (stage 1 meIsEdible): whether the food
// source's avatar (+8) is of the edible tag class.
int32_t meIsEdible(scene::scenePinataFoodSource_s* source, void* data) {
  avatar::avatarInst_s* avatar = source->avatar;
  if (avatar == nullptr) {
    return 0;
  }
  return avatar->_pinata.tagClass == kTagClassEdible ? 1 : 0;
}
DETIP_NATIVE(sub_8247ACF8, meIsEdible);

// meEntityStrategyPinataAnimalIdPestEatSickAnimalYoinkAvatar(strategy, avatar): the avatar taken out of the item list;
// when it was the target, the target is cleared and, if it was held, it is told it was let go.
void meEntityStrategyPinataAnimalIdPestEatSickAnimalYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  RemoveListedItem(strategy, avatar);
  if (avatar != strategy->_pestTargetItem.selectedItem) {
    return;
  }
  const uint32_t held = strategy->_pestTargetItem.lockedOutInteraction;
  strategy->_pestTargetItem.selectedItem = nullptr;
  if (held == 0) {
    return;
  }
  MsgWords_s msg;
  obj::objMsgInit(&msg.header, kMsgReleased);
  msg.arg[0] = 0;
  SendToAvatar(avatar, &msg.header);
}
DETIP_NATIVE(sub_8247AD20, meEntityStrategyPinataAnimalIdPestEatSickAnimalYoinkAvatar);

}  // namespace

// entityStrategyPinataAnimalIdPestEatSickAnimalTick(strategy): 134 paths to the next prey in the list (3), or leaves
// the garden when there is none and the list ran out (the harm strategies blocked), else gives up (40); 3 walks to the
// prey and taunts it (138), giving up (40) when it is gone or out of reach; 138 attacks (4) once taunted; 4 fights (8)
// once the fight state is over; 8 keeps fighting while the prey is held, the fight is over or not started and time
// is left (8 again), else gives up (40), and eats once there is no opponent or prey (46); 46 offers the edible remains
// closest to it to the eat strategy, giving up once its time runs out or eating fails; 40 drops the item list and
// counts a bad behaviour.
void entityStrategyPinataAnimalIdPestEatSickAnimalTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kStateFindPrey:
      result = 0;
      if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 1, &result) != 0) {
        SetState(strategy, kStateApproach);
        return;
      }
      if (result == 0) {
        return;
      }
      if (TryToDo(strategy, kStrategyIdLeaveGarden) == 0) {
        SetState(strategy, kStateDone);
        return;
      }
      BlockHarm(strategy);
      return;
    case kStateApproach:
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        SetState(strategy, kStateDone);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      SetState(strategy, result != 0 ? kStateTaunt : kStateDone);
      return;
    case kStateTaunt:
      if (GoalListEmpty(mind)) {
        SetState(strategy, kStateAttack);
      }
      return;
    case kStateAttack:
      if (support::supportPinataMsg_Send_GetFightState(actor) == kFightOver) {
        SetState(strategy, kStateFight);
      }
      return;
    case kStateFight: {
      const int32_t fight = support::supportPinataMsg_Send_GetFightState(actor);
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
      if (WordSet(strategy->generalTimer)) {
        CountDown(&strategy->generalTimer, actor);
      }
      if (opponent == nullptr || strategy->_pestTargetItem.selectedItem == nullptr) {
        actor::actorMindGoalListClear(mind);
        SetState(strategy, kStateEat);
        return;
      }
      if (!GoalListEmpty(mind) || (fight != kFightOver && fight != 0)) {
        return;
      }
      SetState(strategy, strategy->generalTimer > 0.0f ? kStateFight : kStateDone);
      return;
    }
    case kStateDone:
      if (GoalListEmpty(mind)) {
        DropItemList(strategy);
        PestHarmDone(strategy, &strategy->_pestSelectBehaviour.numTimesBadBehaviourDone);
      }
      return;
    case kStateEat: {
      // The eat requirement: the actor's own (requirement 2 of its requirements unit) for a mature actor and for the
      // units of tags 32 and 29, else the game's default.
      requirements::requirementsManagerUnit_s* unit = PinataActorOf(actor)->juice.requirementsUnit;
      const avatar::avatarInst_s* self = PinataActorOf(actor)->juice.avatar;
      bool own = self->_pinata.isMature != 0;
      if (!own && unit != nullptr) {
        const int32_t kind = unit->tag;
        own = kind == 32 || kind == 29;
      }
      const requirements::reqAnimal_Structure_s* eatRequirements = nullptr;
      if (own) {
        eatRequirements = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[kRequirementEat]) : nullptr;
      } else {
        eatRequirements = requirements::requirementsGetWorkspace()->defaultRequirement;
      }
      if (WordSet(strategy->generalTimer) && CountDown(&strategy->generalTimer, actor) == 0.0f) {
        SetState(strategy, kStateDone);
        return;
      }
      if (eatRequirements == nullptr) {
        return;
      }
      stats::statsCommon_s* owner = AvatarStats(actor);
      scene::scenePinataFoodSourceSearch_s search = {};
      search.eater = actor;
      search.requirements = eatRequirements;
      search.requirementsData = 0;
      search.type = -1;
      search.attachedTo = nullptr;
      search.skipInvalid = 1;
      search.callback = meIsEdible;
      float range = *stats::statsActorAnimalGetSearchRadius(owner);
      search.callbackData = nullptr;
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      if (!(range > 0.0f)) {
        range = kNoRange;
      }
      scene::scenePartitionInst_s* found = scene::scenePartitionFindClosest(app::appSceneGetPartition(actor->scene), &pos, 0, scene::kFoodSourceListMask, scene::meCustomCallback, &search, range);
      if (found == nullptr) {
        return;
      }
      auto* food = static_cast<scene::scenePinataFoodSource_s*>(static_cast<void*>(found->object));
      if (food == nullptr) {
        return;
      }
      BlockHarm(strategy);
      strategy->_selectorTryToDoTargets.foodSource = food;
      const int32_t eating = TryToDo(strategy, kStrategyIdEat);
      strategy->_selectorTryToDoTargets.foodSource = nullptr;
      if (eating == 0) {
        SetState(strategy, kStateDone);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247A048, entityStrategyPinataAnimalIdPestEatSickAnimalTick);

// entityStrategyPinataAnimalIdPestEatSickAnimal_meSetSubState(strategy, state): 134 starts the item list over and
// stands; 3 walks (or flies) to the prey; 138 turns to the prey and taunts it; 4 holds the prey unavailable, makes it
// the opponent and fights (40 when the prey cannot be attacked); 8 sets the fight going (40 without prey); 46 gives
// the eating two seconds; 40 stands and looks disappointed.
void entityStrategyPinataAnimalIdPestEatSickAnimal_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kStateFindPrey:
      strategy->_pestTargetItem.itemIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStateApproach: {
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy)->moveMask = 3;
      entityStrategyPinataAnimalMoveToActorX(&move, strategy->_pestTargetItem.selectedItem);
      return;
    }
    case kStateTaunt:
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_pestTargetItem.selectedItem, kTauntTurnSeconds);
      AddTransitionThenStand(mind, kTransitionTaunt);
      return;
    case kStateAttack: {
      avatar::avatarInst_s* prey = strategy->_pestTargetItem.selectedItem;
      if (prey == nullptr || meCanAttack(nullptr, prey) == 0) {
        SetState(strategy, kStateDone);
        return;
      }
      strategy->_pestTargetItem.lockedOutInteraction = 1;
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(strategy->_pestTargetItem.selectedItem, 1);
      support::supportPinataMsg_Send_SetOpponent(actor, strategy->_pestTargetItem.selectedItem);
      AddTransitionGoal(mind, kTransitionFight);
      return;
    }
    case kStateFight:
      if (strategy->_pestTargetItem.selectedItem == nullptr) {
        SetState(strategy, kStateDone);
        return;
      }
      support::supportPinataMsg_Send_SetFightState(actor, 1);
      return;
    case kStateEat:
      strategy->generalTimer = kFightTime;
      return;
    case kStateDone:
      AddDisappointGoals(mind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8247A7D0, entityStrategyPinataAnimalIdPestEatSickAnimal_meSetSubState);

// entityStrategyPinataAnimalIdPestEatSickAnimalIntendToDo(strategy): 1 when there is a sick animal to attack, else 0.
float entityStrategyPinataAnimalIdPestEatSickAnimalIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestEatSickAnimal, 0, 0, meCanAttack, 1, 0, 0, 1, 1);
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82479F30, entityStrategyPinataAnimalIdPestEatSickAnimalIntendToDo);

// entityStrategyPinataAnimalIdPestEatSickAnimalInit(strategy): looking for prey, the attack timer at 5 seconds.
void entityStrategyPinataAnimalIdPestEatSickAnimalInit(entityStrategyPinataAnimalInst_s* strategy) {
  SetState(strategy, kStateFindPrey);
  strategy->generalTimer = kAttackTime;
}
DETIP_NATIVE(sub_82479FA8, entityStrategyPinataAnimalIdPestEatSickAnimalInit);

// entityStrategyPinataAnimalIdPestEatSickAnimalRelease(strategy): the prey let go and the item list dropped.
void entityStrategyPinataAnimalIdPestEatSickAnimalRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ReleasePrey(strategy);
  strategy->_pestTargetItem.lockedOutInteraction = 0;
  DropItemList(strategy);
}
DETIP_NATIVE(sub_82479FE8, entityStrategyPinataAnimalIdPestEatSickAnimalRelease);

// entityStrategyPinataAnimalIdPestEatSickAnimalMessage(strategy, msg): the yoink messages take the avatar they name.
void entityStrategyPinataAnimalIdPestEatSickAnimalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoinkA || id == kMsgYoinkB || id == kMsgYoinkC) {
    meEntityStrategyPinataAnimalIdPestEatSickAnimalYoinkAvatar(strategy, reinterpret_cast<MsgAvatar_s*>(msg)->avatar);
  }
}
DETIP_NATIVE(sub_8247A700, entityStrategyPinataAnimalIdPestEatSickAnimalMessage);

// entityStrategyPinataAnimalIdPestEatSickAnimalExitInterrupted(strategy): the prey let go, the eat strategy's exit,
// then a GetStandingQuick goal linked in by hand and sub state 48.
void entityStrategyPinataAnimalIdPestEatSickAnimalExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  ReleasePrey(strategy);
  entityStrategyPinataAnimalEatExitInterrupted(strategy);
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = 48;
}
DETIP_NATIVE(sub_8247A738, entityStrategyPinataAnimalIdPestEatSickAnimalExitInterrupted);

// The seed and sweet eating pests' filter (82479DD0, no name in IDA; the search's context +0 is the actor): an avatar
// the actor's recently eaten food sources (its strategy's eat's recent targets) do not hold back, and that meets the
// actor's requirement 8 when it has one. The recent targets whose food source lacks any of its 0x40000, 0x400000 and
// 0x200000 flags are dropped on the way. 1 when the avatar may be targeted, else 0 (or the requirement test's
// answer).
int32_t mePestEatSickAnimalCanTarget(void* search, avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* searcher = *static_cast<avatar::avatarInst_s**>(search);
  entityStrategyPinataAnimalInst_s* own = ActorStrategy(searcher);
  ds::dsList2_s* timers = &own->_eat.recentTargetsList;
  uint8_t* block = timers->base;
  uint8_t* end = timers->top;
  for (; block < end; block += sizeof(entityStrategyPinataAnimalEatRecentTargets_s)) {
    scene::scenePinataFoodSource_s* object = reinterpret_cast<entityStrategyPinataAnimalEatRecentTargets_s*>(block)->foodSource;
    if (FoodSourceClaimable(object)) {
      if (avatar == object->avatar) {
        return 0;
      }
      continue;
    }
    // dsList2RemoveBlock inlined: the blocks after it moved down, the walk kept on the block that took its place.
    const uint32_t size = timers->blockSize;
    uint8_t* last = static_cast<uint8_t*>(timers->top) - size;
    if (block < last) {
      std::memmove(block, block + size, static_cast<size_t>(last - block));
    }
    block -= sizeof(entityStrategyPinataAnimalEatRecentTargets_s);
    end -= sizeof(entityStrategyPinataAnimalEatRecentTargets_s);
    timers->listSize = static_cast<uint16_t>(timers->listSize - 1);
    timers->top = static_cast<uint8_t*>(timers->top) - timers->blockSize;
  }
  requirements::requirementsManagerUnit_s* unit = PinataActorOf(searcher)->juice.requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[kRequirementTarget]) : nullptr;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  garden::gardenMain_s* garden = juice != nullptr ? static_cast<garden::gardenMain_s*>(juice->garden) : nullptr;
  int32_t percent = 0;
  if (requirement == nullptr || requirement->type == 0) {
    return 1;
  }
  uint32_t tested = 0;
  return requirements::_requirementsMet(garden, &requirement, &percent, 0, 0, avatar, 0, searcher, &tested, nullptr);
}
DETIP_NATIVE(sub_82479DD0, mePestEatSickAnimalCanTarget);

}  // namespace detip::native::entity
