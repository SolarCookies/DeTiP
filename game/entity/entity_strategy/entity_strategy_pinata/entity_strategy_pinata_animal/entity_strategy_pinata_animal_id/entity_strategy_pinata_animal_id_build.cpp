// entity_strategy_pinata_animal_id_build, native: the Build strategy: a builder animal (tag 401) builds a house block.

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/pinataactor/pinataactor.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTagBuilder = 401;
constexpr uint32_t kMsgBuildHit = 356;      // told to the block on each hammer blow (anim event 73)
constexpr uint32_t kMsgAction = 11;
constexpr uint16_t kAnimEventHammer = 73;
constexpr int32_t kTagClassHouseBlock = 19;

// The interrupts the build answers and the strategies they lead to.
constexpr uint32_t kInterruptHit = 0x10000001;     // 1221
constexpr uint32_t kInterruptSpade = 0x10000008;   // something else
constexpr uint32_t kInterruptNudge = 0x10000040;   // 1083
constexpr uint32_t kInterruptCalled = 0x10000800;  // 1219
constexpr uint32_t kInterruptGetUp = 0x10000080;   // handled in the walking and scouting sub states
constexpr interruptMask_s kInterruptsAtWork = {{0x100008C9u, 0x20000000u}};  // 0x820E6EF8: the mask handled in every other sub state

// The sub states.
constexpr uint32_t kSubStateWalkToBlock = 3;
constexpr uint32_t kSubStateGoInside = 6;
constexpr uint32_t kSubStateCelebrate = 21;
constexpr uint32_t kSubStateGiveUp = 40;
constexpr uint32_t kSubStateAtBlock = 47;
constexpr uint32_t kSubStateInside = 75;
constexpr uint32_t kSubStateEnterBlock = 76;
constexpr uint32_t kSubStateComeOut = 79;
constexpr uint32_t kSubStateLeave = 85;
constexpr uint32_t kSubStateStart = 91;
constexpr uint32_t kSubStateFinished = 95;
constexpr uint32_t kSubStateScout = 127;
constexpr uint32_t kSubStateClickFingers = 140;
constexpr uint32_t kSubStateUnreachable = 151;
constexpr int32_t kHomeSubStateLeft = 56;      // the home's sub state once the animal is out again
constexpr uint32_t kHomeSubStateFinished = 83;

constexpr uint32_t kMsgBuilderUnreachableToo = 607;
constexpr uint32_t kBodyHidden = 1167;    // body flag: the builder is out of sight (inside a block or gone round it)
constexpr uint32_t kBodyInWater = 1139;   // body flag
constexpr uint32_t kAbilityHide = 5;
constexpr uint32_t kAbilityHideToo = 6;
constexpr uint32_t kCharacterBuilder = 26;      // the line when the block is built
constexpr uint32_t kCharacterUnreachable = 24;
constexpr uint32_t kStatBuiltFirstHouse = 9217;
constexpr uint32_t kStatBuiltFirstHouseDone = 9223;
constexpr int32_t kTagFirstHouseBlock = 1514;
constexpr int32_t kStrategyIdUnreachable = 1212;

// A mind that crosses reluctant surfaces stops.
void StopCrossingReluctantSurfaces(actor::actorMindInst_s* mind) {
  if (reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
}

// The player of the garden being played (the guest's while a guest's garden is), as the original inlines it.
player::playerInst_s* GardenPlayer() {
  if (player::playerMainGetGuestGardenPlayed(0) != 0 || player::playerMainGetGuestGardenPlayed(1) != 0) {
    player::playerInst_s* guest = player::playerMainGetGuest();
    if (guest != nullptr) {
      return guest;
    }
  }
  return player::playerMainGetPlayer();
}

// The home visit given up and the strategy left for something else.
void GiveUpHome(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
}

// Whether the block is open (message 266 answered).
int32_t AskIsOpen(avatar::avatarInst_s* block) {
  return support::supportPinataMsg_Send_GetIsOpen(block, nullptr);
}

}  // namespace

// entityStrategyPinataAnimalIdBuildCanDo(strategy): 1 for a builder, else 0.
float entityStrategyPinataAnimalIdBuildCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagBuilder ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82442118, entityStrategyPinataAnimalIdBuildCanDo);

// entityStrategyPinataAnimalIdBuildInit(strategy): the build starts in sub state 91.
void entityStrategyPinataAnimalIdBuildInit(entityStrategyPinataAnimalInst_s* strategy) {
  StopCrossingReluctantSurfaces(ActorMind(Actor(strategy)));
  strategy->_scout.mode = 0;
  entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_82442218, entityStrategyPinataAnimalIdBuildInit);

// entityStrategyPinataAnimalIdBuildRelease(strategy): the home visit failed and let go, the block forgotten.
void entityStrategyPinataAnimalIdBuildRelease(entityStrategyPinataAnimalInst_s* strategy) {
  StopCrossingReluctantSurfaces(ActorMind(Actor(strategy)));
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  strategy->_now.target = nullptr;
  strategy->subState = 0;
}
DETIP_NATIVE(sub_82442270, entityStrategyPinataAnimalIdBuildRelease);

// entityStrategyPinataAnimalIdBuildMessage(strategy, msg): each hammer blow (anim event 73) is told to the block.
void entityStrategyPinataAnimalIdBuildMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (static_cast<int32_t>(msg->id) != static_cast<int32_t>(kMsgAction) || actor::AsMsg<actor::actorStrategyMsgAction_s>(msg)->action->kind != kAnimEventHammer) {
    return;
  }
  avatar::avatarInst_s* block = strategy->_now.target;
  if (block == nullptr) {
    return;
  }
  obj::objMsg_s hit;
  obj::objMsgInit(&hit, kMsgBuildHit);
  actor::SendMsg(block, &hit);
}
DETIP_NATIVE(sub_82442BB8, entityStrategyPinataAnimalIdBuildMessage);

// meIsHouseBlockAcceptable(context, block): 1 for a block not yet taken (its pinata word at +144 clear). meFindClose's
// extra test, here and in the mine strategy; the context (the search's extra value) is not read.
int32_t meIsHouseBlockAcceptable([[maybe_unused]] void* context, avatar::avatarInst_s* block) {
  return block->_pinata.isMature == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82442C28, meIsHouseBlockAcceptable);

// entityStrategyPinataAnimalIdBuildIntendToDo(strategy): 1 with a house block to build: the one offered (when it is
// not finished, +144) or the closest acceptable one of the house block class (19); else 0.
float entityStrategyPinataAnimalIdBuildIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (offered != nullptr && offered->_pinata.isMature == 0) {
    strategy->_next.target = offered;
  } else {
    // The house blocks' search flags are the guest's constant words at 0x820DA098; the original's r10 (unread) is
    // dropped.
    constexpr scene::scenePinataSearchFlags_s kHouseBlockSearch = {0x800, scene::kSearchLocationGarden, 0};
    const int32_t matchData[2] = {kTagClassHouseBlock, 0};
    strategy->_next.target = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, matchData, &kHouseBlockSearch, 0, 0.0f, nullptr, 1, meIsHouseBlockAcceptable, nullptr, nullptr);
  }
  return strategy->_next.target != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82442140, entityStrategyPinataAnimalIdBuildIntendToDo);

// entityStrategyPinataAnimalIdBuild_meHandleInterrupts(strategy): a hit leads to 1221, a nudge to 1083, a call to 1219
// (the last one handled wins); the strategy tried, else something else picked. A spade interrupt alone picks something
// else. 1 when an interrupt was handled, else 0.
int32_t entityStrategyPinataAnimalIdBuild_meHandleInterrupts(entityStrategyPinataAnimalInst_s* strategy) {
  int32_t next = kStrategyIdNone;
  bool other = false;
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptHit) != 0) {
    next = 1221;
  }
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptSpade) != 0) {
    other = true;
  }
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptNudge) != 0) {
    next = 1083;
  }
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptCalled) != 0) {
    next = 1219;
  }
  if (next == kStrategyIdNone) {
    if (!other) {
      return 0;
    }
    DoSomething(strategy);
    return 1;
  }
  if (TryToDo(strategy, next) == 0) {
    DoSomething(strategy);
  }
  return 1;
}
DETIP_NATIVE(sub_824432D8, entityStrategyPinataAnimalIdBuild_meHandleInterrupts);

// entityStrategyPinataAnimalIdBuildTick(strategy): the walk to the block (3, 127 and the starts 40 and 91) answers the
// build's interrupts first; the others handle the work mask. The walk reaches the block (47), or the builder heads
// home (3) after a get up interrupt, or scouts (127, or 40 once his scout gave up). Inside (6, 75) the block is
// switched on once; the way out (79) brings the builder back to sight to click his fingers (140) and celebrate (21),
// which may complete the first house. The give ups (40, 91) and leaving the home (76, the default) pick something else.
void entityStrategyPinataAnimalIdBuildTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  int32_t getUp = 0;
  const uint32_t entered = static_cast<uint32_t>(strategy->subState);
  if (entered == kSubStateWalkToBlock || entered == kSubStateGiveUp || entered == kSubStateStart || entered == kSubStateScout) {
    if (entityStrategyPinataAnimalIdBuild_meHandleInterrupts(strategy) != 0) {
      return;
    }
    getUp = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptGetUp);
  } else {
    entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsAtWork);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateStart:
      GiveUpHome(strategy);
      DoSomething(strategy);
      return;
    case kSubStateWalkToBlock: {
      if (strategy->_now.target == nullptr) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result != 0) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateAtBlock);
        return;
      }
      GiveUpHome(strategy);
      if (getUp != 0) {
        if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, strategy->_now.target, 0, 0, 1.0f) != 0) {
          entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateWalkToBlock);
        }
        return;
      }
      if (strategy->_scout.mode == 3) {
        entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateScout);
      return;
    }
    case kSubStateScout:
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        return;
      }
      if (strategy->_now.target == nullptr || result == 0) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateStart);
      return;
    case kSubStateGiveUp:
      if (!GoalListEmpty(mind)) {
        return;
      }
      GiveUpHome(strategy);
      DoSomething(strategy);
      return;
    case kSubStateEnterBlock:
      entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
      if (strategy->subState == kHomeSubStateLeft) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGoInside);
      }
      return;
    case kSubStateGoInside:
    case kSubStateInside: {
      avatar::avatarInst_s* block = strategy->_now.target;
      if (block != nullptr) {
        if (block->_pinata.isMature != 0) {
          entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateFinished);
          return;
        }
        if (strategy->_build.waitingForDoorToClose != 0) {
          if (AskIsOpen(block) == 0) {
            support::supportPinataMsg_Send_TurnOn(strategy->_now.target);
            strategy->_build.waitingForDoorToClose = 0;
            return;
          }
        }
      }
      entityStrategyPinataAnimalHomeAtHomeTickX(strategy);
      return;
    }
    case kSubStateComeOut:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) == 0) {
        return;
      }
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHide, 1);
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHideToo, 1);
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateClickFingers);
      return;
    case kSubStateLeave:
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
      return;
    case kSubStateClickFingers: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (AskIsOpen(strategy->_now.target) != 0) {
        return;
      }
      AddTransitionGoal(mind, kTransitionClickFingers);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateCelebrate);
      return;
    }
    case kSubStateUnreachable:
      support::supportPinataMsg_Send_BuilderHBUnreachable();
      return;
    case kSubStateCelebrate:
      if (!GoalListEmpty(mind)) {
        return;
      }
      game::gameEventSendCharacterFromTable(static_cast<uint32_t>(actor->_pinata.tag), kCharacterBuilder, strategy->_now.target, nullptr, nullptr, 1);
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatBuiltFirstHouse, GardenPlayer()) != 0 && strategy->_now.target->_pinata.tag == kTagFirstHouseBlock) {
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatBuiltFirstHouseDone, 1);
      }
      DoSomething(strategy);
      return;
    default:
      if (entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy) == 0) {
        return;
      }
      if (strategy->subState == kHomeSubStateLeft) {
        DoSomething(strategy);
      }
      return;
  }
}
DETIP_NATIVE(sub_824422D0, entityStrategyPinataAnimalIdBuildTick);

// entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, subState): leaving the scout (127) lets the mind cross
// reluctant surfaces again. Going inside (6) hides the builder in the block, which is to be switched on (75); at the
// block (47) the builder loses his hiding abilities and the home visit is set up on the block, its entrance reserved;
// the start (91) heads for the block (3); a finished block (95) ends the home visit (83). The scout (127) looks around
// a safe spot in front of the block, or on water reports the block unreachable once (151); the give up (40) and the
// finger click (140) face the block.
void entityStrategyPinataAnimalIdBuild_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (strategy->subState == static_cast<int32_t>(kSubStateScout)) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 1);
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateStart:
      if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, strategy->_now.target, 0, 0, 1.0f) != 0) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateWalkToBlock);
      }
      return;
    case kSubStateAtBlock: {
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHide, 0);
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHideToo, 0);
      avatar::avatarInst_s* self = Actor(strategy);
      avatar::avatarInst_s* block = strategy->_now.target;
      scene::scenePinataTargetWorkspace_s* group = scene::scenePinataGetTargetGroups(app::appSceneGetPinata(self->scene));
      entityStrategyPinataAnimalHome_s& home = strategy->_home;
      home.requiredBeds = 0;
      home.hasEntered = 0;
      home.canKickEntryTargetUsers = 0;
      home.highPriority = 0;
      home.target = block;
      AnimalBody(self)->pinataBody.urgency = 1.0f;
      home.walkToFreeSpaceOnExit = 0;
      if (support::supportPinataTagIsGardenFamilyHelper(self->_pinata.tag) != 0) {
        home.walkToFreeSpaceOnExit = 0;
      }
      ds::dsHandleUnit_s* entrance = home.handle;
      if (entrance == nullptr || entrance->object == nullptr) {
        if (entrance != nullptr) {
          ds::dsHandleUnit_s* handle = home.handle;
          ds::dsHandleCompare(group->handleWorkspace, &handle);
          home.handle = handle;
        }
        Ptr<ds::dsHandleUnit_s> target = meGetAndReserveHomeTarget(strategy, home.target, 1);
        if (target != nullptr) {
          scene::scenePinataTargetGroupHandleCopy(group, &target, &home.handle);
        }
      }
      meApproachOrLoiter(strategy);
      return;
    }
    case kSubStateGoInside:
      BodyFlag(body, kBodyHidden) = 0;
      AddTransitionGoal(mind, kTransitionHidden);
      reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->memoryHome = strategy->_now.target;
      strategy->_home.target = strategy->_now.target;
      strategy->subState = kSubStateInside;
      strategy->_build.waitingForDoorToClose = 1;
      return;
    case kSubStateFinished:
      strategy->_home.target = strategy->_now.target;
      entityStrategyPinataAnimalHome_meSetSubState(strategy, kHomeSubStateFinished);
      return;
    case kSubStateGiveUp: {
      actor::actorMindGoalListClear(mind);
      avatar::avatarInst_s* block = strategy->_now.target;
      if (block != nullptr) {
        ml::mlVec pos;
        avatar::avatarPosGet(block, &pos);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      }
      AddTransitionGoal(mind, kTransitionDisappoint);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
    case kSubStateScout: {
      if (BodyFlag(actor, kBodyInWater) != 0) {
        if (BodyFlag(actor, kBodyHidden) != 0) {
          entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateUnreachable);
          support::supportPinataMsg_Send_BuilderHBUnreachable();
          return;
        }
        const uint32_t tag = static_cast<uint32_t>(actor->_pinata.tag);
        game::gameEventSendCharacterFromTable(tag, kCharacterUnreachable, actor, nullptr, nullptr, 1);
        game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, static_cast<uint32_t>(actor->_pinata.tag), kCharacterUnreachable, actor, 0, 0);
        app::appScene_s* garden = garden::gardenMainGetScene(garden::gardenMainGetGarden());
        obj::objMsg_s msg;
        obj::objMsgInit(&msg, kMsgBuilderUnreachableToo);
        for (ds::dsLinkedListNode_s* node = scene::sceneGetFirstListenerNode(garden); node != nullptr;) {
          obj::objInst_s* listener = scene::sceneListenerFromNode(node);
          node = node->nextPtr;
          actor::SendMsg(listener, &msg);
        }
        ui::uiSystemMessageHandler(&msg);
        BodyFlag(body, kBodyHidden) = 1;
        if (TryToDo(strategy, kStrategyIdUnreachable) == 0) {
          DoSomething(strategy);
        }
        return;
      }
      actor::actorBodyInst_s* scoutBody = ActorBody(Actor(strategy));
      const float reach = scoutBody->actor->scale.z * scoutBody->radius * 2.0f;
      ml::mlVec pos;
      if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, strategy->_now.target, 1, 0, 0.0f, reach) != 0) {
        const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
        entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
        scout.blockageCriteria = 0;
        scout.urgency = 1.0f;
        scout.mode = 0;
        scout.attemptsRemaining = static_cast<int32_t>(strategy->_table.aggressionScouts[aggression]);
        scout.destinationWp = pos;
        if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
          return;
        }
      }
      entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
      return;
    }
    case kSubStateClickFingers: {
      avatar::avatarInst_s* block = strategy->_now.target;
      if (block == nullptr) {
        entityStrategyPinataAnimalIdBuild_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(block, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82442C38, entityStrategyPinataAnimalIdBuild_meSetSubState);

}  // namespace detip::native::entity
