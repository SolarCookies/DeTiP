// entity_scenecontrol_pinata_builder, native: the pinata builder scene controller. Fergy Fudgehog is called from the
// shop when a house is to be built, is shown by a spawn hub, walks to the house and builds it, naps, reacts to what
// hits the house and gives up when it is gone.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

constexpr int32_t kTagBuilder = 401;       // Fergy Fudgehog: his tag, entry point and character
constexpr uint32_t kServiceBuilder = 4;    // his service in the shop
constexpr int32_t kJournalBuilder = 1834;
constexpr int32_t kKindHouse = 19;         // the tag class of a house

// The strategy states and selector entries.
constexpr uint32_t kStrategyFree = 1141;
constexpr int32_t kStrategyBuild = 1120;
constexpr int32_t kStrategyGoToHouse = 1059;
constexpr int32_t kStrategyBuilding = 1136;
constexpr int32_t kStateGoHome = 1096;
constexpr int32_t kStateNap = 1212;
constexpr int32_t kStateWaitA = 1083;
constexpr int32_t kStateWaitB = 1132;

// The events of his character (meSendEvent).
constexpr uint32_t kEventHouseDestroyed = 28;  // also: no house to build
constexpr uint32_t kEventSmashWait = 29;
constexpr uint32_t kEventCancelled = 30;

constexpr uint32_t kMsgHouseHit = 455;
constexpr uint32_t kMsgCancelled = 606;
constexpr uint32_t kMsgNap = 607;
constexpr uint32_t kMsgBuildHouse = 680;
constexpr uint32_t kAbilityBuild = 10;
constexpr uint32_t kBodyStateBuilder = 59;  // the body's initial state when he is made, and the state he builds in
constexpr float kSecondsPerMinute = 60.0f;  // 0x821611C0

constexpr InterruptMask kInterruptsOwn = {0x1FFFFFFFu, 0x200007FFu};  // 0x820E73F0: the interrupts he takes while he is the controller's

// The garden's builder controller.
entitySceneControlPinataBuilderInst_s* GardenBuilder(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetBuilderController(garden);
}

// A block of the house list as the house it holds.
Ptr<avatar::avatarInst_s>* HouseBlock(void* block) {
  return static_cast<Ptr<avatar::avatarInst_s>*>(block);
}

// Whether the builder has no house to build.
bool NoHouses(const entitySceneControlPinataBuilderInst_s* inst) {
  return inst->housesToBuildList.top.get() == inst->housesToBuildList.base.get();
}

// The builder's strategy, null without a builder.
entityStrategyPinataAnimalInst_s* BuilderStrategy(entitySceneControlPinataBuilderInst_s* inst) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  return builder != nullptr ? AnimalStrategy(builder) : nullptr;
}

// The first house of a builder controller's build list, null when the list is empty.
avatar::avatarInst_s* FirstHouse(entitySceneControlPinataBuilderInst_s* inst) {
  if (NoHouses(inst)) {
    return nullptr;
  }
  return *HouseBlock(inst->housesToBuildList.base);
}

// While the builder is the controller's own, his strategy takes the controller's interrupts.
void HandleOwnInterrupts(entitySceneControlPinataBuilderInst_s* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(inst->builderActor);
  if (IsController(strategy, &inst->base)) {
    HandleInterrupts(strategy, kInterruptsOwn);
  }
}

// The builder's strategy set to a strategy: at once when his actor is in a scene, else as the initial one.
void SetStrategyNowOrInitially(entityStrategyPinataAnimalInst_s* strategy, uint32_t strategyId) {
  actor::actorStrategyInst_s* const actorStrategy = AsActorStrategy(strategy);
  if (actorStrategy->actor->scene.get() != nullptr) {
    actor::actorStrategyInstSetStrategyId(actorStrategy, strategyId);
  } else {
    actorStrategy->initialStrategyId = strategyId;
  }
}

void meShowBuilder(entitySceneControlPinataBuilderInst_s* inst);
void meGoBackToBuilding(entitySceneControlPinataBuilderInst_s* inst);
void meSendEvent(uint32_t key, uint32_t line, avatar::avatarInst_s* avatar);
void meHandleAvatarRemovalOrSmashing(entitySceneControlPinataBuilderInst_s* inst, avatar::avatarInst_s* avatar);
void meReactToHouseDestroyed(entitySceneControlPinataBuilderInst_s* inst, avatar::avatarInst_s* house);
void meInitBuilderSpeechbank(avatar::avatarInst_s* avatar);

// The away sub state entered: a builder is the controller's for a moment, set free (1141) and removed; his service is
// no longer in use.
void SendBuilderAway(entitySceneControlPinataBuilderInst_s* inst) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  entityStrategyPinataAnimalInst_s* const strategy = BuilderStrategy(inst);
  inst->state = kBuilderAway;
  if (builder != nullptr) {
    entity::entityStrategyPinataAnimalControllerSet(strategy, ControllerObject(&inst->base));
    AsActorStrategy(strategy)->initialStrategyId = kStrategyFree;
    HandleOwnInterrupts(inst);
  }
  avatar::avatarInst_s* const current = inst->builderActor;
  if (current != nullptr) {
    RemoveAvatar(current);
    inst->builderActor = nullptr;
  }
  support::supportPinataServiceSetServiceInUse(0, kServiceBuilder, 0xFFFFFFFEu);
}

// The builder let go and shown by the garden, set to build (approach garden mode 3, strategy 1120).
void ShowBuilderToBuild(entitySceneControlPinataBuilderInst_s* inst) {
  entityStrategyPinataAnimalInst_s* const strategy = BuilderStrategy(inst);
  entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  entity::entityStrategyPinataAnimalSetApproachGardenMode(strategy, 3);
  AsActorStrategy(strategy)->initialStrategyId = kStrategyBuild;
  meShowBuilder(inst);
  SelectorTryToDo(strategy, kStrategyBuild);
}

// The builder gives up: his building flag cleared and his going home flag set, his home walk fails and he picks
// something to do. Retail quirk: the body is read without a null test of the builder. The original hands
// entityStrategyPinataAnimalHomeStrategyChanged what entityStrategyPinataAnimalHomeFailX left in r3; that function
// returns nothing, and every other caller hands it the strategy, as here.
void GiveUpBuilding(entitySceneControlPinataBuilderInst_s* inst) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  entityStrategyPinataAnimalInst_s* const strategy = builder != nullptr ? AnimalStrategy(builder) : nullptr;
  BodyFlag(BodyOf(builder), kBodyBuilding) = 0;
  BodyFlag(BodyOf(inst->builderActor), kBodyGoingHome) = 1;
  entity::entityStrategyPinataAnimalHomeFailX(strategy);
  entity::entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  entity::entityStrategyPinataAnimalSelectorTryToDo(inst);
}

// The builder turns to face `pos`, waits until he stands (a flag goal), and plays `transition`.
void TurnAndReact(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const char* transition) {
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(MindOf(avatar), pos, 0);
  AddWaitForStandingGoal(MindOf(avatar));
  AddTransitionGoal(MindOf(avatar), transition);
}

// meGetSize(sizeInfo): an instance is 1464 bytes on the guest, its parameters 984.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataBuilderInst_s, entitySceneControlPinataBuilderParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823A8E30, meGetSize);

// meInstDestruct(inst): the builder's bundles freed and his house list destructed.
void meInstDestruct(entitySceneControlPinataBuilderInst_s* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  ds::dsList2Destruct(&inst->housesToBuildList);
}
DETIP_NATIVE(sub_823A9378, meInstDestruct);

// meGoBackToBuilding(inst): once the builder (not already in state 1136) has walked back and has no goals left, his
// body's anim postfix is let go, he gives up his controller and the controller moves to sub state 3.
void meGoBackToBuilding(entitySceneControlPinataBuilderInst_s* inst) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(builder);
  actor::actorMindInst_s* const mind = MindOf(builder);
  if (StrategyId(strategy) == kStrategyBuilding) {
    return;
  }
  uint32_t reached = 0;
  if (entity::entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  if (!MindHasNoGoals(mind)) {
    return;
  }
  BodyOf(inst->builderActor)->_anim.animPostfixSet = 0;
  entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderGoToHouse);
}
DETIP_NATIVE(sub_823AA920, meGoBackToBuilding);

// meSendEvent(key, line, avatar): the builder's character line, said here when the user of the key is local, else
// sent through the net sync to that user's box.
void meSendEvent(uint32_t key, uint32_t line, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kEventBuilder = 401;
  if (live::liveSessionInstIsUserLocal(0, key) != 0) {
    game::gameEventSendCharacterFromTable(kEventBuilder, line, avatar, nullptr, nullptr, 1);
  } else {
    game_event::gameEventNetSyncSendCharacterEvent(key, kEventBuilder, line, avatar, static_cast<avatar::avatarInst_s*>(nullptr), static_cast<avatar::avatarInst_s*>(nullptr));
  }
}
DETIP_NATIVE(sub_823AAB28, meSendEvent);

// meHandleAvatarRemovalOrSmashing(inst, avatar): a house (tag class 19) gone takes its entries out of the build list
// and the builder reacts. Retail quirk: the reaction gets the entry that moved into the removed one's place, and the
// walk steps on past it.
void meHandleAvatarRemovalOrSmashing(entitySceneControlPinataBuilderInst_s* inst, avatar::avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) != kKindHouse) {
    return;
  }
  ds::dsList2_s* const list = &inst->housesToBuildList;
  for (uint8_t* entry = list->base; entry < list->top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (HouseBlock(entry)->get() != avatar) {
      continue;
    }
    List2RemoveBlock(list, entry);
    meReactToHouseDestroyed(inst, *HouseBlock(entry));
  }
}
DETIP_NATIVE(sub_823AA5E8, meHandleAvatarRemovalOrSmashing);

// meReactToHouseDestroyed(inst, house): the builder lets go of its work (its body's anim postfix cleared, no
// controller); his mind's trapped test counts once more when it was off; a house destroyed while he was building it is
// reported (event 28); he stands and gets an ear ache, gives up and picks something to do (state 6).
void meReactToHouseDestroyed(entitySceneControlPinataBuilderInst_s* inst, avatar::avatarInst_s* house) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  if (builder == nullptr) {
    return;
  }
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(builder);
  actor::actorBodyInst_s* const body = BodyOf(builder);
  actor::actorMindInst_s* const mind = MindOf(builder);
  actor::actorMindInst_s* const owner = MindOf(AsActorStrategy(strategy)->actor);
  body->_anim.animPostfixSet = 0;
  entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
  int32_t* const enabled = entity::entityMindPinataAnimalGetTrappedEnabledCount(owner);
  if (*enabled <= 0) {
    ++*enabled;
  }
  if (house != nullptr && entity::entityAvatarPinataHomeGetDoorTimerWord(house) == 0 && inst->playerCancelledJob != 0) {
    meSendEvent(inst->key, kEventHouseDestroyed, nullptr);
  }
  AddTransitionGoal(mind, "supportPinataActorStateTransition_Stand");
  AddTransitionGoal(mind, "supportPinataActorStateTransition_EarAche");
  GiveUpBuilding(inst);
  inst->state = kBuilderGiveUp;
}
DETIP_NATIVE(sub_823AA998, meReactToHouseDestroyed);

// meInstConstruct(inst, params, isSerialising): the builder controller (every time, serialising or not; the original
// does not look at isSerialising): no builder, an empty build list, the six names of his lines, his nap and smash
// times (the params' minutes in seconds), the job not cancelled, his load unit reset; then he is sent away (sub state
// 1). 1.
int32_t meInstConstruct(entitySceneControlPinataBuilderInst_s* inst, const entitySceneControlPinataBuilderParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->builderActor = nullptr;
  ds::dsList2ConstructX(&inst->housesToBuildList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 10, 0);
  for (uint32_t i = 0; i < 3; ++i) {
    CopyName(inst->hitPhrases[i].text, params->hitPhrases[i].text);
  }
  for (uint32_t i = 0; i < 3; ++i) {
    CopyName(inst->waterPhrases[i].text, params->waterPhrases[i].text);
  }
  inst->fortyWinksSeconds = params->fortyWinksMinutes * kSecondsPerMinute;
  inst->playerCancelledJob = 1;
  inst->smashHBSeconds = params->smashHBMinutes * kSecondsPerMinute;
  inst->smashHBTimer = 0.0f;
  asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
  SendBuilderAway(inst);
  inst->state = kBuilderAway;
  return 1;
}
DETIP_NATIVE(sub_823A91E0, meInstConstruct);

// entitySceneControlPinataBuilder_meInstMessage(inst, msg): 128 a user's call cancelled (the key becomes this box's
// user's), 160 an avatar gone (the builder himself, or a house of the list), 163 the scene begins (he is the garden's
// builder, sent away), 173 his service freed or taken, 253 he arrived (his lines; a spawned builder hides and is shown
// to build), 316 and 317 a house gone, 455 his house hit while he walks to it (the impact kept, he builds), 606 the
// job cancelled (the house turned off, he gives up), 607 a nap, 680 a house to build (on the list, ability 10 off, the
// smash wait reset), 681 a call from the shop (with houses to build he loads, for the caller's key). Then the scene
// controller's own handler.
void entitySceneControlPinataBuilder_meInstMessage(entitySceneControlPinataBuilderInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgCallCancelled: {
      const auto* cancelled = AsMsg<entityScenePinataHelperMsgCallCancelled_s>(msg);
      if (cancelled->stays == 0 && cancelled->key == inst->key) {
        inst->key = static_cast<uint8_t>(LocalSessionKey());
      }
      break;
    }
    case kHelperMsgAvatarRemoved: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->builderActor.get() == avatar) {
        inst->builderActor = nullptr;
      } else {
        meHandleAvatarRemovalOrSmashing(inst, avatar);
      }
      break;
    }
    case kHelperMsgSceneBegin:
      *garden::gardenMainGetBuilderController(ControllerGarden(&inst->base)) = inst;
      entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderAway);
      break;
    case kHelperMsgServiceToggle:
      if (inst->state == kBuilderAway) {
        support::supportPinataServiceSetServiceInUse(0, kServiceBuilder, 0xFFFFFFFEu);
      } else {
        support::supportPinataServiceSetServiceInUse(1, kServiceBuilder, 4);
      }
      inst->key = static_cast<uint8_t>(LocalSessionKey());
      break;
    case kHelperMsgArrived:
      meInitBuilderSpeechbank(inst->builderActor);
      if (inst->state != kBuilderSpawned) {
        break;
      }
      AddTransitionGoal(MindOf(inst->builderActor), "supportPinataActorStateTransition_Hidden");
      ShowBuilderToBuild(inst);
      inst->playerCancelledJob = 1;
      inst->state = kBuilderShow;
      break;
    case kHelperMsgAvatarGone:
    case kHelperMsgAvatarGoneToo:
      meHandleAvatarRemovalOrSmashing(inst, AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgHouseHit: {
      const uint32_t impact = AsMsg<entitySceneControlPinataBuilderMsgHouseHit_s>(msg)->impactType;
      const bool reacts = impact >= 1 && impact <= 9 && impact != 7;
      if (reacts && inst->state == kBuilderGoToHouse && static_cast<int32_t>(BodyOf(inst->builderActor)->_state.id) == static_cast<int32_t>(kBodyStateBuilder)) {
        inst->impactType = static_cast<int32_t>(impact);
        entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderBuild);
      }
      break;
    }
    case kMsgCancelled: {
      meSendEvent(inst->key, kEventCancelled, nullptr);
      avatar::avatarInst_s* const house = FirstHouse(GardenBuilder(ControllerGarden(&inst->base)));
      if (house != nullptr) {
        support::supportPinataMsg_Send_TurnOff(house);
      }
      inst->playerCancelledJob = 0;
      GiveUpBuilding(inst);
      inst->state = kBuilderGiveUp;
      break;
    }
    case kMsgNap:
      inst->fortyWinksTimer = inst->fortyWinksSeconds;
      inst->state = kBuilderNap;
      break;
    case kMsgBuildHouse: {
      avatar::avatarInst_s* const house = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      *HouseBlock(ds::dsList2Insert(&inst->housesToBuildList)) = house;
      support::supportPinataMsg_Send_AbilityModify(house, kAbilityBuild, 0);
      inst->smashHBTimer = 0.0f;
      break;
    }
    case kHelperMsgShopCall: {
      auto* const call = AsMsg<entityScenePinataHelperMsgShopCall_s>(msg);
      if (call->service != static_cast<int32_t>(kServiceBuilder) || NoHouses(inst)) {
        break;
      }
      LoadHelperBundles(kTagBuilder, &inst->bundles.unit, 1);
      inst->state = kBuilderLoading;
      support::supportPinataMsg_Send_JournalEntryUnlock(kJournalBuilder);
      inst->key = call->key;
      if (inst->state == kBuilderLoading) {
        call->coming = 1;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823A93B0, entitySceneControlPinataBuilder_meInstMessage);

// The loading sub state: once his bundles are in, the builder is spawned by the greasy spoon, made the controller's own
// and not a resident, his body's initial state set to 59, and the controller moves to the spawned sub state.
void TickLoading(entitySceneControlPinataBuilderInst_s* inst, app::appScene_s* scene) {
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) == 0) {
    return;
  }
  const ml::mlVec pos{kHelperSpawnX, kHelperSpawnY, kHelperSpawnZ};
  avatar::avatarInst_s* const builder = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &kZeroRot, kTagBuilder, 0u, 0, 1.0f, 1.0f);
  inst->builderActor = builder;
  SetJuiceController(builder, &inst->base);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  support::supportPinataMsg_Send_SetResident(inst->builderActor, 0, 1);
  BodyOf(inst->builderActor)->_state.initialStateId = kBodyStateBuilder;
  inst->state = kBuilderSpawned;
}

// The go to house sub state: with no house left he gives up; else, once the house is grown (its isMature), the smash
// wait starts (its first tick) or counts down, and running out is reported (event 29).
void TickGoToHouse(entitySceneControlPinataBuilderInst_s* inst, garden::gardenMain_s* garden) {
  avatar::avatarInst_s* const house = FirstHouse(GardenBuilder(garden));
  if (house == nullptr) {
    GiveUpBuilding(inst);
    inst->state = kBuilderGiveUp;
    return;
  }
  if (house->_pinata.isMature == 0) {
    return;
  }
  if (inst->smashHBTimer == 0.0f) {
    inst->smashHBTimer = inst->smashHBSeconds;
    return;
  }
  if (CountDown(&inst->base, &inst->smashHBTimer) != 0) {
    meSendEvent(inst->key, kEventSmashWait, house);
  }
}

// The build sub state: with a house he goes back to building it, else he reacts as to a destroyed house.
void TickBuild(entitySceneControlPinataBuilderInst_s* inst, garden::gardenMain_s* garden) {
  if (FirstHouse(GardenBuilder(garden)) != nullptr) {
    meGoBackToBuilding(inst);
  } else {
    meReactToHouseDestroyed(inst, nullptr);
  }
}

// entitySceneControlPinataBuilder_meInstTick(inst): while the garden has a builder, his own interrupts are handled. The
// sub state ticks: he loads and spawns (0), is shown (2: with no house he gives up, event 28; else once his body says
// he came out he goes to the house), waits by the house (3), builds (4), naps (5: in states 1083 and 1132 he waits,
// outside 1212 he goes back to the house, else after the nap he builds) and gives up (6: until he goes home). Then the
// clock and the net sync.
void entitySceneControlPinataBuilder_meInstTick(entitySceneControlPinataBuilderInst_s* inst) {
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  avatar::avatarInst_s* const gardenBuilder = GardenBuilder(garden)->builderActor;
  if (gardenBuilder != nullptr) {
    HandleOwnInterrupts(inst);
  }
  switch (inst->state) {
    case kBuilderLoading:
      TickLoading(inst, scene);
      break;
    case kBuilderShow:
      if (NoHouses(inst)) {
        meSendEvent(inst->key, kEventHouseDestroyed, nullptr);
        GiveUpBuilding(inst);
        inst->state = kBuilderGiveUp;
      } else if (BodyFlag(BodyOf(gardenBuilder), kBodyArrived) != 0) {
        entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderGoToHouse);
      }
      break;
    case kBuilderGoToHouse:
      TickGoToHouse(inst, garden);
      break;
    case kBuilderBuild:
      TickBuild(inst, garden);
      break;
    case kBuilderNap: {
      const int32_t state = StrategyId(AnimalStrategy(inst->builderActor));
      if (state == kStateWaitA || state == kStateWaitB) {
        break;
      }
      if (state != kStateNap) {
        BodyFlag(BodyOf(gardenBuilder), kBodyBuilding) = 0;
        entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderGoToHouse);
        break;
      }
      if (CountDown(&inst->base, &inst->fortyWinksTimer) != 0) {
        TickBuild(inst, garden);
      }
      break;
    }
    case kBuilderGiveUp:
      if (StrategyId(AnimalStrategy(inst->builderActor)) != kStateGoHome) {
        entity::entityStrategyPinataAnimalSelectorTryToDo(inst);
      }
      break;
    default:
      break;
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823A9EF8, entitySceneControlPinataBuilder_meInstTick);

// meShowBuilder(inst): the builder is warped to an unused spawn point of the garden among the hubs his entry point
// asset allows, and that hub is marked in use by him.
void meShowBuilder(entitySceneControlPinataBuilderInst_s* inst) {
  ShowAtSpawnHub(inst->builderActor, ControllerGarden(&inst->base), kTagBuilder);
}
DETIP_NATIVE(sub_823AA698, meShowBuilder);

// meInitBuilderSpeechbank(avatar): the builder's lines (the garden builder controller's) whose names are aids of
// existing assets go into his speech bank: the first three for state 1185 (kind 1), the other three for 1186 (kind 2).
void meInitBuilderSpeechbank(avatar::avatarInst_s* avatar) {
  entitySceneControlPinataBuilderInst_s* const builder = GardenBuilder(garden::gardenMainGetGarden());
  InitHelperSpeechbank(avatar, builder->hitPhrases, builder->waterPhrases);
}
DETIP_NATIVE(sub_823AA7F0, meInitBuilderSpeechbank);

}  // namespace

// entitySceneControlPinataBuilderClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataBuilderClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataBuilder_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataBuilder_meInstTick>;
  });
}
DETIP_NATIVE(sub_823A8E48, entitySceneControlPinataBuilderClassFuncGet);

// entitySceneControlPinataBuilderArrivedAtGreasySpoon(avatar): the builder (or anyone while there is none) at the
// greasy spoon: with no house to build it is free again (strategy 1141, sub state 1); else it is let go, shown and set
// to build (1120, approach garden mode 3), and the build starts (the job not cancelled, sub state 2).
void entitySceneControlPinataBuilderArrivedAtGreasySpoon(avatar::avatarInst_s* avatar) {
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(avatar);
  entitySceneControlPinataBuilderInst_s* const builder = GardenBuilder(AvatarSceneGarden(avatar));
  avatar::avatarInst_s* const current = builder->builderActor;
  if (current != nullptr && avatar != current) {
    return;
  }
  if (NoHouses(builder)) {
    actor::actorStrategyInstSetStrategyId(AsActorStrategy(strategy), kStrategyFree);
    entitySceneControlPinataBuilder_meSetSubState(builder, kBuilderAway);
    return;
  }
  entityStrategyPinataAnimalInst_s* const held = current != nullptr ? AnimalStrategy(current) : nullptr;
  entity::entityStrategyPinataAnimalControllerSet(held, nullptr);
  entity::entityStrategyPinataAnimalSetApproachGardenMode(held, 3);
  AsActorStrategy(held)->initialStrategyId = kStrategyBuild;
  meShowBuilder(builder);
  SelectorTryToDo(held, kStrategyBuild);
  builder->playerCancelledJob = 1;
  builder->state = kBuilderShow;
}
DETIP_NATIVE(sub_823A8ED0, entitySceneControlPinataBuilderArrivedAtGreasySpoon);

// entitySceneControlPinataBuilderLeftBuildingSite(garden, avatar): an avatar that left the building site. Anyone but
// the builder just picks something to do. The builder with no house to build picks something too; else he is the
// controller's again and free (1141), and reacts to what hit his house: an ear ache facing the player behind the
// impact (types 1 to 6 and 8), puzzled facing the house (9), nothing for 7.
void entitySceneControlPinataBuilderLeftBuildingSite(garden::gardenMain_s* garden, avatar::avatarInst_s* avatar) {
  entitySceneControlPinataBuilderInst_s* const inst = GardenBuilder(garden);
  if (avatar != inst->builderActor.get()) {
    SelectorDoSomething(AnimalStrategy(avatar));
    return;
  }
  avatar::avatarInst_s* const house = FirstHouse(inst);
  if (house == nullptr) {
    entity::entityStrategyPinataAnimalSelectorTryToDo(inst);
    return;
  }
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(avatar), ControllerObject(&inst->base));
  HandleOwnInterrupts(inst);
  SetStrategyNowOrInitially(AnimalStrategy(avatar), kStrategyFree);
  ml::mlVec pos;
  switch (inst->impactType) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 8: {
      // The house's scene's shown cursor (its pinata workspace's ui game block), or its partner when it is the second
      // player's. Retail quirk: no null tests past the scene.
      app::appScene_s* const scene = house->scene;
      cursor::cursorInst_s* player = scene != nullptr ? scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0) : nullptr;
      if (cursor::cursorInstIsSecondPlayer(player) != 0) {
        player = cursor::cursorInstGetPartnerCursor(player);
      }
      avatar::avatarPosGet(cursor::cursorInstGetAvatar(player), &pos);
      TurnAndReact(avatar, &pos, "supportPinataActorStateTransition_EarAche");
      break;
    }
    case 9:
      avatar::avatarPosGet(house, &pos);
      TurnAndReact(avatar, &pos, "supportPinataActorStateTransition_Puzzled");
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823A8F98, entitySceneControlPinataBuilderLeftBuildingSite);

// entitySceneControlPinataBuilder_meSetSubState(inst, subState): the sub state entered, then set: 0 loads his bundles,
// 1 sends him away, 2 shows him to build, 3 sends him to the first house (selector 1059 with the house offered, else
// anything; with no house the job is reported lost, event 28, and he builds, sub state 4, though the sub state ends
// as 3), 4 makes him react to what hit the house (his body's anim postfix) and build when his mind remembers a home,
// 5 starts a nap, 6 gives up.
void entitySceneControlPinataBuilder_meSetSubState(entitySceneControlPinataBuilderInst_s* inst, int32_t subState) {
  avatar::avatarInst_s* const builder = inst->builderActor;
  entityStrategyPinataAnimalInst_s* const strategy = builder != nullptr ? AnimalStrategy(builder) : nullptr;
  switch (subState) {
    case kBuilderLoading:
      LoadHelperBundles(kTagBuilder, &inst->bundles.unit, 1);
      break;
    case kBuilderAway:
      SendBuilderAway(inst);
      break;
    case kBuilderShow:
      ShowBuilderToBuild(inst);
      inst->state = subState;
      inst->playerCancelledJob = 1;
      return;
    case kBuilderGoToHouse: {
      garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
      inst->smashHBTimer = 0.0f;
      avatar::avatarInst_s* const house = FirstHouse(GardenBuilder(garden));
      if (house == nullptr) {
        meSendEvent(inst->key, kEventHouseDestroyed, nullptr);
        entitySceneControlPinataBuilder_meSetSubState(inst, kBuilderBuild);
        break;
      }
      if (entity::entityStrategyPinataAnimalGetController(AnimalStrategy(builder)) != nullptr) {
        break;
      }
      entity::entityStrategyPinataAnimalSetSelectorTargetAvatar(strategy, house);
      const int32_t done = SelectorTryToDo(strategy, kStrategyGoToHouse);
      entity::entityStrategyPinataAnimalSetSelectorTargetAvatar(strategy, nullptr);
      if (done == 0) {
        SelectorDoSomething(strategy);
      }
      break;
    }
    case kBuilderBuild: {
      actor::actorMindInst_s* const mind = MindOf(builder);
      garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
      if (FirstHouse(GardenBuilder(garden)) == nullptr) {
        break;
      }
      const char* reaction = nullptr;
      switch (inst->impactType) {
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 8:
          reaction = "earache";
          break;
        case 9:
          reaction = "puzzled";
          break;
        default:
          break;
      }
      if (reaction != nullptr) {
        actor::actorBodyInst_s* const body = BodyOf(builder);
        body->_anim.animPostfixSet = 1;
        CopyName(body->_anim.animPostfix, reaction);
      }
      if (entity::entityMindPinataAnimalGetMemoryHome(mind) != nullptr) {
        SelectorTryToDo(strategy, kStrategyBuilding);
      }
      break;
    }
    case kBuilderNap:
      inst->fortyWinksTimer = inst->fortyWinksSeconds;
      break;
    case kBuilderGiveUp:
      GiveUpBuilding(inst);
      break;
    default:
      break;
  }
  inst->state = subState;
}
DETIP_NATIVE(sub_823AA288, entitySceneControlPinataBuilder_meSetSubState);

// entitySceneControlPinataBuilderWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// builderControllerInst.
int32_t entitySceneControlPinataBuilderWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataBuilderWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataBuilderWorkspace_s));
  RWPointer(stream, &workspace->builderControllerInst, "builderControllerInst");
  return 1;
}
DETIP_NATIVE(sub_823AAEA0, entitySceneControlPinataBuilderWorkspace_Serialise);

// entitySceneControlPinataBuilderInst_Serialise(stream, inst): the instance (1464 bytes on the guest): the state
// (dropped), the builder actor, the houses to build (an avatar each), the impact type (dropped), whether he was
// introduced, the key, the nap and smash timers, whether the player cancelled the job. A builder read back while
// loading starts loading again. 1.
int32_t entitySceneControlPinataBuilderInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataBuilderInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataBuilderInst_s));
  RWIntLeaveSuccess(stream, &inst->state, "state");
  RWPointer(stream, &inst->builderActor, "builderActor");
  ds::dsList2_s* const list = &inst->housesToBuildList;
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "housesToBuildList"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, list, entry)) {
    RWPointer(stream, HouseBlock(entry), "avatarPtr");
  }
  RWIntLeaveSuccess(stream, &inst->impactType, "impactType");
  RWBool(stream, &inst->hasBeenIntroducedToPlayer, "hasBeenIntroducedToPlayer");
  RWByte(stream, &inst->key, "key");
  RWFloat(stream, &inst->fortyWinksTimer, "fortyWinksTimer");
  RWFloat(stream, &inst->smashHBTimer, "smashHBTimer");
  RWBool(stream, &inst->playerCancelledJob, "playerCancelledJob");
  if (stream->streamType == kStreamRead && inst->state == kBuilderLoading) {
    LoadHelperBundles(kTagBuilder, &inst->bundles.unit, 1);
    inst->state = kBuilderLoading;
  }
  return 1;
}
DETIP_NATIVE(sub_823AAB98, entitySceneControlPinataBuilderInst_Serialise);

void entitySceneControlPinataBuilderCallBack(garden::gardenMain_s* garden, avatar::avatarInst_s* house) {
  entitySceneControlPinataBuilderInst_s* const inst = GardenBuilder(garden);
  if (inst == nullptr) {
    return;
  }
  // The save made without the mod names no house in the list where this one was.
  ds::dsList2_s* const list = &inst->housesToBuildList;
  for (uint8_t* entry = list->base; entry < list->top.get();) {
    if (HouseBlock(entry)->get() == house) {
      return;
    }
    if (HouseBlock(entry)->get() == nullptr) {
      List2RemoveBlock(list, entry);
    } else {
      entry += sizeof(Ptr<avatar::avatarInst_s>);
    }
  }
  *HouseBlock(ds::dsList2Insert(list)) = house;
  support::supportPinataMsg_Send_AbilityModify(house, kAbilityBuild, 0);
  inst->smashHBTimer = 0.0f;
  // On his way home he turns back by himself (entitySceneControlPinataBuilderArrivedAtGreasySpoon).
  if (inst->state == kBuilderAway) {
    LoadHelperBundles(kTagBuilder, &inst->bundles.unit, 1);
    inst->state = kBuilderLoading;
  }
}

// The builder's getter handed to the class table and his serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataBuilderInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataBuilder, entitySceneControlPinataBuilderClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataBuilder), serialise::SerialiseFuncOf<entitySceneControlPinataBuilderInst_s, entitySceneControlPinataBuilderInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
