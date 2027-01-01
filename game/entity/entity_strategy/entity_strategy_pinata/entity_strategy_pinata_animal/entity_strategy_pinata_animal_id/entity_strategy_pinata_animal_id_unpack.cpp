// entity_strategy_pinata_animal_id_unpack, native: a newly arrived animal unpacks, with the coin turning and toy pod
// slots the linker placed here (both retail only strategies).

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/generator2/generator2.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kMsgQueryCoins = 452;    // answered at +4: the coins the actor would turn into (f32)
constexpr uint32_t kBodyResident = 1053;    // u8
constexpr uint32_t kBodyFlies = 1062;       // u8
constexpr int32_t kGardenRegionGarden = 3;
constexpr int32_t kStrategyToyPod = 1104;
constexpr int32_t kStrategyToyPodInterrupted = 1229;
constexpr int32_t kStrategyToyPodNext = 1212;
constexpr int32_t kStrategyAfterUnpack = 1215;
constexpr uint32_t kStrategyTurnAnimalIntoCoins = 1226;
constexpr float kToyPodBlockTime = 10.0f;   // 0x8210A9F4
constexpr float kMoneyTime = 10.0f;         // 0x8210A9F4
constexpr float kPlayTime = 30.0f;          // 0x820E74F4
constexpr uint32_t kInterruptMask = 0x10040000;
constexpr uint32_t kPropsKeepPacked = 0x8;  // the juice's properties: the animal does not unpack
constexpr uint32_t kCharacterTable = 383;   // the game event of a new species' first visit: character 383, line 120
constexpr uint32_t kCharacterLine = 120;
constexpr uint32_t kStatVisits = 2;
constexpr int32_t kToyPodClass = 42;

// The sub states.
constexpr uint32_t kStateWalk = 3;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateInterrupted = 48;
constexpr uint32_t kStateUse = 89;
constexpr uint32_t kStateToyPod = 91;
constexpr uint32_t kStateMakeCoins = 91;
constexpr uint32_t kStateCoinsWait = 151;
constexpr uint32_t kStatePlay = 151;

// The classes meFindClose looks among for a toy pod (the flags at 0x820DA098: attribute 0x800, in the garden).
constexpr scene::scenePinataSearchFlags_s kToyPodSearch = {0x800, scene::kSearchLocationGarden, 0};

// objMsg_e 452: what the actor would turn into, answered at +4.
struct entityMsgQueryCoins_s {
  obj::objMsg_s header;
  float coins;  // +0x04
};

}  // namespace

// entityStrategyPinataAnimalIdTurnSelfIntoCoinsCanDo(strategy): 1 for a normal avatar (tag class 0), else 0.
float entityStrategyPinataAnimalIdTurnSelfIntoCoinsCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tagClass == 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8249F340, entityStrategyPinataAnimalIdTurnSelfIntoCoinsCanDo);

// entityStrategyPinataAnimalIdTurnSelfIntoCoinsIntendToDo(strategy): 1 when the actor would turn into some coins (a
// NaN answer counts), else 0.
float entityStrategyPinataAnimalIdTurnSelfIntoCoinsIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMsgQueryCoins_s msg;
  obj::objMsgInit(&msg.header, kMsgQueryCoins);
  SendToAvatar(actor, &msg.header);
  return !(msg.coins <= 0.0f) ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8249F368, entityStrategyPinataAnimalIdTurnSelfIntoCoinsIntendToDo);

// entityStrategyPinataAnimalIdUnpackInit(strategy): the goals cleared and what the actor brought unpacked (its
// deflect's surface mask moved to its backup).
void entityStrategyPinataAnimalIdUnpackInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindGoalListClear(MindThroughBody(actor));
  actor->_deflect.backupSurfaceMask = actor->_deflect.surfaceMask;
  actor->_deflect.surfaceMask = 0;
}
DETIP_NATIVE(sub_8249F478, entityStrategyPinataAnimalIdUnpackInit);

// entityStrategyPinataAnimalIdUseToyPodCanDo(strategy): 1 for a resident in the garden when the pod was asked for (the
// next target's when is 1) or it can still find paths, else 0.
float entityStrategyPinataAnimalIdUseToyPodCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (PinataBodyFlag(actor, kBodyResident) != 0 && support::supportPinataAvatarGetGardenRegionAtPosition(actor) == kGardenRegionGarden) {
    if (strategy->_next.when == 1 || support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) == 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8249F608, entityStrategyPinataAnimalIdUseToyPodCanDo);

// entityStrategyPinataAnimalIdUseToyPodInit(strategy): the toy pod strategy blocked for 10 seconds, the pod state.
void entityStrategyPinataAnimalIdUseToyPodInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyToyPod, kToyPodBlockTime);
  strategy->subState = static_cast<int32_t>(kStateToyPod);
}
DETIP_NATIVE(sub_8249F780, entityStrategyPinataAnimalIdUseToyPodInit);

// entityStrategyPinataAnimalIdUseToyPodRelease(strategy): the pod free again, sub state cleared.
void entityStrategyPinataAnimalIdUseToyPodRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* pod = strategy->_useToyPod.pod;
  if (pod != nullptr) {
    ToyOf(pod)->data.pod.user = nullptr;
  }
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8249F7C0, entityStrategyPinataAnimalIdUseToyPodRelease);

// entityStrategyPinataAnimalIdUseToyPodExitInterrupted(strategy): strategy 1229 blocked for 10 seconds, sub state 48.
void entityStrategyPinataAnimalIdUseToyPodExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyToyPodInterrupted, kToyPodBlockTime);
  strategy->subState = static_cast<int32_t>(kStateInterrupted);
}
DETIP_NATIVE(sub_8249F7E8, entityStrategyPinataAnimalIdUseToyPodExitInterrupted);

// entityStrategyPinataAnimalIdTurnAnimalIntoCoins_meSetSubState(strategy, state) (retail only, name proposed): the
// animal stands and plays its make coins transition, then waits as long as the strategy's parameters say.
void entityStrategyPinataAnimalIdTurnAnimalIntoCoins_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(state);
  if (state == kStateMakeCoins) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddTransitionGoal(mind, kTransitionMakeCoins);
    mind = MindThroughBody(Actor(strategy));
    strategy->subState = static_cast<int32_t>(kStateCoinsWait);
  } else if (state != kStateCoinsWait) {
    return;
  }
  const auto* params = reinterpret_cast<const entityStrategyPinataAnimalIdTurnAnimalIntoCoinsParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyTurnAnimalIntoCoins));
  const float wait = params->coinsWait;
  AddWaitGoal(mind, wait, wait);
}
DETIP_NATIVE(sub_8249F260, entityStrategyPinataAnimalIdTurnAnimalIntoCoins_meSetSubState);

// entityStrategyPinataAnimalIdUnpackTick(strategy): unless its juice keeps it packed, an animal unpacks: its journal
// entry is unlocked, and a rested one of a species with its default name that is new to the garden makes the
// generator remember the visit (with the first visit's game event, outside just for fun mode, and sent to the other
// boxes by the host); then the visit is counted and announced, and the animal moves on.
void entityStrategyPinataAnimalIdUnpackTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceOf(actor)->props & kPropsKeepPacked) != 0) {
    return;
  }
  const int32_t tag = actor->_pinata.tag;
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  if (support::supportPinataTag_meIsDefaultName(tag) != 0) {
    if (IsRested(actor)) {
      generator2::generator2Generator_s* generator = app::appSceneGetGenerator(AvatarScene(actor));
      if (generator2::generator2GeneratorGetSpeciesHasVisited(generator, tag) == 0) {
        if (player::playerInstGetJustForFunFlag() == 0) {
          game::gameEventSendCharacterFromTable(kCharacterTable, kCharacterLine, actor, nullptr, actor, 1);
        }
        generator2::generator2GeneratorSetAnimalHasVisited(generator, actor);
        if (live::liveSessionInstIsHosting(0) != 0) {
          game_event::gameEventNetSyncSendCharacterEvent(0xFFFFFFFFu, kCharacterTable, kCharacterLine, actor, nullptr, actor);
        }
      }
      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatVisits, tag, 1);
      ui::uiGameAvatarNewVisitTest(actor);
    }
  }
  entityStrategyPinataSelectorTryToDo(strategy, kStrategyAfterUnpack, &strategy->_selector);
}
DETIP_NATIVE(sub_8249F4E0, entityStrategyPinataAnimalIdUnpackTick);

// entityStrategyPinataAnimalIdUseToyPodIntendToDo(strategy): 1 for a toy pod nobody uses: the one offered (taken), else
// a free one meFindClose finds in the scene. The pod is kept, and whether the player directed the animal there (a
// directed command is under way).
float entityStrategyPinataAnimalIdUseToyPodIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* pod = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (pod == nullptr) {
    avatar::avatarInst_s* actor = Actor(strategy);
    const int32_t podClass = kToyPodClass;
    pod = scene::meFindClose(AvatarScene(actor), actor, nullptr, 0, scene::meMatchPinataClass, &podClass, &kToyPodSearch, 0, 0.0f, nullptr, 0, meIsFreeToyPod, nullptr, nullptr);
    if (pod == nullptr) {
      return 0.0f;
    }
  }
  if (ToyOf(pod)->data.pod.user.get() != nullptr) {
    return 0.0f;
  }
  strategy->_useToyPod.pod = pod;
  strategy->_useToyPod.wasDirected = strategy->_directed.current.isSet != 0 ? 1u : 0u;
  return 1.0f;
}
DETIP_NATIVE(sub_8249F690, entityStrategyPinataAnimalIdUseToyPodIntendToDo);

// entityStrategyPinataAnimalIdTurnSelfIntoCoinsInit(strategy) (retail only): sub state 91; the animal stands, money of
// its value is made where it is (for 10 seconds), and unless it is already going it leaves the scene with everything
// attached to it.
void entityStrategyPinataAnimalIdTurnSelfIntoCoinsInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(kStateMakeCoins);
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  app::appScene_s* scene = AvatarScene(actor);
  const int32_t value = support::supportPinataMsg_Send_CalculateValue(actor, 0, 0);
  support::supportPinataBootyCreateMoneyAtPos(scene, &pos, static_cast<uint32_t>(value), kMoneyTime);
  scene::sceneAvatarRemoveInstX(actor);
}
DETIP_NATIVE(sub_8249F3D0, entityStrategyPinataAnimalIdTurnSelfIntoCoinsInit);

// entityStrategyPinataAnimalIdUseToyPodTick(strategy): an interruption not directed by the player tries 1212, else (or
// outside the garden unless the body flies) the toy pod strategy is blocked for 10 seconds and the animal picks
// something else. The pod is checked and looked at while walking (3) and using it (89, 151): 3 walks to it (another user
// ends it: 43) and uses it once there; 89 turns it on once the goals ran out and plays for 30 seconds (151), which ends
// it (43); 91 starts the walk; 43 ends the strategy as an interruption would.
void entityStrategyPinataAnimalIdUseToyPodTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* pod = strategy->_useToyPod.pod;
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const auto giveUp = [strategy] {
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyToyPodInterrupted, kToyPodBlockTime);
    DoSomething(strategy);
  };
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask) != 0 && strategy->_useToyPod.wasDirected == 0) {
    if (entityStrategyPinataSelectorTryToDo(strategy, kStrategyToyPodNext, &strategy->_selector) == 0) {
      giveUp();
    }
    return;
  }
  if (PinataBodyFlag(body, kBodyFlies) == 0 && support::supportPinataAvatarGetGardenRegionAtPosition(actor) != kGardenRegionGarden) {
    giveUp();
    return;
  }
  entityStrategyPinataAnimalIdUseToyPodCheckPod(strategy);
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  if (subState == kStateWalk || subState == kStateUse || subState == kStatePlay) {
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_useToyPod.pod);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateWalk: {
      uint32_t reached = 0;
      if (ToyOf(pod)->data.pod.user.get() != nullptr) {
        strategy->subState = static_cast<int32_t>(kStateDone);
        return;
      }
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      const int32_t there = static_cast<int32_t>(reached);
      if (moved != 0 && there != 0) {
        entityStrategyPinataAnimalIdUseToyPod_meSetSubState(strategy, kStateUse);
        return;
      }
      // Retail quirk: a walk still under way with nothing reached ends the strategy too.
      if (moved != 0 || there == 0) {
        strategy->subState = static_cast<int32_t>(kStateDone);
      }
      return;
    }
    case kStateDone:
      giveUp();
      return;
    case kStateUse: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      support::supportPinataMsg_Send_TurnOn(pod);
      actor::actorMindInst_s* playMind = ActorMind(Actor(strategy));
      strategy->subState = static_cast<int32_t>(kStatePlay);
      actor::actorMindGoalListClear(playMind);
      AddWaitGoal(playMind, kPlayTime, kPlayTime);
      return;
    }
    case kStateToyPod:
      entityStrategyPinataAnimalIdUseToyPod_meSetSubState(strategy, kStateWalk);
      return;
    case kStatePlay:
      if (GoalListEmpty(mind)) {
        strategy->subState = static_cast<int32_t>(kStateDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249F828, entityStrategyPinataAnimalIdUseToyPodTick);

}  // namespace detip::native::entity
