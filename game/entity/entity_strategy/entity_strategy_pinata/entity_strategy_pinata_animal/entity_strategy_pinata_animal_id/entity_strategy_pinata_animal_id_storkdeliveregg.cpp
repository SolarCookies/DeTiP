// entity_strategy_pinata_animal_id_storkdeliveregg, native: the stork delivers an egg to a pinata house (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_storkdeliveregg.cpp).
//
// The strategy's state is entityStrategyPinataAnimalStorkDeliverEgg_s: egg (stage 1 calls it the house), houseTag (the
// tag of the house the egg goes to), handle (the house's target) and sentHomeProblemPip (whether the arrival was told).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_pinata_target_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id10;

namespace {

constexpr int32_t kStateLand = 57;
constexpr int32_t kStateArrive = 86;
constexpr int32_t kStateFindHouse = 134;
constexpr int32_t kStatePause = 151;
constexpr int32_t kStrategyStorkDeliverEgg = 1217;

constexpr uint32_t kMsgYoinkA = 160;  // +4: the avatar taken
constexpr uint32_t kMsgYoinkB = 316;
constexpr uint32_t kMsgYoinkC = 317;
constexpr uint32_t kMsgHouseFull = 643;    // {643, house, answer}: nonzero when the house can take no egg
constexpr uint32_t kMsgEggDelivered = 23;  // {23, stork}: told to the egg

constexpr uint32_t kAbilityA = 3;  // the abilities the delivery turns off
constexpr uint32_t kAbilityB = 4;
constexpr uint32_t kAbilityC = 17;

constexpr uint32_t kCharacterStork = 385;
constexpr uint32_t kLineStorkArrives = 171;
constexpr uint32_t kLineStorkGivesUp = 170;
constexpr uint32_t kNoValue = 0xFFFFFFFFu;

constexpr int32_t kLandModeHouse = 11;
constexpr int32_t kFlyRegionHouse = 1;
constexpr int32_t kExitStatusFailed = 2;  // the mind's last goal ended so

constexpr int32_t kHouseTagNone = 1;

// The classes searched for a house (0x820DA098: attribute 0x800, in the garden).
constexpr scene::scenePinataSearchFlags_s kHouseClasses{0x800u, 4u, 0u};

constexpr float kPauseMin = 0.5f;   // 0x820CC70C
constexpr float kPauseMax = 1.0f;   // 0x8215C734
constexpr float kLandMin = 60.0f;   // 0x821611C0
constexpr float kLandMax = 120.0f;  // 0x821613FC
constexpr float kNoRadius = -1.0f;  // 0x820F5ABC
constexpr float kRetryWaitMin = std::bit_cast<float>(0x3ECCCCCDu);  // 0x820C9F6C: 0.4
constexpr float kRetryWaitMax = std::bit_cast<float>(0x3F333333u);  // 0x8204E438: 0.7

// Message 643: whether the house (+4) is full, answered at +8.
struct MsgHouseFull_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> house;
  int32_t full;
};

// Message 23: the egg told the stork (+4) delivered it.
struct MsgEggDelivered_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> stork;
};

scenecontrol::entitySceneControlPinataStorkInst_s* Stork(avatar::avatarInst_s* actor) {
  return StorkOf(app::appSceneGetGarden(actor->scene));
}

// The house handle given back to the targets' handle pool.
void ReleaseHouseHandle(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataTargetWorkspace_s* targets) {
  ds::dsHandleUnit_s* handle = strategy->_storkDeliverEgg.handle;
  ds::dsHandleCompare(targets->handleWorkspace, &handle);
  strategy->_storkDeliverEgg.handle = handle;
}

// The house's target group taken as the strategy's house handle.
void TakeHouseHandle(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataTargetWorkspace_s* targets, avatar::avatarInst_s* house) {
  const scene::scenePinataTargetHandle_s group = pinataavatar::pinataavatarGetTargetGroup(house);
  scene::scenePinataTargetGroupHandleCopy(targets, &group, &strategy->_storkDeliverEgg.handle);
}

// The house the handle's target belongs to.
avatar::avatarInst_s* HandleHouse(ds::dsHandleUnit_s* handle) {
  return static_cast<scene::scenePinataTargetUnion_s*>(static_cast<void*>(handle->object))->target.owner;
}

// A pause of half a second to a second.
void AddPause(actor::actorMindInst_s* mind) {
  AddWaitGoal(mind, kPauseMin, kPauseMax);
}

// A line of the stork's character said (the delivery's stork as the line's avatar).
void SayStorkLine(scenecontrol::entitySceneControlPinataStorkInst_s* stork, uint32_t line) {
  gameEventSendCharacterFromTableEx(kCharacterStork, line, kNoValue, stork->storkActor, 0, 0, 0, 0, nullptr, 0, 0, 0, 1, kNoValue, 0, kNoValue);
}

// The delivery under way freed and forgotten, then the stork goes home.
void DropRequestAndGoHome(entityStrategyPinataAnimalInst_s* strategy, scenecontrol::entitySceneControlPinataStorkInst_s* stork) {
  gl::glMemFree(stork->currentlyDelivering);
  stork->currentlyDelivering = nullptr;
  support::supportPinataHelperTryToGoHome(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdStorkDeliverEggInit(strategy): the arrival not told yet, abilities 3, 4 and 17 turned
// off, the start state.
void entityStrategyPinataAnimalIdStorkDeliverEggInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_storkDeliverEgg.sentHomeProblemPip = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityA, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityB, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityC, 0);
  strategy->subState = kStateFindHouse;
}
DETIP_NATIVE(sub_82498D20, entityStrategyPinataAnimalIdStorkDeliverEggInit);

// entityStrategyPinataAnimalIdStorkDeliverEggMessage(strategy, msg): a yoink of the egg forgets it.
void entityStrategyPinataAnimalIdStorkDeliverEggMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != kMsgYoinkA && id != kMsgYoinkB && id != kMsgYoinkC) {
    return;
  }
  if (strategy->_storkDeliverEgg.egg.get() == reinterpret_cast<MsgAvatar_s*>(msg)->avatar.get()) {
    strategy->_storkDeliverEgg.egg = nullptr;
  }
}
DETIP_NATIVE(sub_82499248, entityStrategyPinataAnimalIdStorkDeliverEggMessage);

// meCheckHouseNotBusy(search, house): whether neither of the house's two busy words is set.
int32_t meCheckHouseNotBusy(void* search, avatar::avatarInst_s* house) {
  static_cast<void>(search);
  return (entity::entityAvatarPinataHouseGetBusyA(house) == 0 && entity::entityAvatarPinataHouseGetBusyB(house) == 0) ? 1 : 0;
}
DETIP_NATIVE(sub_82499538, meCheckHouseNotBusy);

// entityStrategyPinataAnimalIdStorkDeliverEggIntendToDo(strategy): 1 when the garden's stork has a delivery under way:
// its egg and house tag kept, and the house's target group as the handle (released without a house). Else no egg, the
// house tag 1, and 0.
float entityStrategyPinataAnimalIdStorkDeliverEggIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(actor->scene);
  scenecontrol::entitySceneControlPinataStorkInst_s* stork = Stork(actor);
  scenecontrol::entitySceneControlPinataStorkDelivery_s* request = stork->currentlyDelivering;
  if (request == nullptr) {
    strategy->_storkDeliverEgg.egg = nullptr;
    strategy->_storkDeliverEgg.houseTag = kHouseTagNone;
    return 0.0f;
  }
  avatar::avatarInst_s* house = request->homeAvatar;
  strategy->_storkDeliverEgg.egg = request->eggAvatar;
  strategy->_storkDeliverEgg.houseTag = stork->currentlyDelivering->homeTag;
  if (house != nullptr) {
    TakeHouseHandle(strategy, targets, house);
  } else {
    ReleaseHouseHandle(strategy, targets);
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82498C60, entityStrategyPinataAnimalIdStorkDeliverEggIntendToDo);

// entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, subState): the pause waits half a second to a
// second; the arrival waits the parameters' time, and the first time tells the garden the stork is here (character
// 385, line 171, the stork's actor); the landing lands on the house and climbs about on it.
void entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  const int32_t state = static_cast<int32_t>(subState);
  if (state == kStatePause) {
    AddPause(mind);
    return;
  }
  if (state == kStateArrive) {
    const auto* params = reinterpret_cast<const StorkDeliverEggParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyStorkDeliverEgg));
    scenecontrol::entitySceneControlPinataStorkInst_s* stork = Stork(mind->actor);
    const float time = params->arriveTime;
    AddWaitGoal(mind, time, time);
    if (strategy->_storkDeliverEgg.sentHomeProblemPip != 0) {
      return;
    }
    strategy->_storkDeliverEgg.sentHomeProblemPip = 1;
    SayStorkLine(stork, kLineStorkArrives);
    stork->hasShownHomeRemovedPip = 1;
    return;
  }
  if (state == kStateLand) {
    const Ptr<ds::dsHandleUnit_s> house = strategy->_storkDeliverEgg.handle;
    support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, kLandModeHouse, &house, 0, kFlyRegionHouse, kLandMin, kLandMax, kNoRadius);
    AddClimbAround(mind, 0, 0);
  }
}
DETIP_NATIVE(sub_82499280, entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState);

// meFindAlternativeDeliveryHouse(strategy): the closest free house of the house tag (an animal of that tag when the
// tag's class is of type 1) that does not answer full to message 643 becomes the one the stork goes to: 1 when its
// handle was taken. None: the house handle given back, 0.
int32_t meFindAlternativeDeliveryHouse(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  int32_t tag = strategy->_storkDeliverEgg.houseTag;
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(scene);
  const int32_t kind = support::supportPinataTagClassify(strategy->_storkDeliverEgg.houseTag);
  const uint32_t typeOne = scene::scenePinataClassType(kind) == 1 ? 1u : 0u;
  // The original leaves r10 as it was; the search does not read it.
  avatar::avatarInst_s* house = scene::meFindClose(scene, actor, nullptr, typeOne, scene::meMatchPinataTag, &tag, &kHouseClasses, 0, 0.0f, nullptr, 1, meCheckHouseNotBusy, nullptr, nullptr);
  if (house != nullptr) {
    MsgHouseFull_s msg;
    obj::objMsgInit(&msg.header, kMsgHouseFull);
    msg.house = house;
    msg.full = 0;
    obj::objInstSendMsg(actor::AsObj(house), &msg.header);
    if (msg.full == 0) {
      TakeHouseHandle(strategy, targets, house);
      return strategy->_storkDeliverEgg.handle != nullptr ? 1 : 0;
    }
  }
  ReleaseHouseHandle(strategy, targets);
  return 0;
}
DETIP_NATIVE(sub_82499408, meFindAlternativeDeliveryHouse);

// entityStrategyPinataAnimalIdStorkDeliverEggTick(strategy): finding the house, a house still busy, or none, makes the
// stork look for another (none: it arrives anyway, 86). Landed, it pauses while its house target holds, else arrives.
// After the pause the egg is handed over: the egg told (23) and given its house, the garden alerted, the delivery put
// on the stork's list of successful deliveries, and the stork goes home. Arrived with no house, it looks again (a short
// wait, then it lands) and, done waiting, gives up: the garden is told (385, 170) and the stork goes home.
void entityStrategyPinataAnimalIdStorkDeliverEggTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scene::scenePinataTargetWorkspace_s* targets = app::appSceneGetPinataTargets(actor->scene);
  switch (strategy->subState) {
    case kStateFindHouse: {
      ds::dsHandleUnit_s* handle = strategy->_storkDeliverEgg.handle;
      if (handle != nullptr) {
        if (handle->object == nullptr) {
          ReleaseHouseHandle(strategy, targets);
        } else if (entity::entityAvatarPinataHouseGetBusyB(HandleHouse(handle)) == 0) {
          entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateLand);
          return;
        }
      }
      entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, meFindAlternativeDeliveryHouse(strategy) != 0 ? kStateLand : kStateArrive);
      return;
    }
    case kStateLand: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (static_cast<int32_t>(mind->_goal.lastExitStatus) != kExitStatusFailed) {
        ds::dsHandleUnit_s* handle = strategy->_storkDeliverEgg.handle;
        if (handle == nullptr) {
          entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateArrive);
          return;
        }
        if (handle->object == nullptr) {
          ReleaseHouseHandle(strategy, targets);
          entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateArrive);
          return;
        }
      }
      strategy->subState = kStatePause;
      AddPause(mind);
      return;
    }
    case kStatePause: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      scenecontrol::entitySceneControlPinataStorkInst_s* stork = Stork(actor);
      ds::dsHandleUnit_s* handle = strategy->_storkDeliverEgg.handle;
      if (handle == nullptr) {
        entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateArrive);
        return;
      }
      if (handle->object == nullptr) {
        ReleaseHouseHandle(strategy, targets);
        entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateArrive);
        return;
      }
      avatar::avatarInst_s* house = HandleHouse(strategy->_storkDeliverEgg.handle);
      avatar::avatarInst_s* egg = strategy->_storkDeliverEgg.egg;
      if (egg == nullptr) {
        DropRequestAndGoHome(strategy, stork);
        return;
      }
      *entity::entityAvatarPinataEggGetHouse(egg) = house;
      MsgEggDelivered_s msg;
      obj::objMsgInit(&msg.header, kMsgEggDelivered);
      msg.stork = actor;
      obj::objInstSendMsg(actor::AsObj(strategy->_storkDeliverEgg.egg), &msg.header);
      game::gameEventSendEggDeliveryAlert(strategy->_storkDeliverEgg.egg);
      strategy->_storkDeliverEgg.egg = nullptr;
      // The delivery appended to the successful deliveries (the list walked to its last node, as the original does).
      ds::dsLinkedListNode_s* last = &stork->successfulDeliveries;
      ds::dsLinkedListNode_s* request = &stork->currentlyDelivering->node;
      if (last->nextPtr != nullptr) {
        do {
          last = last->nextPtr;
        } while (last->nextPtr != nullptr);
      }
      last->nextPtr = request;
      request->prevPtr = last;
      request->nextPtr = nullptr;
      stork->currentlyDelivering = nullptr;
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    }
    case kStateArrive: {
      if (!GoalListEmpty(mind)) {
        if (meFindAlternativeDeliveryHouse(strategy) == 0) {
          return;
        }
        actor::actorMindGoalListClear(mind);
        AddWaitGoal(mind, kRetryWaitMin, kRetryWaitMax);
        entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(strategy, kStateLand);
        return;
      }
      scenecontrol::entitySceneControlPinataStorkInst_s* stork = Stork(mind->actor);
      SayStorkLine(stork, kLineStorkGivesUp);
      stork->hasShownDeliveryCancelledPip = 1;
      DropRequestAndGoHome(strategy, stork);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82498D98, entityStrategyPinataAnimalIdStorkDeliverEggTick);

}  // namespace detip::native::entity
