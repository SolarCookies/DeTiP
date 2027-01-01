// entity_strategy_pinata_animal, native: the pinata animal strategy class: its instance (construction, destruction,
// the strategy table it starts and releases strategies from), its tick, mating, the surface happiness tick, and the
// save of the strategies' running state.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_types.h"
#include "game/debug/debug_watch.h"
#include "game/ds/ds_handle.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_animal.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_save.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The class's id in the object factory's class table, and the node type base of the classes' instance serialisers.
constexpr int32_t kDefIdEntityStrategyPinataAnimal = 111;
constexpr uint32_t kClassNodeTypeBase = 10000;

constexpr uint32_t kStrategyIdStand = 1215;
constexpr uint32_t kStrategyIdNull = 1141;
constexpr uint32_t kStrategyIdRest = 1189;
constexpr uint32_t kStrategyIdLeaveGarden = 1230;  // the Visit strategy: its parameters' visit time limit is the leave time

// The interrupt groups the unhandled masks start with (group number in the top nibble).
constexpr uint32_t kInterruptGroup1 = 0x10000000u;
constexpr uint32_t kInterruptGroup2 = 0x20000000u;

// The pinata body's flag bytes the class reads and writes (pinataactorBodyInst_s.flags, from body +1040).
constexpr uint32_t kBodyFlagHovers = 22;        // body +1062
constexpr uint32_t kBodyFlagResting = 28;       // body +1068: stood down by every strategy but Rest
constexpr uint32_t kBodyFlagParentNotice = 38;  // body +1078: kept clear while the trap timer runs
constexpr uint32_t kBodyFlagAttached = 52;      // body +1092
constexpr uint32_t kBodyFlagAwake = 55;         // body +1095: cleared as the wake timer runs out
constexpr uint32_t kBodyFlagWoken = 86;         // body +1126: set as the wake timer runs out
constexpr uint32_t kBodyFlagHasParent = 89;     // body +1129: a parent was found from the relations
constexpr uint32_t kBodyFlagStory = 93;         // body +1133: cleared while the story keeps the tag out
constexpr uint32_t kBodyFlagOnGround = 99;      // body +1139

// The happy meter event of standing on a surface the animal dislikes (name proposed).
constexpr int32_t kHappyMeterBadSurface = 40;
constexpr uint32_t kHappyMeterNoLimit = 32000;

// The relationship type the parent is found from in the actor's relations.
constexpr uint32_t kRelationParent = 0;

// The game stat that sends a wild animal home once it spent long enough outside the garden.
constexpr uint32_t kStatOutside = 9032;
constexpr uint32_t kGardenRegionGarden = 3;

// The mating scene control's asset label.
constexpr const char* kLabelMateSceneControl = "matescenecontrol";

// The quiet NaN the return from party timer starts as.
constexpr uint32_t kQuietNaN = 0x7FC00000u;

// The class's function table (0x83EE3948) and whether it is filled (the byte at 0x83EE39FC).
actor::ClassFuncTable<actor::actorStrategyFunc_s>& StrategyFuncs() {
  static actor::ClassFuncTable<actor::actorStrategyFunc_s> table{New<actor::actorStrategyFunc_s>(), false};
  return table;
}

// The interval of the surface happiness tick (the strategies' file static at 0x83DBE1BC + 184, the parameters'
// surfaceHappinessInterval).
float gSurfaceInterval = 0.0f;

entityStrategyPinataAnimalInst_s* AsStrategy(actor::actorStrategyInst_s* strategy) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(strategy);
}

pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

// The actor's stats record, null when it has none.
const stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorCommon_s>(static_cast<const stats::statsCommon_s*>(juice->statsUnit->common));
}

// The strategy's tables, in their parameters' order.
Ptr<const void>* TableAsset(entityStrategyPinataAnimalTable_s& table, uint32_t index) {
  Ptr<const void>* const assets[kStrategyTableAssets] = {reinterpret_cast<Ptr<const void>*>(&table.aggressionScouts), reinterpret_cast<Ptr<const void>*>(&table.interestRanks), reinterpret_cast<Ptr<const void>*>(&table.illness), reinterpret_cast<Ptr<const void>*>(&table.reactions)};
  return assets[index];
}

// A directed command emptied, in the original's store order.
void DirectedCommandClear(entityStrategyPinataAnimalDirectedCommand_s& command) {
  command.isSet = 0;
  command.target = nullptr;
  command.reason = 0;
  command.wp = {};
  command.pendingCount = 0;
  command.expireTimer = 0.0f;
}

// A countdown stepped down by `step` and held at 0 (a NaN stays), as the original's fsel does. The new value.
float CountDown(float* timer, float step) {
  const float left = *timer - step;
  *timer = std::max(left, 0.0f);
  return *timer;
}

// A countdown stepped by the actor's tick step when it is running (its bits nonzero). Whether it reached 0.
bool CountDownIfRunning(float* timer, avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(*timer) == 0) {
    return false;
  }
  return CountDown(timer, actor->_timer.secs) == 0.0f;
}

// The parent found once from the actor's relations: the first entry of the parent type, when it names an owner. The
// body's flag says whether there is one. The parent is kept in the egg's slot of the instance (_egg.currentEgg), as
// in the original.
void FindParent(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  const ds::dsList_s* relations = pinatajuice::JuiceOf(actor)->juiceRelations.units;
  auto* unit = reinterpret_cast<pinatajuice::pinatajuiceRelationsUnit_s*>(static_cast<uint8_t*>(relations->base));
  auto* end = reinterpret_cast<pinatajuice::pinatajuiceRelationsUnit_s*>(static_cast<uint8_t*>(relations->top));
  for (; unit < end; ++unit) {
    if (unit->type != kRelationParent) {
      continue;
    }
    if (unit->owner != nullptr) {
      strategy->_egg.currentEgg = unit->owner;
      body->flags[kBodyFlagHasParent] = 1;
      return;
    }
    break;
  }
  body->flags[kBodyFlagHasParent] = 0;
}

int32_t ConstructNative(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStrategyPinataAnimal_meInstConstruct(inst, params, fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStrategyPinataAnimalMessage(reinterpret_cast<entityStrategyPinataAnimalInst_s*>(inst), msg);
}

}  // namespace

// entityStrategyPinataAnimal_meGetSize(sizeInfo): the sizes of a pinata animal strategy and of its parameters (7096
// and 1096 bytes on the guest).
void entityStrategyPinataAnimal_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalInst_s));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalParams_s));
}
DETIP_NATIVE(sub_824B3C30, entityStrategyPinataAnimal_meGetSize);

// entityStrategyPinataAnimalClassFuncGet(): the class's function table, filled on the first call: the actor strategy's
// with this class's size, construction, destruction, tick, message handler and strategy start and release.
obj::objFunc_s* entityStrategyPinataAnimalClassFuncGet() {
  actor::ClassFuncTable<actor::actorStrategyFunc_s>& table = StrategyFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStrategyFunc_s* funcs = table.funcs;
    actor::actorStrategyClassFuncInit(funcs);
    funcs->obj.getSize = entityStrategyPinataAnimal_meGetSize;
    funcs->obj.constructor = ConstructNative;
    funcs->obj.destructor = entityStrategyPinataAnimal_meInstDestruct;
    funcs->tick = entityStrategyPinataAnimal_meTick;
    funcs->initialiseStrategy = entityStrategyPinataAnimal_meInitialiseStrategy;
    funcs->releaseStrategy = entityStrategyPinataAnimal_meReleaseStrategy;
    funcs->obj.message = Message;
  });
}
DETIP_NATIVE(sub_824B3C48, entityStrategyPinataAnimalClassFuncGet);

// The class's getter handed to the class table (native only, unmarked: the guest's table has it from the start).
void entityStrategyPinataAnimalClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdEntityStrategyPinataAnimal, entityStrategyPinataAnimalClassFuncGet);
}

// The class's instance serialiser handed to the serialise module by its class node type (native only, unmarked: the
// guest's table of them is constant data).
void entityStrategyPinataAnimalSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStrategyPinataAnimal)), serialise::SerialiseFuncOf<entityStrategyPinataAnimalInst_s, entityStrategyPinataAnimalInst_Serialise>);
}

// entityStrategyPinataAnimal_meInstConstruct(strategy, params, fromStream): the strategy's target handles cleared, its
// initial and default strategy Stand, the parameters' table assets opened, the interrupt tables set up, the running
// state of the strategies cleared. A strategy read from a stream also constructs its selectors from the parameters'
// scene; a new one clears its food state and starts its surface countdown. Always succeeds.
int32_t entityStrategyPinataAnimal_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  entityStrategyPinataAnimalInst_s* strategy = reinterpret_cast<entityStrategyPinataAnimalInst_s*>(inst);
  custom::Forget(strategy);
  const entityStrategyPinataAnimalParams_s* strategyParams = reinterpret_cast<const entityStrategyPinataAnimalParams_s*>(params);
  strategy->_next = {};
  strategy->_now = {};
  strategy->_prev = {};
  strategy->_strategy.defaultStrategyId = kStrategyIdStand;
  strategy->_strategy.initialStrategyId = kStrategyIdStand;
  const float interval = strategyParams->surfaceHappinessInterval;
  gSurfaceInterval = interval;
  for (uint32_t i = 0; i < kStrategyTableAssets; ++i) {
    *TableAsset(strategy->_table, i) = asset::assetManOpen(strategyParams->tableAids[i]);
  }
  // Stage 1 reads the mask at guest address 1308 for an actor without stats; natively that gives 0.
  const stats::statsActorCommon_s* stats = ActorStats(Actor(strategy));
  strategy->_trample.enabledMask = stats != nullptr ? *stats::statsActorCommonGetTrampleMask(stats) : 0;
  if (entityStrategyPinataAnimalInterruptPriorityOrderTableInitialised() == 0) {
    entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable();
  }
  strategy->_interrupt.unhandledInterruptMask.subMasks[0] = kInterruptGroup1;
  strategy->_interrupt.unhandledInterruptMask.subMasks[1] = kInterruptGroup2;
  strategy->_interrupt.pendingInterrupt = 0;
  strategy->_interrupt.pendingMethod = 0;
  strategy->_talkToPlayer.talkInitiated = 0;
  strategy->_talkToPlayer.releasing = 0;
  DirectedCommandClear(strategy->_directed.current);
  DirectedCommandClear(strategy->_directed.pending);
  ds::dsList2ConstructX(&strategy->_directed.pathCallbacks, static_cast<int32_t>(sizeof(entityStrategyPinataAnimalDirectedPathCallback_s)), 25, 0);
  entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks(strategy);
  strategy->_moveRequest.expireTimer = 0.0f;
  strategy->_moveRequest.radius = 0.0f;
  strategy->_moveRequest.isAccepted = 0;
  strategy->_moveRequest.sender = nullptr;
  strategy->_moveRequest.wp = {};
  if (fromStream == 0) {
    strategy->_eat.foodSource = nullptr;
    strategy->_eat.hasOpenedFoodSourceRef = 0;
    strategy->_eat.hasOpenedIntendedFoodSourceRef = 0;
    strategy->_eat.mode = 0;
    ds::dsList2ConstructX(&strategy->_eat.recentTargetsList, static_cast<int32_t>(sizeof(entityStrategyPinataAnimalEatRecentTargets_s)), 5, 0);
    strategy->_drink.foodSource = nullptr;
    strategy->_drink.intendedFoodSource = nullptr;
    strategy->_drink.mode = 0;
  }
  strategy->_pestTargetItem.owningStrategy = kStrategyIdNone;
  if (fromStream != 0) {
    app::appScene_s* scene = strategyParams->_strategy.params.scene;
    entityStrategyPinataAnimalSelectorConstruct(strategy, scene);
    entityStrategyPinataAnimalPointToPointSelectorConstruct(strategy, scene);
    entityStrategyPinataAnimalRecreationSelectorConstruct(strategy, scene);
    entityStrategyPinataAnimalPestSelectorConstruct(strategy, scene);
    entityStrategyPinataAnimalSubGardenSelectorConstruct(strategy, scene);
    entityStrategyPinataAnimalPlaySelectorConstruct(strategy, scene);
  }
  asset::assetDbPackageManagerInitLoadUnit(&strategy->propLoadUnit.unit);
  asset::assetDbPackageManagerInitLoadUnit(&strategy->_smash.loadUnit.unit);
  strategy->dontSwapTargetHandles = 0;
  if (fromStream != 0) {
    strategy->_sick.unknown_00 = -1;
    return 1;
  }
  strategy->surfaceHappinessTimer = gSurfaceInterval;
  strategy->_returnFromParty.returnTimer = std::bit_cast<float>(kQuietNaN);
  return 1;
}
DETIP_NATIVE(sub_824B3CE8, entityStrategyPinataAnimal_meInstConstruct);

// entityStrategyPinataAnimal_meInstDestruct(strategy): the selectors destructed, the food and drink sources let go (an
// eat in progress logged first), the smash's load unit freed and the table assets closed.
void entityStrategyPinataAnimal_meInstDestruct(obj::objInst_s* inst) {
  entityStrategyPinataAnimalInst_s* strategy = reinterpret_cast<entityStrategyPinataAnimalInst_s*>(inst);
  entityStrategyPinataSelector_s* const selectors[] = {&strategy->_selector, &strategy->_recreation._selector, &strategy->_pointToPoint._selector, &strategy->_pestSelectBehaviour._selector, &strategy->_play._selector, &strategy->_subGardenSelectBehaviour._selector};
  for (entityStrategyPinataSelector_s* selector : selectors) {
    if (selector->weights != nullptr) {
      entityStrategyPinataSelectorDestruct(selector);
    }
  }
  custom::Forget(strategy);
  ds::dsList2Destruct(&strategy->_directed.pathCallbacks);
  const uint32_t eating = strategy->_eat.rememberEating;
  strategy->_parent.currentParent = nullptr;
  strategy->_parent.disableVoidTick = 0;
  strategy->_egg.currentEgg = nullptr;
  strategy->_parent.parentAngle = 0.0f;
  if (eating != 0) {
    avatar::avatarInst_s* actor = Actor(strategy);
    entityStrategyPinataAnimalEat_meLogEat(strategy, actor, ActorBody(actor), strategy->_eat.foodSource);
    strategy->_eat.rememberEating = 0;
  }
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  if (strategy->_eat.hasOpenedIntendedFoodSourceRef != 0) {
    scene::scenePinataFoodSourceCloseRef(strategy->_eat.intendedFoodSource);
    strategy->_eat.intendedFoodSource = nullptr;
    strategy->_eat.hasOpenedIntendedFoodSourceRef = 0;
  }
  ds::dsList2Destruct(&strategy->_eat.recentTargetsList);
  // The second test finds the field already cleared, as in the original.
  for (int32_t i = 0; i < 2; ++i) {
    scene::scenePinataFoodSource_s* food = strategy->_drink.foodSource;
    if (food != nullptr) {
      scene::scenePinataFoodSourceCloseRef(food);
      strategy->_drink.foodSource = nullptr;
    }
  }
  scene::scenePinataFoodSource_s* drink = strategy->_drink.intendedFoodSource;
  if (drink != nullptr) {
    scene::scenePinataFoodSourceCloseRef(drink);
    strategy->_drink.intendedFoodSource = nullptr;
  }
  scene::scenePinataFoodSource_s* placed = strategy->_selfFoodSource;
  if (placed != nullptr) {
    scene::scenePinataFoodSourceRemove(placed);
    strategy->_selfFoodSource = nullptr;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
  for (uint32_t i = 0; i < kStrategyTableAssets; ++i) {
    Ptr<const void>* table = TableAsset(strategy->_table, i);
    asset::assetManCloseData(*table);
    *table = nullptr;
  }
}
DETIP_NATIVE(sub_824B3F68, entityStrategyPinataAnimal_meInstDestruct);

// entityStrategyPinataAnimalMate(strategy, other, flag): 1 when the animal and other can mate, are both available and
// a mating scene control spawned for them (the actor's scene, the two animals and flag in its parameters), else 0.
int32_t entityStrategyPinataAnimalMate(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* other, uint32_t flag) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataAnimalMateCanParticipate(actor, other) == 0) {
    return 0;
  }
  const int32_t otherAvailable = support::supportPinataMsg_Send_IsAvailableForInteraction(other);
  if (pinataactor::PinataActorOf(other)->canMate == 0 || otherAvailable == 0) {
    return 0;
  }
  const int32_t available = support::supportPinataMsg_Send_IsAvailableForInteraction(actor);
  if (pinataactor::PinataActorOf(actor)->canMate == 0 || available == 0) {
    return 0;
  }
  if (support::supportPinataAnimalMateIsPossible(actor, other, nullptr) == 0) {
    return 0;
  }
  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(kLabelMateSceneControl, aid);
  obj::objParams_s* spawn = obj::objParamsAssetOpenDuplicate(aid);
  spawn->scene = actor->scene;
  entitySceneControlPinataMateParamsSet(spawn, actor, other, static_cast<uint8_t>(flag));
  obj::objInst_s* inst = obj::objFactoryNewInstX(spawn);
  gl::glMemFree(spawn);
  return inst != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_824B45F8, entityStrategyPinataAnimalMate);

// entityStrategyPinataAnimal_meInitialiseStrategy(strategy, id, previousId): the strategy id's entry made current (-1
// for none or one the table lacks), the target handles moved one on, the food source of the last strategy let go,
// and the new strategy's Init run. Every strategy but Rest stands the body's resting flag down.
void entityStrategyPinataAnimal_meInitialiseStrategy(actor::actorStrategyInst_s* base, uint32_t id, uint32_t previousId) {
  entityStrategyPinataAnimalInst_s* strategy = AsStrategy(base);
  avatar::avatarInst_s* actor = Actor(strategy);
  debug::debugWatchStrategy(actor, static_cast<int32_t>(id), static_cast<int32_t>(previousId));  // native only: --watch-pinata
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(actor->scene);
  if (id != kStrategyIdRest) {
    PinataBody(ActorBody(actor))->flags[kBodyFlagResting] = 0;
  }
  strategy->subState = 0;
  entityStrategyPinataSelector_s& selector = strategy->_selector;
  if (id == static_cast<uint32_t>(kStrategyIdNone)) {
    selector.staticTableActiveEntryIndex = -1;
  } else {
    uint32_t index = 0;
    bool found = false;
    while (index < selector.count) {
      if (id == static_cast<uint32_t>(selector.table[index].id)) {
        found = true;
        break;
      }
      ++index;
    }
    selector.staticTableActiveEntryIndex = found ? static_cast<int32_t>(index) : -1;
  }
  strategy->_prev = strategy->_now;
  strategy->_now = strategy->_next;
  strategy->_next = {};
  if (strategy->dontSwapTargetHandles == 0) {
    scene::scenePinataTargetHandle_s handle = strategy->targetHandle;
    scene::scenePinataTargetGroupHandleCopy(targets, &handle, &strategy->targetGroup);
    ds::dsHandleUnit_s* released = strategy->targetHandle;
    ds::dsHandleCompare(targets->handleWorkspace, &released);
    strategy->targetHandle = released;
  } else {
    strategy->dontSwapTargetHandles = 0;
  }
  scene::scenePinataFoodSource_s* food = strategy->_eat.intendedFoodSource;
  if (food != nullptr) {
    // The food source's use counter (5 bits at 0x0F800000 of its flags) goes one up.
    const uint32_t bits = food->flags;
    food->flags = (bits & ~0x0F800000u) | ((bits + 0x00800000u) & 0x0F800000u);
    strategy->_eat.foodSource = food;
    strategy->_eat.hasOpenedFoodSourceRef = 1;
  } else {
    strategy->_eat.foodSource = nullptr;
  }
  const uint32_t hasRef = strategy->_eat.hasOpenedIntendedFoodSourceRef;
  strategy->_eat.eatingValid = 0;
  if (hasRef != 0) {
    scene::scenePinataFoodSourceCloseRef(strategy->_eat.intendedFoodSource);
    strategy->_eat.hasOpenedIntendedFoodSourceRef = 0;
  }
  strategy->_eat.intendedFoodSource = nullptr;
  entityStrategyPinataAnimalDrinkSetFoodSource(strategy, strategy->_drink.intendedFoodSource);
  // As in the original, the source is closed and its field tested again.
  scene::scenePinataFoodSource_s* drink = strategy->_drink.intendedFoodSource;
  if (drink != nullptr) {
    scene::scenePinataFoodSourceCloseRef(drink);
    strategy->_drink.intendedFoodSource = nullptr;
  }
  scene::scenePinataFoodSource_s* again = strategy->_drink.intendedFoodSource;
  if (again != nullptr) {
    scene::scenePinataFoodSourceCloseRef(again);
  }
  strategy->_drink.intendedFoodSource = nullptr;
  const int32_t current = selector.staticTableActiveEntryIndex;
  if (current == -1) {
    return;
  }
  const entityStrategyPinataSelectorEntry_s& entry = selector.table[current];
  if (entry.init != nullptr) {
    entry.init(strategy);
  }
}
DETIP_NATIVE(sub_824B46D0, entityStrategyPinataAnimal_meInitialiseStrategy);

// entityStrategyPinataAnimal_meReleaseStrategy(strategy, id, nextId): the current strategy's Release run, when it has
// one, after the interrupts it and the next strategy handle are cleared (going to Null resets the interrupt groups);
// then its target forgotten, its sub state cleared, any move aborted and the home told.
void entityStrategyPinataAnimal_meReleaseStrategy(actor::actorStrategyInst_s* base, uint32_t id, uint32_t nextId) {
  entityStrategyPinataAnimalInst_s* strategy = AsStrategy(base);
  const int32_t current = strategy->_selector.staticTableActiveEntryIndex;
  if (current == -1) {
    return;
  }
  const entityStrategyPinataSelectorEntry_s& entry = strategy->_selector.table[current];
  if (entry.release == nullptr) {
    return;
  }
  strategy->_interrupt.pendingInterrupt = 0;
  strategy->_interrupt.pendingMethod = 0;
  entityStrategyPinataAnimalInterruptClearAllHandledByStrategy(strategy, static_cast<int32_t>(id));
  if (nextId == kStrategyIdNull) {
    strategy->_interrupt.unhandledInterruptMask.subMasks[0] = kInterruptGroup1;
    strategy->_interrupt.unhandledInterruptMask.subMasks[1] = kInterruptGroup2;
  } else {
    entityStrategyPinataAnimalInterruptClearAllHandledByStrategy(strategy, static_cast<int32_t>(nextId));
  }
  entry.release(strategy);
  strategy->_now.target = nullptr;
  strategy->subState = 0;
  entityStrategyPinataAnimalMoveAbort(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
}
DETIP_NATIVE(sub_824B4900, entityStrategyPinataAnimal_meReleaseStrategy);

// entityStrategyPinataAnimal_meTickSurfaceHappiness(strategy) (name proposed; meTick calls it): an animal at rest on
// the ground (tag class 0, not hovering or attached, on the ground) counts its surface timer down by the tick's step.
// When it reaches 0 the timer starts again, and an animal on a surface it dislikes loses one bad surface event from
// its happy meter (recalculated after), one on a surface it likes gains one.
void entityStrategyPinataAnimal_meTickSurfaceHappiness(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint8_t* flags = PinataBody(body)->flags;
  if (actor->_pinata.tagClass != 0 || flags[kBodyFlagHovers] != 0 || flags[kBodyFlagAttached] != 0 || flags[kBodyFlagOnGround] == 0) {
    return;
  }
  if (std::bit_cast<uint32_t>(strategy->surfaceHappinessTimer) == 0) {
    return;
  }
  if (CountDown(&strategy->surfaceHappinessTimer, actor->_timer.secs) != 0.0f) {
    return;
  }
  strategy->surfaceHappinessTimer = gSurfaceInterval;
  entityBodyPinataHappyMeter_s* meter = &EntityPinataBodyOf(body)->_happyMeter;
  if (support::supportPinataActorIsOnSurfaceWithPreference(actor, 0) != 0) {
    ds::dsList2_s* list = &meter->events;
    uint8_t* event = list->base;
    uint8_t* top = list->top;
    uint32_t removed = 0;
    if (event >= top) {
      return;
    }
    do {
      if (removed >= 1) {
        break;
      }
      if (reinterpret_cast<entityBodyPinataMeterEvent_s*>(event)->eventId == kHappyMeterBadSurface) {
        // dsList2RemoveBlock, inlined.
        const uint32_t blockSize = list->blockSize;
        uint8_t* last = static_cast<uint8_t*>(list->top) - blockSize;
        if (event < last) {
          std::memmove(event, event + blockSize, static_cast<size_t>(last - event));
        }
        ++removed;
        list->listSize = static_cast<uint16_t>(list->listSize - 1);
        top = static_cast<uint8_t*>(list->top) - list->blockSize;
        list->top = top;
      } else {
        event += sizeof(entityBodyPinataMeterEvent_s);
      }
    } while (event < top);
    if (removed != 0) {
      meRecalcHappyMeterValue(static_cast<avatar::avatarInst_s*>(body->actor), reinterpret_cast<entityHappyMeter_s*>(meter));
    }
    return;
  }
  if (support::supportPinataActorIsOnSurfaceWithPreference(actor, 1) != 0) {
    entityBodyPinataAddHappyMeterEvent(reinterpret_cast<entityBodyPinataInst_s*>(body), meter, static_cast<uint32_t>(kHappyMeterBadSurface), kHappyMeterNoLimit);
  }
}
DETIP_NATIVE(sub_824B49A8, entityStrategyPinataAnimal_meTickSurfaceHappiness);

// entityStrategyPinataAnimal_meTick(strategy): the strategy's tick, for any animal but a decoy. It runs the actor
// strategy tick, the interrupts (default handler, then the firing), the six selectors' block timers, proximity, the
// food source the animal is for others, its parent and its directed commands, counts down the strategy's timers, sends
// a wild animal home once it spent long enough outside the garden with the outside stat set, then the surface
// happiness, the current strategy's own tick and the look at.
void entityStrategyPinataAnimal_meTick(actor::actorStrategyInst_s* base) {
  entityStrategyPinataAnimalInst_s* strategy = AsStrategy(base);
  avatar::avatarInst_s* actor = Actor(strategy);
  pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
  // Stage 1 passes the actor's scene as a second argument the native declaration does not take.
  if (support::supportPinataObjIsDecoy(actor) != 0) {
    return;
  }
  if (strategy->_controller == nullptr) {
    strategy->_lookAt.next = nullptr;  // the word stage 1 names decoyReaction
  }
  if (support::supportPinataScriptStoryPreventsTag(actor->_pinata.tag, actor->scene) != 0) {
    body->flags[kBodyFlagStory] = 0;
    body->flags[kBodyFlagParentNotice] = 0;
    strategy->_visit.hasTriedToVisit = 0;
  } else if (strategy->_exit.cameFromTrapTimer > 0.0f) {
    body->flags[kBodyFlagParentNotice] = 0;
  }
  actor::_actorStrategyTick(&strategy->_strategy);
  custom::ResumeKept(strategy);  // native only: a saved custom strategy goes on
  entityStrategyPinataAnimalInterruptRunDefaultHandler(strategy);
  entityStrategyPinataAnimalInterruptFire(strategy);
  entityStrategyPinataSelector_s* const selectors[] = {&strategy->_selector, &strategy->_recreation._selector, &strategy->_pointToPoint._selector, &strategy->_pestSelectBehaviour._selector, &strategy->_subGardenSelectBehaviour._selector, &strategy->_play._selector};
  for (entityStrategyPinataSelector_s* selector : selectors) {
    entityStrategyPinataSelectorTick(strategy, selector);
  }
  entityStrategyPinataAnimalProximityTick(strategy);
  if (strategy->_selfFoodSource != nullptr) {
    ml::mlVec pos;
    avatar::avatarPosGet(Actor(strategy), &pos);
    scene::scenePinataFoodSource_s* source = strategy->_selfFoodSource;
    scene::scenePinataFoodSourceUpdate(source, &pos, source->manager->scene);
  }
  entityStrategyPinataAnimalParentTick(strategy);
  if (strategy->_egg.currentEgg == nullptr) {
    FindParent(strategy);
  }
  entityStrategyPinataAnimalDirectedTick(strategy);
  if (strategy->_moveRequest.isAccepted == 0 && CountDownIfRunning(&strategy->_moveRequest.expireTimer, Actor(strategy))) {
    entityStrategyPinataAnimalMoveRequestCompleted(strategy, 0);
  }
  if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
    avatar::avatarInst_s* owner = Actor(strategy);
    CountDownIfRunning(&strategy->_pestSelectBehaviour.leaveTimer, owner);
    CountDownIfRunning(&strategy->_pestSelectBehaviour.badBehaviourDelayTime, owner);
  }
  CountDownIfRunning(&strategy->sleepTimer, actor);
  CountDownIfRunning(&strategy->_exercise.climbLastTargetTimer, actor);
  // The recent food sources' delays: a source whose delay runs out is removed, and the walk stays on the block that
  // moved into its place.
  ds::dsList2_s* recent = &strategy->_eat.recentTargetsList;
  if (recent->top != recent->base) {
    auto* block = reinterpret_cast<entityStrategyPinataAnimalEatRecentTargets_s*>(static_cast<uint8_t*>(recent->base));
    auto* end = reinterpret_cast<entityStrategyPinataAnimalEatRecentTargets_s*>(static_cast<uint8_t*>(recent->top));
    while (block < end) {
      if (CountDownIfRunning(&block->delayTimer, actor)) {
        ds::dsList2RemoveBlock(recent, block);
        --block;
        --end;
      }
      ++block;
    }
  }
  CountDownIfRunning(&strategy->_exit.nonResidentTimer, actor);
  CountDownIfRunning(&strategy->_exit.cameFromTrapTimer, actor);
  CountDownIfRunning(&strategy->_trappedAttract.warningTimer, actor);
  if (CountDownIfRunning(&strategy->_reactToNearbyInterest.nearbyCandidateAbortTimer, actor)) {
    strategy->_reactToNearbyInterest.nearbyCandidate = nullptr;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatOutside, player::playerInstGetCurrentPlayer()) != 0 && actor->_pinata.tagClass == 0) {
    const auto* params = reinterpret_cast<const VisitParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdLeaveGarden));
    const scene::sceneTimerWorkspace_s* timer = app::appSceneGetTimer(actor->scene);
    float step = 0.0f;
    if (!(timer->pauseTimer > 0.0f)) {
      step = timer->scale * app::appGetDeltaTick();
    }
    const float outside = step + strategy->_visit.tutorialWaitTimer;
    strategy->_visit.tutorialWaitTimer = outside;
    if (!(outside < params->visitTimeLimit)) {
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      if (garden::gardenRegionContainsPosition(app::appSceneGetGardenRegions(garden::gardenMainGetScene(pinatajuice::JuiceOf(actor)->garden)), &pos, kGardenRegionGarden) == 0) {
        strategy->_selector.priorityNextStrategy = static_cast<int32_t>(kStrategyIdLeaveGarden);
      }
    }
  }
  if (CountDownIfRunning(&strategy->_escape.retryTimer, actor)) {
    body->flags[kBodyFlagAwake] = 0;
    body->flags[kBodyFlagWoken] = 1;
  }
  entityStrategyPinataAnimal_meTickSurfaceHappiness(strategy);
  const int32_t current = strategy->_selector.staticTableActiveEntryIndex;
  if (current != -1) {
    const entityStrategyPinataSelectorEntry_s& entry = strategy->_selector.table[current];
    if (entry.tick != nullptr) {
      entry.tick(strategy);
    }
  }
  entityStrategyPinataAnimalLookAtTick(strategy);
}
DETIP_NATIVE(sub_824B4110, entityStrategyPinataAnimal_meTick);

// entityStrategyPinataAnimalExercise_Serialise(stream, exercise): the Exercise strategy's state (172 bytes):
// exercisePoint, numberOfExercisePoints, destinationPointNumber, circuitDirection, isIntendingToClimb,
// climbLastTargetOwner, climbLastTargetTimer, wasClimbingUp.
int32_t entityStrategyPinataAnimalExercise_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalExercise_s* exercise) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalExercise_s));
  stream->isSerialisingLoop = 1;
  for (ml::mlVec& point : exercise->exercisePoint) {
    serialise::RWStructure(stream, &point, "exercisePoint", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  serialise::RWInt(stream, &exercise->numberOfExercisePoints, "numberOfExercisePoints");
  serialise::RWInt(stream, &exercise->destinationPointNumber, "destinationPointNumber");
  serialise::RWInt(stream, &exercise->circuitDirection, "circuitDirection");
  serialise::RWBool(stream, &exercise->isIntendingToClimb, "isIntendingToClimb");
  serialise::RWPointer(stream, &exercise->climbLastTargetOwner, "climbLastTargetOwner");
  serialise::RWFloat(stream, &exercise->climbLastTargetTimer, "climbLastTargetTimer");
  serialise::RWBool(stream, &exercise->wasClimbingUp, "wasClimbingUp");
  return 1;
}
DETIP_NATIVE(sub_824B4E18, entityStrategyPinataAnimalExercise_Serialise);

// entityStrategyPinataAnimalProximity_Serialise(stream, proximity): the proximity checks' state (8 bytes):
// disabledCount, proximityTickKey.
int32_t entityStrategyPinataAnimalProximity_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalProximity_s* proximity) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalProximity_s));
  serialise::RWInt(stream, &proximity->disabledCount, "disabledCount");
  serialise::RWByte(stream, &proximity->proximityTickKey, "proximityTickKey");
  return 1;
}
DETIP_NATIVE(sub_824B5788, entityStrategyPinataAnimalProximity_Serialise);

// entityStrategyPinataAnimalPestPoisonAnimal_Serialise(stream, poison): the PestPoisonAnimal strategy's state (4 bytes,
// the vampire effect, not saved): a read stream clears it.
int32_t entityStrategyPinataAnimalPestPoisonAnimal_Serialise(serialise::serialiseStream_s* stream, Ptr<fx::effectPinataVampire>* poison) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Ptr<fx::effectPinataVampire>));
  if (stream->streamType == serialise::kStreamRead) {
    *poison = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_824B5748, entityStrategyPinataAnimalPestPoisonAnimal_Serialise);

// entityStrategyPinataAnimalSelectorTargets_Serialise(stream, targets): the selector's targets (16 bytes): avatar,
// foodSource, the handle, hubIdx.
int32_t entityStrategyPinataAnimalSelectorTargets_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSelectorTargets_s* targets) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalSelectorTargets_s));
  serialise::RWPointer(stream, &targets->avatar, "avatar");
  serialise::RWPointer(stream, &targets->foodSource, "foodSource");
  ds::dsHandleRefSerialise(stream, &targets->handle);
  serialise::RWInt(stream, &targets->hubIdx, "hubIdx");
  return 1;
}
DETIP_NATIVE(sub_824B5878, entityStrategyPinataAnimalSelectorTargets_Serialise);

// entityStrategyPinataAnimalSharedPersistentData_Serialise(stream, shared): what the strategies share and keep (12
// bytes): lawnBorderAlreadySeeded, lawnBorderSeeds.
int32_t entityStrategyPinataAnimalSharedPersistentData_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSharedPersistentData_s* shared) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalSharedPersistentData_s));
  serialise::RWBool(stream, &shared->lawnBorderAlreadySeeded, "lawnBorderAlreadySeeded");
  serialise::RWStructure(stream, &shared->lawnBorderSeeds, "lawnBorderSeeds", 1003, 1, ds::dsLinkedListNode_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824B5960, entityStrategyPinataAnimalSharedPersistentData_Serialise);

// entityStrategyPinataAnimalInstNowNext_Serialise(stream, nowNext): a target the strategies keep (8 bytes): when,
// target.
int32_t entityStrategyPinataAnimalInstNowNext_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInstNowNext_s* nowNext) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalInstNowNext_s));
  serialise::RWInt(stream, &nowNext->when, "when");
  serialise::RWPointer(stream, &nowNext->target, "target");
  return 1;
}
DETIP_NATIVE(sub_824B5A78, entityStrategyPinataAnimalInstNowNext_Serialise);

// entityStrategyPinataAnimalInstSeed_Serialise(stream, seed): the seed state (20 bytes): node, position.
int32_t entityStrategyPinataAnimalInstSeed_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInstSeed_s* seed) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalInstSeed_s));
  serialise::RWStructure(stream, &seed->node, "node", 1003, 1, ds::dsLinkedListNode_Serialise);
  serialise::RWStructure(stream, &seed->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824B5B38, entityStrategyPinataAnimalInstSeed_Serialise);

// entityStrategyPinataAnimalHelperInteractWithAnimal_Serialise(stream, interact): the HelperInteractWithAnimal
// strategy's state (24 bytes): animalWaiting, animalInteracting, hasAnimalApproached, animalAction, helperReaction,
// animalReaction.
int32_t entityStrategyPinataAnimalHelperInteractWithAnimal_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalHelperInteractWithAnimal_s* interact) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalHelperInteractWithAnimal_s));
  serialise::RWPointer(stream, &interact->animalWaiting, "animalWaiting");
  serialise::RWPointer(stream, &interact->animalInteracting, "animalInteracting");
  serialise::RWBool(stream, &interact->hasAnimalApproached, "hasAnimalApproached");
  serialise::RWIntLeaveSuccess(stream, &interact->animalAction, "animalAction");
  serialise::RWIntLeaveSuccess(stream, &interact->helperReaction, "helperReaction");
  serialise::RWIntLeaveSuccess(stream, &interact->animalReaction, "animalReaction");
  return 1;
}
DETIP_NATIVE(sub_824B5C58, entityStrategyPinataAnimalHelperInteractWithAnimal_Serialise);

// entityStrategyPinataAnimalInteractWithHelper_Serialise(stream, interact): the InteractWithHelper strategy's state
// (32 bytes): helper, hasHelperTurned, isHelperWaitingForApproach, flyApproachTimer, followTimer, intitialAction,
// helperReaction, reaction.
int32_t entityStrategyPinataAnimalInteractWithHelper_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInteractWithHelper_s* interact) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalInteractWithHelper_s));
  serialise::RWPointer(stream, &interact->helper, "helper");
  serialise::RWBool(stream, &interact->hasHelperTurned, "hasHelperTurned");
  serialise::RWBool(stream, &interact->isHelperWaitingForApproach, "isHelperWaitingForApproach");
  serialise::RWFloat(stream, &interact->flyApproachTimer, "flyApproachTimer");
  serialise::RWFloat(stream, &interact->followTimer, "followTimer");
  serialise::RWIntLeaveSuccess(stream, &interact->intitialAction, "intitialAction");
  serialise::RWIntLeaveSuccess(stream, &interact->helperReaction, "helperReaction");
  serialise::RWIntLeaveSuccess(stream, &interact->reaction, "reaction");
  return 1;
}
DETIP_NATIVE(sub_824B5DF8, entityStrategyPinataAnimalInteractWithHelper_Serialise);

// entityStrategyPinataAnimalEvolve_Serialise(stream, evolve): the Evolve strategy's state (520 bytes): timer,
// sentEndGameEvent, alertHandle, frogNumTimesPoked, bluebottleLantern, bluebottleWatered, evolveType, burping,
// burpAnimTimer, shouldUpdateAnim. The pointer at +40 is cleared by a read.
int32_t entityStrategyPinataAnimalEvolve_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalEvolve_s* evolve) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalEvolve_s));
  serialise::RWFloat(stream, &evolve->timer, "timer");
  serialise::RWBool(stream, &evolve->sentEndGameEvent, "sentEndGameEvent");
  serialise::serialiseStreamRW_XuiHandleX(stream, &evolve->alertHandle, "alertHandle");
  serialise::RWInt(stream, &evolve->frogNumTimesPoked, "frogNumTimesPoked");
  serialise::RWPointer(stream, &evolve->bluebottleLantern, "bluebottleLantern");
  serialise::RWBool(stream, &evolve->bluebottleWatered, "bluebottleWatered");
  serialise::RWIntLeaveSuccess(stream, &evolve->evolveType, "evolveType");
  serialise::RWBool(stream, &evolve->burping, "burping");
  serialise::RWFloat(stream, &evolve->burpAnimTimer, "burpAnimTimer");
  serialise::RWBool(stream, &evolve->shouldUpdateAnim, "shouldUpdateAnim");
  if (stream->streamType == serialise::kStreamRead) {
    evolve->unknown_28 = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_824B4B18, entityStrategyPinataAnimalEvolve_Serialise);

// entityStrategyPinataAnimalPestTargetItem_Serialise(stream, item): the pests' target items (40 bytes): itemList (the
// avatars, one pointer a block), itemIndex, selectedItem, lockedOutInteraction, numItemsTargeted, owningStrategy.
int32_t entityStrategyPinataAnimalPestTargetItem_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalPestTargetItem_s* item) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalPestTargetItem_s));
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &item->itemList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "itemList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &item->itemList, block)) {
    serialise::RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block), "avatarPtr");
  }
  serialise::RWInt(stream, &item->itemIndex, "itemIndex");
  serialise::RWPointer(stream, &item->selectedItem, "selectedItem");
  serialise::RWBool(stream, &item->lockedOutInteraction, "lockedOutInteraction");
  serialise::RWInt(stream, &item->numItemsTargeted, "numItemsTargeted");
  serialise::RWIntLeaveSuccess(stream, &item->owningStrategy, "owningStrategy");
  return 1;
}
DETIP_NATIVE(sub_824B50E0, entityStrategyPinataAnimalPestTargetItem_Serialise);

// entityStrategyPinataAnimalPlayCommon_Serialise(stream, play): the play strategies' common state (112 bytes):
// _selector, targetList (the avatars, one pointer a block), targetIndex, the selector's runtimeTable of 3 entries,
// selectedStrategyId, playmateWanted, playmate, isPlayLeader, numTimesDoneAction, currentPlayAction,
// previousPlayAction. The original inlines the writes of isPlayLeader and numTimesDoneAction.
int32_t entityStrategyPinataAnimalPlayCommon_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalPlayCommon_s* play) {
  constexpr uint32_t kNodeSelector = 0xFFFFA827u;       // entityStrategyPinataSelector_s (-22489)
  constexpr uint32_t kNodeSelectorEntry = 0xFFFFA826u;  // entityStrategyPinataSelectorEntryInst_s (-22490)
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalPlayCommon_s));
  serialise::RWStructure(stream, &play->_selector, "_selector", kNodeSelector, 1, entityStrategyPinataSelectorInst_Serialise);
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &play->targetList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "targetList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &play->targetList, block)) {
    serialise::RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block), "avatarPtr");
  }
  serialise::RWInt(stream, &play->targetIndex, "targetIndex");
  stream->isSerialisingLoop = 1;
  for (entityStrategyPinataSelectorEntryInst_s& entry : play->runtimeTable) {
    serialise::RWStructure(stream, &entry, "runtimeTable", kNodeSelectorEntry, 1, entityStrategyPinataSelectorEntryInst_Serialise);
  }
  stream->isSerialisingLoop = 0;
  serialise::RWIntLeaveSuccess(stream, &play->selectedStrategyId, "selectedStrategyId");
  serialise::RWPointer(stream, &play->playmateWanted, "playmateWanted");
  serialise::RWPointer(stream, &play->playmate, "playmate");
  serialise::RWBool(stream, &play->isPlayLeader, "isPlayLeader");
  serialise::RWInt(stream, &play->numTimesDoneAction, "numTimesDoneAction");
  serialise::RWIntLeaveSuccess(stream, &play->currentPlayAction, "currentPlayAction");
  serialise::RWIntLeaveSuccess(stream, &play->previousPlayAction, "previousPlayAction");
  return 1;
}
DETIP_NATIVE(sub_824B52C0, entityStrategyPinataAnimalPlayCommon_Serialise);

namespace {

// The node types of the structures the instance serialiser writes besides the strategies' own state blocks.
constexpr uint32_t kNodeInlined = 19;                  // a strategy's state written member by member (not registered)
constexpr uint32_t kNodeAStarNodeList = 13008;         // aStarNodeList_s
constexpr uint32_t kNodeFoodSource = 0xFFFF985Eu;      // scenePinataFoodSource_s (-26530)
constexpr uint32_t kNodeAssetIdString = 1001;          // the 128 byte asset id string

// A negative node type as the save keeps it.
constexpr uint32_t Node(int32_t type) {
  return static_cast<uint32_t>(type);
}

// The members of one entityStrategyPinataAnimalInst_s for its Serialise: each step is what the original's serialise
// macro for that kind of member expands to.
class InstSerialiser {
 public:
  explicit InstSerialiser(serialise::serialiseStream_s* stream) : stream_(stream) {}

  serialise::serialiseStream_s* stream() const { return stream_; }

  void Int(int32_t* field, const char* name) const { serialise::RWInt(stream_, field, name); }
  void Int(uint32_t* field, const char* name) const { serialise::RWInt(stream_, field, name); }
  void Bool(uint32_t* field, const char* name) const { serialise::RWBool(stream_, field, name); }
  void Float(float* field, const char* name) const { serialise::RWFloat(stream_, field, name); }
  void Byte(uint8_t* field, const char* name) const { serialise::RWByte(stream_, field, name); }
  void Short(uint16_t* field, const char* name) const { serialise::RWShort(stream_, field, name); }

  template <typename T>
  void Pointer(Ptr<T>* field, const char* name) const {
    serialise::RWPointer(stream_, field, name);
  }

  // An asset pointer (the asset's aid and its data); the field keeps the asset as const data.
  void AssetPointer(Ptr<const void>* field, const char* name) const {
    Ptr<void> asset = const_cast<void*>(field->get());
    serialise::RWAssetPointer(stream_, &asset, name);
    *field = asset.get();
  }

  void HandleRef(Ptr<ds::dsHandleUnit_s>* field) const { ds::dsHandleRefSerialise(stream_, field); }
  void XuiHandle(uint32_t* field, const char* name) const { serialise::serialiseStreamRW_XuiHandleX(stream_, field, name); }

  // An enum kept as a 4 byte int (serialiseStreamRW_EnumAsIntX), its result dropped.
  void Enum(int32_t* field, const char* name) const { serialise::serialiseStreamRW_EnumAsIntX(stream_, field, name, 4, 0); }
  // A pinata tag the original keeps as an enum, saved by key (docs/native_tags.md 3.5), the stream's success left alone.
  void Tag(int32_t* field, const char* name) const { serialise::RWTagLeaveSuccess(stream_, field, name); }

  // Runtime state that is not saved: a read stream sets it to `value`, any other stream keeps it as it is.
  template <typename T>
  void ResetOnRead(T* field, T value) const {
    *field = stream_->streamType == serialise::kStreamRead ? value : *field;
  }

  // A member structure through its own serialiser, its address registered for pointers.
  template <typename T>
  void Member(T* member, const char* name, uint32_t nodeType, int32_t (*serialiseFn)(serialise::serialiseStream_s*, T*)) const {
    serialise::RWStructure(stream_, member, name, nodeType, 1, serialiseFn);
  }

  // A registered member whose serialiser the original inlined and which writes nothing but its size.
  template <typename T>
  void SizedMember(T* member, const char* name, uint32_t nodeType) const {
    if (serialise::serialiseStreamRW_BeginStructureX(stream_, member, name, nodeType, 1) != 0) {
      serialise::serialiseStreamSetStructureSizeIfUnset(stream_, sizeof(T));
      if (serialise::serialiseStreamRW_EndStructureX2(stream_) != 0) {
        return;
      }
    }
    serialise::serialiseStreamRW_Failed(stream_, member, sizeof(T));
  }

  void Vec(ml::mlVec* member, const char* name) const { Member(member, name, ml::kTypeIdVec, ml::mlVec_Serialise); }

  // One strategy's state structure, its members written in line: its size, then `body()`. Only a failed begin fails
  // it; the end is not checked.
  template <typename T, typename Body>
  void Block(T* member, const char* name, Body body) const {
    if (serialise::serialiseStreamRW_BeginStructureX(stream_, member, name, kNodeInlined, 0) == 0) {
      serialise::serialiseStreamRW_Failed(stream_, member, sizeof(T));
      return;
    }
    serialise::serialiseStreamSetStructureSizeIfUnset(stream_, sizeof(T));
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream_);
  }

  // The dsList2 of T blocks: `body(block)` for every block.
  template <typename T, typename Body>
  void List(ds::dsList2_s* list, const char* name, Body body) const {
    for (uint8_t* block = ds::dsList2SerialiseInitX(stream_, list, static_cast<int32_t>(sizeof(T)), name); block != nullptr; block = ds::dsList2SerialiseLoopX(stream_, list, block)) {
      body(reinterpret_cast<T*>(block));
    }
  }

  // A dsList2 of avatar pointers.
  void AvatarList(ds::dsList2_s* list, const char* name) const {
    List<Ptr<avatar::avatarInst_s>>(list, name, [&](Ptr<avatar::avatarInst_s>* block) { Pointer(block, "listItem"); });
  }

  // A list of avatars the instance points to, when it has one (present): a read makes the list again first.
  void OwnedAvatarList(Ptr<ds::dsList2_s>* field, uint32_t present, const char* name) const {
    if (stream_->streamType == serialise::kStreamRead && present == 0) {
      *field = nullptr;
    }
    if (present == 0) {
      return;
    }
    if (stream_->streamType == serialise::kStreamRead) {
      *field = static_cast<ds::dsList2_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
    }
    for (uint8_t* block = ds::dsList2SerialiseInitX(stream_, *field, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), name); block != nullptr; block = ds::dsList2SerialiseLoopX(stream_, *field, block)) {
      Pointer(reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block), "avatarPtr");
    }
  }

  // A structure the instance points to, which a read makes again with `make()`.
  template <typename T, typename Make>
  void Owned(Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialiseFn)(serialise::serialiseStream_s*, T*), Make make) const {
    const uint32_t type = stream_->streamType;
    if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
      serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream_, nodeType, name, 1);
      if (node == nullptr) {
        return;
      }
      T* structure = make();
      serialise::serialiseStreamReadBeginStructureX2(stream_, node, structure, name, nodeType);
      *field = structure;
      serialiseFn(stream_, structure);
      serialise::serialiseStreamRW_EndStructureX2(stream_);
      return;
    }
    T* structure = *field;
    if (structure == nullptr) {
      return;
    }
    serialise::serialiseStreamWriteBeginStructureX(stream_, structure, name, nodeType, 1);
    serialiseFn(stream_, structure);
    serialise::serialiseStreamRW_EndStructureX2(stream_);
  }

  // `count` members in a row, `body(i)` for each, with the stream's loop flag set around them.
  template <typename Body>
  void Loop(uint32_t count, Body body) const {
    stream_->isSerialisingLoop = 1;
    for (uint32_t i = 0; i < count; ++i) {
      body(i);
    }
    stream_->isSerialisingLoop = 0;
  }

 private:
  serialise::serialiseStream_s* stream_;
};

// An A* node list a read makes again: cleared.
astar::aStarNodeList_s* NewNodeList() {
  return static_cast<astar::aStarNodeList_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(astar::aStarNodeList_s))));
}

// The selectors, the target handles, the interrupts and the state structures the strategies keep in files of their
// own, each through its own _Serialise.
void SerialiseStrategyParts(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  s.Member(&inst->_selector, "_selector", Node(-22489), entityStrategyPinataSelectorInst_Serialise);
  s.Loop(189, [&](uint32_t i) {
    s.Member(&inst->runtimeTable[i], "runtimeTable", Node(-22490), entityStrategyPinataSelectorEntryInst_Serialise);
  });
  s.Member(&inst->_selectorTryToDoTargets, "_selectorTryToDoTargets", Node(-22498), entityStrategyPinataAnimalSelectorTargets_Serialise);
  s.Member(&inst->_interrupt, "_interrupt", Node(-22516), entityStrategyPinataAnimalInterrupt_Serialise);
  s.Member(&inst->_next, "_next", Node(-22519), entityStrategyPinataAnimalInstNowNext_Serialise);
  s.Member(&inst->_now, "_now", Node(-22519), entityStrategyPinataAnimalInstNowNext_Serialise);
  s.Member(&inst->_prev, "_prev", Node(-22519), entityStrategyPinataAnimalInstNowNext_Serialise);
  s.HandleRef(&inst->targetGroup);
  s.HandleRef(&inst->targetHandle);
  s.Member(&inst->_parent, "_parent", Node(-22509), entityStrategyPinataAnimalParent_Serialise);
  s.Member(&inst->_egg, "_egg", Node(-22526), entityStrategyPinataAnimalEgg_Serialise);
  s.Pointer(&inst->_controller, "_controller");
  s.SizedMember(&inst->_table, "_table", Node(-22494));
  s.Member(&inst->_talkToPlayer, "_talkToPlayer", Node(-22493), entityStrategyPinataAnimalTalkToPlayer_Serialise);
  s.Member(&inst->_trappedAttract, "_trappedAttract", Node(-22492), entityStrategyPinataAnimalTrappedAttract_Serialise);
  s.Member(&inst->_trappedByGate, "_trappedByGate", Node(-22491), entityStrategyPinataAnimalTrappedByGate_Serialise);
  s.Member(&inst->_recreation, "_recreation", Node(-22501), entityStrategyPinataAnimalRecreation_Serialise);
  s.Member(&inst->_pointToPoint, "_pointToPoint", Node(-22504), entityStrategyPinataAnimalPointToPoint_Serialise);
  s.Member(&inst->_investigate, "_investigate", Node(-22515), entityStrategyPinataAnimalInvestigate_Serialise);
  s.Member(&inst->_reactToNearbyInterest, "_reactToNearbyInterest", Node(-22502), entityStrategyPinataAnimalReactToNearbyInterest_Serialise);
  s.Member(&inst->_interactWithHelper, "_interactWithHelper", Node(-22517), entityStrategyPinataAnimalInteractWithHelper_Serialise);
  s.Member(&inst->_helperInteractWithAnimal, "_helperInteractWithAnimal", Node(-22523), entityStrategyPinataAnimalHelperInteractWithAnimal_Serialise);
  s.Member(&inst->_pestSelectBehaviour, "_pestSelectBehaviour", Node(-22506), entityStrategyPinataAnimalPestSelectBehaviour_Serialise);
  s.Member(&inst->_pestTargetItem, "_pestTargetItem", Node(-22507), entityStrategyPinataAnimalPestTargetItem_Serialise);
  s.Member(&inst->_play, "_play", Node(-22505), entityStrategyPinataAnimalPlayCommon_Serialise);
  s.Member(&inst->_pestPoisonAnimal, "_pestPoisonAnimal", Node(-22508), entityStrategyPinataAnimalPestPoisonAnimal_Serialise);
  s.Member(&inst->_subGardenSelectBehaviour, "_subGardenSelectBehaviour", Node(-22495), entityStrategyPinataAnimalSubGardenSelectBehaviour_Serialise);
  s.Member(&inst->_proximity, "_proximity", Node(-22503), entityStrategyPinataAnimalProximity_Serialise);
  s.Member(&inst->_herd, "_herd", Node(-22522), entityStrategyPinataAnimalHerd_Serialise);
  s.Member(&inst->_investigateReaction, "_investigateReaction", Node(-22514), entityStrategyPinataAnimalInvestigateReactionInst_Serialise);
  s.Member(&inst->_lookAt, "_lookAt", Node(-22513), entityStrategyPinataAnimalLookAt_Serialise);
}

// The everyday strategies' state: the cursor chase, fights, directed commands, the feeding and sleeping grounds,
// growing up, wandering, eating and drinking, visiting, escaping, moving, being sick, leaving, climbing and entering.
void SerialiseEverydayStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  s.Block(&inst->_cursor, "_cursor", [&] {
    s.Float(&inst->_cursor.chaseMeter, "chaseMeter");
    s.Float(&inst->_cursor.timeout, "timeout");
  });
  s.Block(&inst->_fight, "_fight", [&] {
    s.Pointer(&inst->_fight.wantedTarget, "wantedTarget");
  });
  s.Block(&inst->_directed, "_directed", [&] {
    s.Member(&inst->_directed.wanted, "wanted", Node(-22533), entityStrategyPinataAnimalDirectedCommand_Serialise);
    s.Member(&inst->_directed.current, "current", Node(-22533), entityStrategyPinataAnimalDirectedCommand_Serialise);
    s.Member(&inst->_directed.pending, "pending", Node(-22533), entityStrategyPinataAnimalDirectedCommand_Serialise);
    s.Bool(&inst->_directed.isSecondAttempt, "isSecondAttempt");
    s.Bool(&inst->_directed.wasTargetReached, "wasTargetReached");
  });
  s.Member(&inst->_moveRequest, "_moveRequest", Node(-22510), entityStrategyPinataAnimalMoveRequestInst_Serialise);
  s.Int(&inst->selected, "selected");
  s.Block(&inst->_feedingGround, "_feedingGround", [&] {
    s.Vec(&inst->_feedingGround.destinationWp, "destinationWp");
  });
  s.Block(&inst->_sleepingGround, "_sleepingGround", [&] {
    s.Vec(&inst->_sleepingGround.destinationWp, "destinationWp");
    s.Pointer(&inst->_sleepingGround.ignoreAvatar, "ignoreAvatar");
  });
  s.Block(&inst->_growUp, "_growUp", [&] {
    entityStrategyPinataAnimalGrowUp_s& growUp = inst->_growUp;
    s.Pointer(&growUp.scaleSpline, "scaleSpline");
    s.Int(&growUp.mode, "mode");
    s.Float(&growUp.cocoonBeginTimer, "cocoonBeginTimer");
    s.Float(&growUp.cocoonGrowTimer, "cocoonGrowTimer");
    s.Float(&growUp.cocoonWaitWhileFinished, "cocoonWaitWhileFinished");
    s.Float(&growUp.timerLength, "timerLength");
    s.Float(&growUp.scaleIncrease, "scaleIncrease");
    s.Float(&growUp.previousScale, "previousScale");
  });
  s.Block(&inst->_wander, "_wander", [&] {
    entityStrategyPinataAnimalWander_s& wander = inst->_wander;
    s.Vec(&wander.destinationWp, "destinationWp");
    s.Bool(&wander.hasRetried, "hasRetried");
    s.Float(&wander.perimeterTimeout, "perimeterTimeout");
    s.Bool(&wander.canCrossReluctant, "canCrossReluctant");
    s.Bool(&wander.canCrossBoundary, "canCrossBoundary");
  });
  s.Block(&inst->_explore, "_explore", [&] {
    s.Vec(&inst->_explore.destinationWp, "destinationWp");
  });
  s.Member(&inst->_exercise, "_exercise", Node(-22524), entityStrategyPinataAnimalExercise_Serialise);
  s.Member(&inst->_scout, "_scout", Node(-22535), entityPinataStrategyAnimalScout_Serialise);
  s.Member(&inst->_smash, "_smash", Node(-22496), entityStrategyPinataAnimalSmash_Serialise);
  s.Member(&inst->_eat, "_eat", Node(-22528), entityStrategyPinataAnimalEat_Serialise);
  s.Member(&inst->_drink, "_drink", Node(-22529), entityStrategyPinataAnimalDrink_Serialise);
  s.Block(&inst->_approachGarden, "_approachGarden", [&] {
    entityStrategyPinataAnimalApproachGarden_s& approach = inst->_approachGarden;
    s.Int(&approach.approachMode, "approachMode");
    s.HandleRef(&approach.handle);
    s.Vec(&approach.startPoint, "startPoint");
    s.Vec(&approach.finalDestination, "finalDestination");
    s.Int(&approach.lastVisitSlot, "lastVisitSlot");
    s.Vec(&approach.lastPos, "lastPos");
    s.Float(&approach.pathTimer, "pathTimer");
    s.XuiHandle(&approach.unblockAlert, "unblockAlert");
  });
  s.Block(&inst->_visit, "_visit", [&] {
    entityStrategyPinataAnimalVisit_s& visit = inst->_visit;
    s.Bool(&visit.hasTriedToVisit, "hasTriedToVisit");
    s.Int(&visit.decisionNum, "decisionNum");
    s.Int(&visit.level, "level");
    s.Short(&visit.eatSweetUniqueId, "eatSweetUniqueId");
    s.Float(&visit.investigateTimer, "investigateTimer");
    s.Float(&visit.tutorialWaitTimer, "tutorialWaitTimer");
  });
  s.Block(&inst->_visitinvestigate, "_visitinvestigate", [&] {
    s.Vec(&inst->_visitinvestigate.targetPos, "targetPos");
  });
  s.Block(&inst->_escape, "_escape", [&] {
    entityStrategyPinataAnimalEscape_s& escape = inst->_escape;
    s.Float(&escape.retryTimer, "retryTimer");
    s.Vec(&escape.scoutDestinationWp, "scoutDestinationWp");
    s.Bool(&escape.hasConsideredObstructions, "hasConsideredObstructions");
    s.Bool(&escape.hasWaitedBeforeTryingToEscape, "hasWaitedBeforeTryingToEscape");
    s.Vec(&escape.exitWp, "exitWp");
    s.Bool(&escape.isExitWpValid, "isExitWpValid");
    s.Vec(&escape.smashTargetSelectionWp, "smashTargetSelectionWp");
    s.Bool(&escape.hasAlreadySmashed, "hasAlreadySmashed");
  });
  s.Member(&inst->_move, "_move", Node(-22512), entityStrategyPinataAnimalMove_Serialise);
  s.Block(&inst->_sick, "_sick", [&] {
    s.Int(&inst->_sick.approachRetries, "approachRetries");
  });
  s.Block(&inst->_exit, "_exit", [&] {
    entityStrategyPinataAnimalExit_s& exit = inst->_exit;
    s.Int(&exit.exitHub, "exitHub");
    s.Bool(&exit.useSpecificHub, "useSpecificHub");
    s.Bool(&exit.doneScouting, "doneScouting");
    s.Bool(&exit.doingSmashing, "doingSmashing");
    s.Bool(&exit.hasTriedSick, "hasTriedSick");
    s.HandleRef(&exit.handle);
    s.Bool(&exit.wantToExitFromForest, "wantToExitFromForest");
    s.Bool(&exit.flyingToExit, "flyingToExit");
    s.Float(&exit.warningTimer, "warningTimer");
    s.Float(&exit.retryLeaveTrapTimer, "retryLeaveTrapTimer");
    s.Int(&exit.warningsGiven, "warningsGiven");
    s.Bool(&exit.hasCalledRuffian, "hasCalledRuffian");
    s.Float(&exit.destructTimer, "destructTimer");
    s.Bool(&exit.retriedTrapped, "retriedTrapped");
    s.Float(&exit.nonResidentTimer, "nonResidentTimer");
    s.Bool(&exit.checkResidency, "checkResidency");
    s.Float(&exit.cameFromTrapTimer, "cameFromTrapTimer");
    s.Bool(&exit.wasForceExitSetOnFirstEverInit, "wasForceExitSetOnFirstEverInit");
    s.Bool(&exit.hasEverInit, "hasEverInit");
    s.Bool(&exit.hasTriedReluctantSurfaces, "hasTriedReluctantSurfaces");
  });
  s.Block(&inst->_climb, "_climb", [&] {
    s.Loop(3, [&](uint32_t i) {
      s.Pointer(&inst->_climb.prevNode[i], "prevNode");
    });
    s.Pointer(&inst->_climb.lastTree, "lastTree");
  });
  s.Block(&inst->_lookInGarden, "_lookInGarden", [&] {
    s.Bool(&inst->_lookInGarden.doneToday, "doneToday");
  });
  s.Block(&inst->_enter, "_enter", [&] {
    s.Bool(&inst->_enter.success, "success");
  });
}

// A resident's state: becoming resident, evolving, its audience, its own food source, its timers, trampling, the lawn
// border, gifts, shopping and its baby.
void SerialiseResidentStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst, app::appScene_s* scene) {
  s.Member(&inst->_becomeResident, "_becomeResident", Node(-22534), entityStrategyPinataAnimalBecomeResident_Serialise);
  s.Member(&inst->_evolve, "_evolve", Node(-22525), entityStrategyPinataAnimalEvolve_Serialise);
  s.Int(&inst->subState, "subState");
  s.Int(&inst->walkMode, "walkMode");
  s.Int(&inst->audienceCount, "audienceCount");
  s.Float(&inst->invitingAudienceTimer, "invitingAudienceTimer");
  s.Vec(&inst->audiencePosition, "audiencePosition");
  // The food source an animal is for others, made again by a read: a blank one from the scene's food sources.
  s.Owned(&inst->_selfFoodSource, "_selfFoodSource", kNodeFoodSource, scene::scenePinataFoodSource_Serialise, [&] { return scene::scenePinataFoodSourceInsertBlankX(app::appSceneGetPinataFoodSources(scene), -1); });
  s.Float(&inst->sleepTimer, "sleepTimer");
  s.Float(&inst->idTimer, "idTimer");
  s.Bool(&inst->beingWatered, "beingWatered");
  s.Float(&inst->generalTimer, "generalTimer");
  s.Float(&inst->surfaceHappinessTimer, "surfaceHappinessTimer");
  s.Block(&inst->_trample, "_trample", [&] {
    s.Int(&inst->_trample.enabledMask, "enabledMask");
  });
  s.HandleRef(&inst->handle_1360);
  s.Block(&inst->_seedLawnBorder, "_seedLawnBorder", [&] {
    s.Vec(&inst->_seedLawnBorder.lastSeededPos, "lastSeededPos");
    s.Pointer(&inst->_seedLawnBorder.currentSeed, "currentSeed");
  });
  s.Block(&inst->_waterLawnBorder, "_waterLawnBorder", [&] {
    s.Pointer(&inst->_waterLawnBorder.node, "node");
  });
  s.Block(&inst->_leaveGiftForSeedos, "_leaveGiftForSeedos", [&] {
    s.Pointer(&inst->_leaveGiftForSeedos.gift, "gift");
  });
  s.Block(&inst->_goShopping, "_goShopping", [&] {
    s.Pointer(&inst->_goShopping.shoppingBasket, "shoppingBasket");
  });
  s.Block(&inst->_protectBaby, "_protectBaby", [&] {
    s.Pointer(&inst->_protectBaby.baby, "baby");
    s.Pointer(&inst->_protectBaby.smashTarget, "smashTarget");
  });
  s.Block(&inst->_harvestVegetables, "_harvestVegetables", [&] {
    s.Pointer(&inst->_harvestVegetables.node, "node");
  });
  s.Block(&inst->_babyTrapped, "_babyTrapped", [&] {
    s.Float(&inst->_babyTrapped.retryTimer, "retryTimer");
    s.Float(&inst->_babyTrapped.happyMeterEventTimer, "happyMeterEventTimer");
  });
}

// The errands' state: going home, mining, sleeping, the helpers' props and contracts, hunting, the stork's egg,
// swimming, Seedos' inspections and throws, the party return and the reactions to the spade and the watering can.
void SerialiseErrandStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  // The three avatar lists of _goHome live outside the instance: the original saves their guest addresses as ints, to
  // say which lists there are, and a read makes those lists again before their avatars. Natively a list there is
  // saved as 1.
  s.Block(&inst->_goHome, "_goHome", [&] {
    entityStrategyPinataAnimalGoHome_s& goHome = inst->_goHome;
    uint32_t present[3] = {goHome.homeList != nullptr ? 1u : 0u, goHome.nextHomeList != nullptr ? 1u : 0u, goHome.visitedHomeList != nullptr ? 1u : 0u};
    s.Int(&present[0], "&toBeSerialised->_goHome.homeList");
    s.Int(&present[1], "&toBeSerialised->_goHome.nextHomeList");
    s.Int(&present[2], "&toBeSerialised->_goHome.visitedHomeList");
    s.OwnedAvatarList(&goHome.homeList, present[0], "homeList");
    s.OwnedAvatarList(&goHome.nextHomeList, present[1], "nextHomeList");
    s.OwnedAvatarList(&goHome.visitedHomeList, present[2], "visitedHomeList");
    s.Float(&goHome.searchTimer, "searchTimer");
    s.Int(&goHome.checkOldIdx, "checkOldIdx");
    s.Pointer(&goHome.anyHome, "anyHome");
    s.Vec(&goHome.lastDestinationBODGE, "lastDestinationBODGE");
  });
  s.Block(&inst->_goMining, "_goMining", [&] {
    entityStrategyPinataAnimalGoMining_s& mining = inst->_goMining;
    s.Float(&mining.itemProductionTimer, "itemProductionTimer");
    s.Float(&mining.itemDelayTimer, "itemDelayTimer");
    s.ResetOnRead(&mining.unknown_08, 0u);
    s.ResetOnRead(&mining.unknown_0C, -1);
    s.Vec(&mining.mudFlyPos, "mudFlyPos");
    s.Vec(&mining.mudFlyVel, "mudFlyVel");
    s.Pointer(&mining.createdAvatar, "createdAvatar");
    s.Tag(&mining.createdAvatarTag, "createdAvatarTag");
    s.Vec(&mining.createdAvatarPos, "createdAvatarPos");
    s.Vec(&mining.createdAvatarScale, "createdAvatarScale");
  });
  s.Block(&inst->_sleep, "_sleep", [&] {
    s.Bool(&inst->_sleep.floating, "floating");
    s.Float(&inst->_sleep.disturbedTimer, "disturbedTimer");
  });
  s.Block(&inst->_helperGiveProp, "_helperGiveProp", [&] {
    s.Pointer(&inst->_helperGiveProp.prop, "prop");
  });
  s.Block(&inst->_helperEnterGarden, "_helperEnterGarden", [&] {
    entityStrategyPinataAnimalHelperEnterGarden_s& enter = inst->_helperEnterGarden;
    s.Bool(&enter.isWaitingForPath, "isWaitingForPath");
    s.Pointer(&enter.contractToCollect, "contractToCollect");
    s.Int(&enter.timesTriedToCollectContract, "timesTriedToCollectContract");
    s.Float(&enter.retryContractTimer, "retryContractTimer");
  });
  s.Block(&inst->_hunt, "_hunt", [&] {
    s.Pointer(&inst->_hunt.preyAnimalFoodSource, "preyAnimalFoodSource");
  });
  s.Block(&inst->_fightAudience, "_fightAudience", [&] {
    s.Pointer(&inst->_fightAudience.fightAudience, "fightAudience");
  });
  s.Block(&inst->_storkDeliverEgg, "_storkDeliverEgg", [&] {
    entityStrategyPinataAnimalStorkDeliverEgg_s& stork = inst->_storkDeliverEgg;
    s.Pointer(&stork.egg, "egg");
    s.Tag(&stork.houseTag, "houseTag");
    s.HandleRef(&stork.handle);
    s.Bool(&stork.sentHomeProblemPip, "sentHomeProblemPip");
  });
  s.Block(&inst->_walkFromEgg, "_walkFromEgg", [&] {
    s.HandleRef(&inst->_walkFromEgg.handle);
  });
  s.Block(&inst->_goSwimming, "_goSwimming", [&] {
    s.Pointer(&inst->_goSwimming.waterNodes, "waterNodes");
    s.Int(&inst->_goSwimming.countDown, "countDown");
  });
  s.Block(&inst->_seedosInspectPlants, "_seedosInspectPlants", [&] {
    s.AvatarList(&inst->_seedosInspectPlants.visitedPlantsList, "visitedPlantsList");
    s.Int(&inst->_seedosInspectPlants.numInspectionsLeft, "numInspectionsLeft");
    s.Pointer(&inst->_seedosInspectPlants.currentPlant, "currentPlant");
  });
  s.Block(&inst->_seedosWarpToPerimeter, "_seedosWarpToPerimeter", [&] {
    entityStrategyPinataAnimalSeedosWarpToPerimeter_s& warp = inst->_seedosWarpToPerimeter;
    s.Owned(&warp.warpNodeList, "warpNodeList", kNodeAStarNodeList, astar::aStarNodeList_Serialise, NewNodeList);
    s.Float(&warp.timeTilNextNode, "timeTilNextNode");
    s.Float(&warp.interval, "interval");
    s.Vec(&warp.destinationInPerimeter, "destinationInPerimeter");
  });
  s.Block(&inst->_returnFromParty, "_returnFromParty", [&] {
    s.Int(&inst->_returnFromParty.approachMode, "approachMode");
    s.Float(&inst->_returnFromParty.retryTimer, "retryTimer");
    s.Float(&inst->_returnFromParty.returnTimer, "returnTimer");
  });
  s.Block(&inst->_returnToGarden, "_returnToGarden", [&] {
    s.Vec(&inst->_returnToGarden.destinationWp, "destinationWp");
    s.Float(&inst->_returnToGarden.timeout, "timeout");
  });
  s.Block(&inst->_seedosThrowWeeds, "_seedosThrowWeeds", [&] {
    s.Int(&inst->_seedosThrowWeeds.numWeedSeeds, "numWeedSeeds");
    s.Tag(&inst->_seedosThrowWeeds.weedTag, "weedTag");
  });
  s.Block(&inst->_seedosThrowSeed, "_seedosThrowSeed", [&] {
    s.Tag(&inst->_seedosThrowSeed.seedTag, "seedTag");
  });
  s.Block(&inst->_seedosWaitForPlayerTalk, "_seedosWaitForPlayerTalk", [&] {
    s.Int(&inst->_seedosWaitForPlayerTalk.numWaitsLeft, "numWaitsLeft");
  });
  const auto reactToTool = [&](entityStrategyPinataAnimalReactToTool_s* react, const char* name, const char* counterName) {
    s.Block(react, name, [&] {
      s.Loop(4, [&](uint32_t i) {
        s.Int(&react->numberOfTimes[i], counterName);
      });
      s.XuiHandle(&react->alertHandle, "alertHandle");
      s.Bool(&react->propTaken, "propTaken");
      s.Bool(&react->hasSpoken, "hasSpoken");
      s.Bool(&react->hasAppliedCursorLocks, "hasAppliedCursorLocks");
      s.Bool(&react->shouldReleaseCursorLocks, "shouldReleaseCursorLocks");
    });
  };
  reactToTool(&inst->_reactToSpadeHit, "_reactToSpadeHit", "numberOfTimesHit");
  reactToTool(&inst->_reactToWateringCan, "_reactToWateringCan", "numberOfTimesWatered");
}

// The home the animal uses, breaking out of a trap, weeding and moping.
void SerialiseHomeAndWeedStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  s.Block(&inst->_home, "_home", [&] {
    entityStrategyPinataAnimalHome_s& home = inst->_home;
    s.Pointer(&home.target, "target");
    s.HandleRef(&home.handle);
    s.Bool(&home.isFlyApproachingEntryTarget, "isFlyApproachingEntryTarget");
    s.Int(&home.requiredBeds, "requiredBeds");
    s.Bool(&home.walkToFreeSpaceOnExit, "walkToFreeSpaceOnExit");
    s.Bool(&home.hasEntered, "hasEntered");
    s.Bool(&home.canKickEntryTargetUsers, "canKickEntryTargetUsers");
    s.Bool(&home.mustLandAfterExit, "mustLandAfterExit");
    s.Bool(&home.highPriority, "highPriority");
    s.Block(&home._aStarZone, "_aStarZone", [&] {
      s.Bool(&home._aStarZone.isRegistered, "isRegistered");
      s.Vec(&home._aStarZone.wp, "wp");
      s.Float(&home._aStarZone.radius, "radius");
    });
  });
  s.Block(&inst->_trappedBreakout, "_trappedBreakout", [&] {
    s.Pointer(&inst->_trappedBreakout.smashTarget, "smashTarget");
  });
  s.Block(&inst->_weed, "_weed", [&] {
    entityStrategyPinataAnimalWeed_s& weed = inst->_weed;
    s.Float(&weed.dx, "dx");
    s.Float(&weed.dz, "dz");
    s.Vec(&weed.startingPoint, "startingPoint");
    s.Vec(&weed.endOfRowPoint, "endOfRowPoint");
    s.Vec(&weed.startOfNextRowPoint, "startOfNextRowPoint");
    s.Vec(&weed.finalEndPoint, "finalEndPoint");
    s.Vec(&weed.firstPoint, "firstPoint");
    s.Vec(&weed.secondPoint, "secondPoint");
    s.Bool(&weed.tryNewRowNextTick, "tryNewRowNextTick");
    s.Bool(&weed.tryStartPointNextTick, "tryStartPointNextTick");
    s.Bool(&weed.weeding, "weeding");
    s.AvatarList(&weed.plantsConsidered, "plantsConsidered");
    s.AvatarList(&weed.plantsToKill, "plantsToKill");
    s.Pointer(&weed.plantToKill, "plantToKill");
    s.Bool(&weed.justKillIt, "justKillIt");
    s.Bool(&weed.plantRemoved, "plantRemoved");
    s.Vec(&weed.lastSearchPoint, "lastSearchPoint");
  });
  s.Block(&inst->_wretched, "_wretched", [&] {
    entityStrategyPinataAnimalWretched_s& wretched = inst->_wretched;
    s.Vec(&wretched.vecInsideGarden, "vecInsideGarden");
    s.Vec(&wretched.vecOutsideGarden, "vecOutsideGarden");
    s.Float(&wretched.mopeTimer, "mopeTimer");
    s.Float(&wretched.leaveChance, "leaveChance");
    s.Bool(&wretched.leaving, "leaving");
  });
}

// The garden helpers' and the villains' state: harvesting, guarding, watering, the doctor, the tinker, collecting
// sick animals, Dastardos and his ruffians, grooming, fights, burning, vandalising and stealing sweets.
void SerialiseHelperStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  s.Block(&inst->_harvest, "_harvest", [&] {
    s.Pointer(&inst->_harvest.itemToCollect, "itemToCollect");
    s.Bool(&inst->_harvest.harvesting, "harvesting");
    s.Vec(&inst->_harvest.lastSearchPoint, "lastSearchPoint");
    s.Float(&inst->_harvest.preppingTimer, "preppingTimer");
  });
  s.Block(&inst->_guard, "_guard", [&] {
    entityStrategyPinataAnimalGuard_s& guard = inst->_guard;
    s.Pointer(&guard.objectToGuard, "objectToGuard");
    s.Int(&guard.currentCorner, "currentCorner");
    s.Bool(&guard.clockwise, "clockwise");
    s.Pointer(&guard.pinataToScare, "pinataToScare");
    s.Pointer(&guard.pinataScared, "pinataScared");
    s.Pointer(&guard.gkToGreet, "gkToGreet");
    s.Pointer(&guard.gkGreeted, "gkGreeted");
    s.Bool(&guard.isGreeter, "isGreeter");
    s.Int(&guard.conversation, "conversation");
    s.Float(&guard.searchTimer, "searchTimer");
    s.Bool(&guard.playPatrolAnim, "playPatrolAnim");
    s.Float(&guard.animTimer, "animTimer");
    s.Bool(&guard.speechStarted, "speechStarted");
    if (s.stream()->streamType == serialise::kStreamRead) {
      guard.speechPhrase = nullptr;
    }
  });
  s.Block(&inst->_water, "_water", [&] {
    s.List<entityStrategyPinataAnimalIdWaterPlantRef_s>(&inst->_water.plantList, "plantList", [&](entityStrategyPinataAnimalIdWaterPlantRef_s* block) {
      entityStrategyPinataAnimalIdWaterPlantRef_Serialise(s.stream(), block);
    });
    s.Pointer(&inst->_water.plantToWater, "plantToWater");
    s.Int(&inst->_water.numEmptySearches, "numEmptySearches");
  });
  s.Block(&inst->_doctorCallout, "_doctorCallout", [&] {
    entityStrategyPinataAnimalDoctorCallout_s& doctor = inst->_doctorCallout;
    s.Float(&doctor.dx, "dx");
    s.Float(&doctor.dz, "dz");
    s.Vec(&doctor.endOfRowPoint, "endOfRowPoint");
    s.Vec(&doctor.startOfNextRowPoint, "startOfNextRowPoint");
    s.Bool(&doctor.callout, "callout");
    s.Vec(&doctor.lastSearchPoint, "lastSearchPoint");
    s.Bool(&doctor.doctorWasDirectedtoPatient, "doctorWasDirectedtoPatient");
    s.XuiHandle(&doctor.alertHandle, "alertHandle");
    s.Int(&doctor.alertId, "alertId");
    s.Int(&doctor.healCost, "healCost");
    s.Float(&doctor.giveUpOnPatientTimer, "giveUpOnPatientTimer");
    s.Float(&doctor.cantReachPatientRetryTimer, "cantReachPatientRetryTimer");
    s.Bool(&doctor.complainingAboutPatientAccess, "complainingAboutPatientAccess");
    s.Vec(&doctor.lastPosition, "lastPosition");
    s.Float(&doctor.notMovedTimer, "notMovedTimer");
    s.Float(&doctor.notMovedWarningTimer, "notMovedWarningTimer");
    s.Bool(&doctor.notMovedTrackerDisabled, "notMovedTrackerDisabled");
    s.Bool(&doctor.notMovedDisplayingWarning, "notMovedDisplayingWarning");
    s.Byte(&doctor.waitingForPlayer, "waitingForPlayer");
  });
  s.Block(&inst->_tinker, "_tinker", [&] {
    entityStrategyPinataAnimalTinker_s& tinker = inst->_tinker;
    s.XuiHandle(&tinker.alertHandle, "alertHandle");
    s.Int(&tinker.alertId, "alertId");
    s.Int(&tinker.tinkerCost, "tinkerCost");
    s.Enum(&tinker.serviceLevel, "serviceLevel");
    s.Pointer(&tinker.target, "target");
    s.Bool(&tinker.tinkerWasDirectedToTinkerAvatar, "tinkerWasDirectedToTinkerAvatar");
    s.Float(&tinker.giveUpOnTinkerAvatarTimer, "giveUpOnTinkerAvatarTimer");
    s.Float(&tinker.cantReachTinkerAvatarRetryTimer, "cantReachTinkerAvatarRetryTimer");
    s.Float(&tinker.playerHasPickedUpAvatarTimeout, "playerHasPickedUpAvatarTimeout");
    s.Bool(&tinker.complainingAboutTinkerAvatarAccess, "complainingAboutTinkerAvatarAccess");
    s.ResetOnRead(&tinker.effectHandle, 0xFFFFFFFFu);
    s.Byte(&tinker.waitingForPlayer, "waitingForPlayer");
  });
  s.Block(&inst->_collectSickAnimal, "_collectSickAnimal", [&] {
    entityStrategyPinataAnimalCollectSickAnimal_s& collect = inst->_collectSickAnimal;
    s.Pointer(&collect.sickAnimal, "sickAnimal");
    s.Pointer(&collect.lifeSweet, "lifeSweet");
    s.Tag(&collect.lifeSweetTag, "lifeSweetTag");
    s.Tag(&collect.animalTag, "animalTag");
    s.Vec(&collect.destinationPos, "destinationPos");
    s.Vec(&collect.acceleration, "acceleration");
    s.Vec(&collect.lastSweetPos, "lastSweetPos");
    s.Vec(&collect.velocity, "velocity");
    s.Float(&collect.delayBeforeCollectingSweets, "delayBeforeCollectingSweets");
    s.Float(&collect.collectionDistanceSqr, "collectionDistanceSqr");
    s.Float(&collect.previousDistToDestSqr, "previousDistToDestSqr");
  });
  s.Block(&inst->_dastardosApproachSickAnimal, "_dastardosApproachSickAnimal", [&] {
    s.Bool(&inst->_dastardosApproachSickAnimal.isWhacked, "isWhacked");
  });
  s.Block(&inst->_dastardosReturnHome, "_dastardosReturnHome", [&] {
    s.Bool(&inst->_dastardosReturnHome.isWhacked, "isWhacked");
  });
  s.Block(&inst->_dastardosRemovePaintFromDoor, "_dastardosRemovePaintFromDoor", [&] {
    s.Vec(&inst->_dastardosRemovePaintFromDoor.doorPosition, "doorPosition");
  });
  s.Block(&inst->_dastardosInterupted, "_dastardosInterupted", [&] {
    s.Pointer(&inst->_dastardosInterupted.interuptingActor, "interuptingActor");
    s.Float(&inst->_dastardosInterupted.interruptedDuration, "interruptedDuration");
    s.Tag(&inst->_dastardosInterupted.tag, "tag");
  });
  s.Block(&inst->_dastardosRewardPests, "_dastardosRewardPests", [&] {
    s.Pointer(&inst->_dastardosRewardPests.pestToBeRewarded, "pestToBeRewarded");
    s.Bool(&inst->_dastardosRewardPests.doSomethingElse, "doSomethingElse");
  });
  s.Block(&inst->_dastardosTalkToRuffians, "_dastardosTalkToRuffians", [&] {
    s.Vec(&inst->_dastardosTalkToRuffians.destPos, "destPos");
    s.Float(&inst->_dastardosTalkToRuffians.remainingTalkTime, "remainingTalkTime");
  });
  s.Block(&inst->_groom, "_groom", [&] {
    s.Pointer(&inst->_groom.waterNodes, "waterNodes");
  });
  s.Block(&inst->_pickFight, "_pickFight", [&] {
    s.Pointer(&inst->_pickFight.target, "target");
  });
  s.Block(&inst->_ruffianFreeHelper, "_ruffianFreeHelper", [&] {
    s.Float(&inst->_ruffianFreeHelper.ruffianLeavingHitSphereRadius, "ruffianLeavingHitSphereRadius");
    s.Float(&inst->_ruffianFreeHelper.ignoreAvatarSearchRadius, "ignoreAvatarSearchRadius");
  });
  s.Block(&inst->_burning, "_burning", [&] {
    s.ResetOnRead(&inst->_burning.unknown_00, 0u);
  });
  s.Block(&inst->_vandalise, "_vandalise", [&] {
    s.Pointer(&inst->_vandalise.target, "target");
    s.Pointer(&inst->_vandalise.attachedAvatar, "attachedAvatar");
    s.Int(&inst->_vandalise.totalCoinValue, "totalCoinValue");
    s.Vec(&inst->_vandalise.targetPos, "targetPos");
  });
  s.Block(&inst->_steal, "_steal", [&] {
    entityStrategyPinataAnimalSteal_s& steal = inst->_steal;
    s.Int(&steal.sneaksToDo, "sneaksToDo");
    s.Bool(&steal.startingSneak, "startingSneak");
    s.Bool(&steal.isSmashing, "isSmashing");
    s.Float(&steal.approachDistance, "approachDistance");
    s.AvatarList(&steal.sweetsToCollect, "sweetsToCollect");
    s.List<ml::mlVec>(&steal.sweetsStartPos, "sweetsStartPos", [&](ml::mlVec* block) {
      s.Vec(block, "sweetVel");
    });
    s.Vec(&steal.mouthPos, "mouthPos");
    s.Int(&steal.suckStartTick, "suckStartTick");
    s.Member(&steal.collectSweetEmitterAid, "collectSweetEmitterAid", kNodeAssetIdString, +[](serialise::serialiseStream_s* stream, char (*aid)[128]) { return audio::assetIdText_Serialise(stream, *aid); });
    s.Float(&steal.furthestSweetDistance, "furthestSweetDistance");
    s.Float(&steal.ticksToEat, "ticksToEat");
  });
}

// The remaining strategies' state (building, money, special abilities, romance sweets, pests, roaming, being caught,
// tricks, toy pods, coins), then what the strategies share and the instance's own flags.
void SerialiseSpecialStates(InstSerialiser& s, entityStrategyPinataAnimalInst_s* inst) {
  s.Block(&inst->_build, "_build", [&] {
    s.Bool(&inst->_build.waitingForDoorToClose, "waitingForDoorToClose");
  });
  s.Block(&inst->_dastardosGiveOrdersToRuffians, "_dastardosGiveOrdersToRuffians", [&] {
    s.Vec(&inst->_dastardosGiveOrdersToRuffians.posRuffian, "posRuffian");
    s.Vec(&inst->_dastardosGiveOrdersToRuffians.posDedosHouse, "posDedosHouse");
  });
  s.Block(&inst->_beingGivenMoney, "_beingGivenMoney", [&] {
    entityStrategyPinataAnimalBeingGivenMoney_s& money = inst->_beingGivenMoney;
    s.Pointer(&money.coin, "coin");
    s.Int(&money.amount, "amount");
    s.Bool(&money.hasSpoken, "hasSpoken");
    s.XuiHandle(&money.alertHandle, "alertHandle");
    s.Bool(&money.canTalk, "canTalk");
    s.ResetOnRead(&money.unknown_14, 0u);
    s.Float(&money.timeTilCollectCoin, "timeTilCollectCoin");
  });
  s.Block(&inst->_specialAbility, "_specialAbility", [&] {
    s.AssetPointer(&inst->_specialAbility.abilityParams, "abilityParams");
    s.Pointer(&inst->_specialAbility.target, "target");
  });
  s.Block(&inst->_specialAbilityAuto, "_specialAbilityAuto", [&] {
    s.Pointer(&inst->_specialAbilityAuto.target, "target");
  });
  s.Block(&inst->_getRomanceSweets, "_getRomanceSweets", [&] {
    s.Vec(&inst->_getRomanceSweets.storedWp, "storedWp");
  });
  s.Block(&inst->_trampleRuffian, "_trampleRuffian", [&] {
    s.Pointer(&inst->_trampleRuffian.target, "target");
  });
  s.Block(&inst->_flyAround, "_flyAround", [&] {
    s.Bool(&inst->_flyAround.aborted, "aborted");
    s.Enum(&inst->_flyAround.flyRegion, "flyRegion");
  });
  s.Block(&inst->_helperAlert, "_helperAlert", [&] {
    s.Float(&inst->_helperAlert.lastOutOfWorkAlert, "lastOutOfWorkAlert");
  });
  s.Block(&inst->_excludedSurfacePanic, "_excludedSurfacePanic", [&] {
    s.Vec(&inst->_excludedSurfacePanic.reformWp, "reformWp");
  });
  s.Block(&inst->_inPlayerFocus, "_inPlayerFocus", [&] {
    s.Enum(&inst->_inPlayerFocus.previousStrategy, "previousStrategy");
  });
  s.Block(&inst->_immobilised, "_immobilised", [&] {
    s.Pointer(&inst->_immobilised.immobiliser, "immobiliser");
  });
  s.Block(&inst->_pestBreakProduce, "_pestBreakProduce", [&] {
    s.Vec(&inst->_pestBreakProduce.targetItemOriginalWp, "targetItemOriginalWp");
  });
  s.Block(&inst->_pestFillInPond, "_pestFillInPond", [&] {
    s.Int(&inst->_pestFillInPond.coughUpsRemaining, "coughUpsRemaining");
    s.Vec(&inst->_pestFillInPond.targetWaterNodeWp, "targetWaterNodeWp");
    s.Owned(&inst->_pestFillInPond.waterNodeList, "waterNodeList", kNodeAStarNodeList, astar::aStarNodeList_Serialise, NewNodeList);
  });
  s.Block(&inst->_pestRemoveSurface, "_pestRemoveSurface", [&] {
    s.Int(&inst->_pestRemoveSurface.attemptsRemaining, "attemptsRemaining");
    s.Vec(&inst->_pestRemoveSurface.targetNodeWp, "targetNodeWp");
    s.Owned(&inst->_pestRemoveSurface.targetSurfaceNodeList, "targetSurfaceNodeList", kNodeAStarNodeList, astar::aStarNodeList_Serialise, NewNodeList);
  });
  s.Block(&inst->_roamSubGarden, "_roamSubGarden", [&] {
    entityStrategyPinataAnimalRoamSubGarden_s& roam = inst->_roamSubGarden;
    s.Int(&roam.roamCount, "roamCount");
    s.Bool(&roam.positionFound, "positionFound");
    s.Vec(&roam.position, "position");
    s.Float(&roam.baitTimer, "baitTimer");
    s.Float(&roam.baitTimerReset, "baitTimerReset");
    s.Bool(&roam.baitFound, "baitFound");
    s.Pointer(&roam.bait, "bait");
    s.Pointer(&roam.trap, "trap");
  });
  s.Block(&inst->_getCaught, "_getCaught", [&] {
    entityStrategyPinataAnimalGetCaught_s& caught = inst->_getCaught;
    s.Float(&caught.timer, "timer");
    s.Vec(&caught.startPos, "startPos");
    s.Vec(&caught.startScale, "startScale");
    s.Vec(&caught.endPos, "endPos");
    s.Vec(&caught.endScale, "endScale");
    s.Vec(&caught.deltaPos, "deltaPos");
    s.Vec(&caught.deltaScale, "deltaScale");
  });
  s.Block(&inst->_performTrick, "_performTrick", [&] {
    s.Enum(&inst->_performTrick.trick, "trick");
  });
  s.Block(&inst->_useToyPod, "_useToyPod", [&] {
    s.Pointer(&inst->_useToyPod.pod, "pod");
    s.Bool(&inst->_useToyPod.wasDirected, "wasDirected");
  });
  s.Block(&inst->_collectCoins, "_collectCoins", [&] {
    s.AvatarList(&inst->_collectCoins.coinList, "coinList");
    s.Pointer(&inst->_collectCoins.selectedCoin, "selectedCoin");
  });
  s.Block(&inst->_turnAnimalIntoCoins, "_turnAnimalIntoCoins", [&] {
    s.Pointer(&inst->_turnAnimalIntoCoins.selectedAnimal, "selectedAnimal");
  });
  s.Member(&inst->sharedPersistentData, "sharedPersistentData", Node(-22497), entityStrategyPinataAnimalSharedPersistentData_Serialise);
  s.Bool(&inst->isUnavailableForInteractionExtra, "isUnavailableForInteractionExtra");
  s.Bool(&inst->dontSwapTargetHandles, "dontSwapTargetHandles");
  s.Float(&inst->restTimer, "restTimer");
  s.Bool(&inst->isBeingDirectedTo, "isBeingDirectedTo");
  s.Bool(&inst->sceneEnded, "sceneEnded");
}

}  // namespace

// entityStrategyPinataAnimalInst_Serialise(stream, inst): the running state of a pinata animal's strategies for a save
// or a load: the selectors and the strategy parts, then the state structure of every strategy the animal can follow,
// by name, then the flags the strategies share. Runtime state is left out or reset by a read (the tables, the load
// units, some timers). Native only: an animal in a custom strategy is written as one about to stop standing about, so
// the save loads without the mod (strategy_animal.h), with what it was doing in a structure beside the game's own
// (strategy_save.h). Always 1.
int32_t entityStrategyPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInst_s* inst) {
  app::appScene_s* scene = Actor(inst)->scene;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalInst_s));
  const custom::SaveScope saved(stream, inst);
  InstSerialiser s(stream);
  SerialiseStrategyParts(s, inst);
  SerialiseEverydayStates(s, inst);
  SerialiseResidentStates(s, inst, scene);
  SerialiseErrandStates(s, inst);
  SerialiseHomeAndWeedStates(s, inst);
  SerialiseHelperStates(s, inst);
  SerialiseSpecialStates(s, inst);
  custom::SerialiseKept(stream, inst);
  return 1;
}
DETIP_NATIVE(sub_824B6060, entityStrategyPinataAnimalInst_Serialise);

// An animal strategy's party time (+0x1480, _returnFromParty.returnTimer: seconds away at a party). Written inline.
float* entityStrategyPinataAnimalGetPartyTime(actor::actorStrategyInst_s* strategy) {
  return &reinterpret_cast<entityStrategyPinataAnimalInst_s*>(strategy)->_returnFromParty.returnTimer;
}

}  // namespace detip::native::entity
