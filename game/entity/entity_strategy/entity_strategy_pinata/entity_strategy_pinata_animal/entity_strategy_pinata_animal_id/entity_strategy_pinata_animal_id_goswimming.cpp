// entity_strategy_pinata_animal_id_goswimming, native: the GoSwimming strategy: an animal goes for a swim.

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr uint32_t kSubStateWalkToWater = 3;
constexpr uint32_t kSubStateStart = 90;
constexpr uint32_t kSubStateSwim = 102;
constexpr uint32_t kSubStateRest = 151;
constexpr int32_t kStrategyIdGoSwimming = 1112;

// The A* surface bits of water.
constexpr uint32_t kSurfaceWater = 0x01800000;
constexpr uint8_t kSurfaceShallows = 23;
constexpr uint8_t kSurfaceDeepWater = 24;

// The juice's runtime flags (juice +540): 0x200 for an animal that can swim.
constexpr uint32_t kCanSwim = 0x200;

// The body's flags: flying, tired, and wanting a swim (in the garden).
constexpr uint32_t kBodyFlies = 1053;
constexpr uint32_t kBodyTired = 1120;
constexpr uint32_t kBodyInGarden = 1139;

// The body flag byte and bit that let a rest follow a lap (body +196's +6, 0x20).
constexpr uint32_t kRestAllowedByte = 6;
constexpr uint8_t kRestAllowedBit = 0x20;

constexpr float kWaterSearchRadius = 300.0f;  // 0x821614D4
constexpr float kNearWater = 200.0f;
constexpr float kLapsLong = 20.0f;
constexpr float kLapsMin = 5.0f;
constexpr float kGiveUpSeconds = 10.0f;
constexpr float kRestChance = 0.2f;
constexpr float kRestMin = 5.0f;
constexpr float kRestMax = 20.0f;

// The swim given up: blocked for 10 seconds and something else picked.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdGoSwimming, kGiveUpSeconds);
  DoSomething(strategy);
}

// The water node list destroyed and freed.
void FreeWaterNodes(astar::aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

// An animal (tag class 0 or 2) with a body that is not tired.
bool IsRestedAnimal(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  return (tagClass == 0 || tagClass == 2) && body != nullptr && FlagAt(body, kBodyTired) == 0;
}

// meUpdateWaterNodeList(strategy, actor, radius): the A* water nodes within radius of the animal replace the old list.
void meUpdateWaterNodeList(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, float radius) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  astar::aStarNodeList_s* old = strategy->_goSwimming.waterNodes;
  if (old != nullptr) {
    FreeWaterNodes(old);
  }
  strategy->_goSwimming.waterNodes = scene::sceneAStarListGrabNodesWithSurfaceType(app::appSceneGetAStar(actor->scene), &pos, radius, kSurfaceWater);
}
DETIP_NATIVE(sub_82465250, meUpdateWaterNodeList);

}  // namespace

// entityStrategyPinataAnimalIdGoSwimmingRelease(strategy): the water node list freed.
void entityStrategyPinataAnimalIdGoSwimmingRelease(entityStrategyPinataAnimalInst_s* strategy) {
  astar::aStarNodeList_s* list = strategy->_goSwimming.waterNodes;
  if (list == nullptr) {
    return;
  }
  FreeWaterNodes(list);
  strategy->_goSwimming.waterNodes = nullptr;
}
DETIP_NATIVE(sub_82464AF8, entityStrategyPinataAnimalIdGoSwimmingRelease);

// entityStrategyPinataAnimalIdGoSwimmingCanDo(strategy): 1 for an animal that can swim and wants to: flying or not
// tired, and then rested or in the garden.
float entityStrategyPinataAnimalIdGoSwimmingCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if ((JuiceOf(actor)->runtime.hasFlagsTo & kCanSwim) == 0) {
    return 0.0f;
  }
  // Retail quirk: the body is read before the null test of the rested check.
  if (FlagAt(body, kBodyFlies) == 0 && FlagAt(body, kBodyTired) != 0) {
    return 0.0f;
  }
  if (IsRestedAnimal(actor, body)) {
    return 1.0f;
  }
  return FlagAt(body, kBodyInGarden) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824648B0, entityStrategyPinataAnimalIdGoSwimmingCanDo);

// entityStrategyPinataAnimalIdGoSwimmingIntendToDo(strategy): 1 when there is water within 300 of the animal (the
// water node list, rebuilt, is not empty).
float entityStrategyPinataAnimalIdGoSwimmingIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  meUpdateWaterNodeList(strategy, Actor(strategy), kWaterSearchRadius);
  const astar::aStarNodeList_s* list = strategy->_goSwimming.waterNodes;
  if (list != nullptr && list->nodeList.top != list->nodeList.base) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82464930, entityStrategyPinataAnimalIdGoSwimmingIntendToDo);

// entityStrategyPinataAnimalIdGoSwimmingInit(strategy): the laps drawn (5 to 10 for a rested animal, else 5 to 25) and
// the swim starts (sub state 90). The animal's position is read into a local nobody uses.
void entityStrategyPinataAnimalIdGoSwimmingInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const bool rested = IsRestedAnimal(actor, ActorBody(actor));
  const float unit = RandomUnitStep();
  const float laps = rested ? unit * kLapsMin + kLapsMin : unit * kLapsLong + kLapsMin;
  strategy->_goSwimming.countDown = ml::fpu::ConvertToInt32TowardZero(laps);
  ml::mlVec unused;
  avatar::avatarPosGet(Body(strategy)->actor, &unused);
  strategy->subState = kSubStateStart;
}
DETIP_NATIVE(sub_824649A8, entityStrategyPinataAnimalIdGoSwimmingInit);

// entityStrategyPinataAnimalIdGoSwimmingTick(strategy): a tired animal that does not fly gives up. The walk to the
// water ends in the water (shallows or deep, the water nodes within 200 gathered, the swim starts) or gives up; the
// start swims at once when it already swims, else walks to the water; each lap ends the swim once the laps run out,
// else swims on, resting one time in five where the anim allows it; the rest swims on once its goals are done.
void entityStrategyPinataAnimalIdGoSwimmingTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (FlagAt(body, kBodyFlies) == 0 && FlagAt(body, kBodyTired) != 0) {
    GiveUp(strategy);
    return;
  }
  switch (strategy->subState) {
    case kSubStateWalkToWater: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0 && result != 0) {
        return;
      }
      avatar::avatarInst_s* self = Actor(strategy);
      const actor::actorBodySurface_s& surface = ActorBody(self)->_surface;
      const uint8_t kind = surface.override.counter != 0 ? surface.override.type : surface.type;
      if (kind < kSurfaceShallows || kind > kSurfaceDeepWater) {
        GiveUp(strategy);
        return;
      }
      meUpdateWaterNodeList(strategy, self, kNearWater);
      entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, kSubStateSwim);
      return;
    }
    case kSubStateStart:
      entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, body->_hit.water.isUnderWater != 0 ? kSubStateSwim : kSubStateWalkToWater);
      return;
    case kSubStateSwim: {
      uint32_t succeeded = 0;
      const int32_t arrived = entityStrategyPinataAnimalMoveTickX(strategy, &succeeded);
      if (arrived == 0) {
        if (succeeded == 0) {
          GiveUp(strategy);
        }
        return;
      }
      if (succeeded == 0) {
        GiveUp(strategy);
        return;
      }
      const int32_t laps = strategy->_goSwimming.countDown - 1;
      strategy->_goSwimming.countDown = laps;
      if (laps <= 0) {
        DoSomething(strategy);
        return;
      }
      if ((body->_flag.bitArray.base[kRestAllowedByte] & kRestAllowedBit) == 0) {
        entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, kSubStateSwim);
        return;
      }
      if (!ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kRestChance)) {
        entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, kSubStateSwim);
        return;
      }
      avatar::avatarInst_s* self = Body(strategy)->actor;
      actor::actorMindInst_s* selfMind = ActorMind(self);
      ml::mlVec unused;
      avatar::avatarPosGet(self, &unused);
      strategy->subState = kSubStateRest;
      AddWaitGoal(selfMind, kRestMin, kRestMax);
      return;
    }
    case kSubStateRest:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, kSubStateSwim);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82464B50, entityStrategyPinataAnimalIdGoSwimmingTick);

// entityStrategyPinataAnimalIdGoSwimming_meSetSubState(strategy, subState): the walk to the nearest clear water node
// (without one, or without water nodes, it gives up), a lap to a random water node, or a rest of 5 to 20 seconds.
void entityStrategyPinataAnimalIdGoSwimming_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Body(strategy)->actor;
  actor::actorMindInst_s* mind = ActorMind(actor);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const astar::aStarSurfaceTable_s* surfaces = &scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject)->surfaces;
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateWalkToWater) {
    astar::aStarNodeList_s* nodes = strategy->_goSwimming.waterNodes;
    ml::mlVec water;
    if (nodes == nullptr || scene::sceneAStarListGetNearestClearNodePos(app::appSceneGetAStar(actor->scene), nodes, &pos, &water, surfaces) == 0) {
      GiveUp(strategy);
      return;
    }
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.urgency = 1.0f;
    context.allowClipping = 1;
    meMoveToPosition(&context, &water);
    return;
  }
  if (subState == kSubStateSwim) {
    const astar::aStarNodeList_s* nodes = strategy->_goSwimming.waterNodes;
    if (nodes == nullptr) {
      GiveUp(strategy);
      return;
    }
    // A random node of the list: the next seed's unit times the count, toward zero.
    const int32_t count = static_cast<int32_t>(nodes->nodeList.listSize);
    const float unit = RandomUnitStep();
    const float scaled = unit * static_cast<float>(count);
    const uint32_t index = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(scaled));
    const astar::aStarData_s* data = scene::sceneAStarGetData(app::appSceneGetAStar(actor->scene));
    const auto* unitEntry = reinterpret_cast<const uint16_t*>(nodes->nodeList.base + index * nodes->nodeList.blockSize);
    const uint32_t node = static_cast<uint32_t>(*unitEntry) >> astar::kNodeListUnitNodeShift;
    pos = reinterpret_cast<const astar::aStarNodeData_s*>(data->nodes + node * data->nodeStride)->position;
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.urgency = 1.0f;
    context.allowClipping = 1;
    meMoveToPosition(&context, &pos);
    return;
  }
  if (subState == kSubStateRest) {
    AddWaitGoal(mind, kRestMin, kRestMax);
  }
}
DETIP_NATIVE(sub_82464FA8, entityStrategyPinataAnimalIdGoSwimming_meSetSubState);

}  // namespace detip::native::entity
