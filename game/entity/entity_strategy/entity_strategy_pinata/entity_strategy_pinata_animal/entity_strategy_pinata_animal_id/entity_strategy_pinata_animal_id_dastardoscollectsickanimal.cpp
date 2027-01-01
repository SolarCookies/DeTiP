// entity_strategy_pinata_animal_id_dastardoscollectsickanimal, native: the DastardosCollectSickAnimal strategy:
// Dastardos carries a sick animal off (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_dastardoscollectsickanimal.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_control.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateCollect = 8;
constexpr int32_t kSubStateCarry = 31;
constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateWaitForClick = 66;  // waits for the anim event of id 77 (the Message)
constexpr int32_t kSubStateStart = 90;
constexpr int32_t kSubStateWait = 151;
constexpr int32_t kSubStatePickedUp = 169;

constexpr uint32_t kBodyFlagCollecting = 1160;
constexpr uint32_t kBonusSurvivesCollect = 6;  // the accessory bonus that saves an animal from being taken
constexpr uint32_t kCharacterDastardos = 402;
constexpr uint32_t kLineCollected = 49;
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kServiceLists = 9;  // the services whose shop lists may hold the animal
constexpr uint32_t kLocatorSweet = 273;        // the sweet and scarf locators share the id
constexpr uint32_t kLifeSweetNameSize = 256;
constexpr const char* kLifeSweetFormat = "supportPinataTag_LifeSweet_%s";  // 0x82149A84

constexpr uint32_t kMsgAnimEvent = 11;         // the event at +12, its id at +8 (77: collect)
constexpr uint16_t kAnimEventCollect = 77;
constexpr uint32_t kMsgYoink = 160;            // +4 the avatar taken
constexpr uint32_t kMsgNearby = 253;           // +4 the avatar near Dastardos
constexpr uint32_t kMsgIsHeld = 352;           // +4 the carried animal's answer whether it is held

constexpr float kUnset = -1.0f;                // 0x820F5ABC
constexpr float kNoPos = -999.0f;              // 0x82161450
constexpr float kReachFactor = 2.0f;           // 0x820E6F80

// A message about an avatar (+4).
struct entityMsgCollectAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// objMsg_e 352: whether the carried animal is held (+4).
struct entityMsgIsHeld_s {
  obj::objMsg_s header;
  uint32_t held;  // +0x04
};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdDastardosCollectSickAnimal_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

entityStrategyPinataAnimalCollectSickAnimal_s* Collect(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_collectSickAnimal;
}

// The garden's Dastardos workspace.
scenecontrol::entitySceneControlPinataDastardosWorkspace_s* Workspace(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetDastardosWorkspace(scene::scenePinataGetGarden(actor->scene));
}

// The first sick animal waiting to be collected, null when there is none. Retail quirk: without a controller the
// original reads guest address 424; here there is none.
avatar::avatarInst_s* FirstSickAnimal(const scenecontrol::entitySceneControlPinataDastardosInst_s* controller) {
  if (controller == nullptr) {
    return nullptr;
  }
  const ds::dsLinkedListNode_s* node = controller->listSickAnimalsWaitingForCollection.nextPtr;
  return node != nullptr ? static_cast<avatar::avatarInst_s*>(reinterpret_cast<const scenecontrol::entitySceneControlPinataDastardosSickAnimal_s*>(node)->actor) : nullptr;
}

// The actor's model radius: its model's scale by its scale (z each) by its first volume's radius, made positive; 0
// without a volume.
float ModelRadius(avatar::avatarInst_s* actor) {
  const db::dbModel_s* model = actor->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5;
    if (volume != nullptr) {
      return std::fabs(actor->_model.scale.z * actor->scale.z * volume->boundingSphereRadius);
    }
  }
  return 0.0f;
}

// The pose of an actor's drawn model, null without one.
const anim::animPose_s* ModelPose(avatar::avatarInst_s* actor) {
  model::modelInst_s* model = actor->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

// The step of the carried animal's move this tick: none while the scene's time is held, else the scene's time scale by
// the frame's step.
float CarryTimeStep(app::appScene_s* scene) {
  const scene::sceneTime_s* time = app::appSceneGetTime(scene);
  if (time->pauseTimer > 0.0f) {
    return 0.0f;
  }
  return time->scale * app::appGetDeltaTick();
}

// The collection begins (8): the first sick animal leaves the waiting list; one with the saving accessory gets its
// abilities and interaction back, any other is exploded to be rebuilt. Dastardos says the collected animal's name
// (402, line 49) and waits for it (151), or is done (43) when it was too tired to come.
void TickCollect(entityStrategyPinataAnimalInst_s* strategy, scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  avatar::avatarInst_s* sick = FirstSickAnimal(workspace->dastardosControllerInst);
  if (sick == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  uint32_t tired = 1;
  const int32_t tagClass = static_cast<int32_t>(sick->_pinata.tagClass);
  if ((tagClass == 0 || tagClass == 2) && ActorBody(sick) != nullptr) {
    tired = BodyFlag(sick, 1120);
  }
  scenecontrol::entitySceneControlPinataDastardosRemoveAnimalFromWaitingToBeCollectedList(workspace, sick);
  if (pinataactor::pinataactorAccessoryGetBonus(sick, kBonusSurvivesCollect) != 0) {
    tired = 0;
    support::supportPinataMsg_Send_AbilityModify(Collect(strategy)->sickAnimal, 5, 1);
    support::supportPinataMsg_Send_AbilityModify(Collect(strategy)->sickAnimal, 6, 1);
    pinataobj::pinataobjSetInteractionPossible(Collect(strategy)->sickAnimal, 1);
  } else {
    support::supportPinataActorExplodeAndReconstruct(sick);
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(sick);
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(juice);
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(sick->_pinata.tag);
  }
  ui::uiLocTextArgListAddTextArg(args, name, 36);
  game::gameEventSendCharacterFromTableEx(kCharacterDastardos, kLineCollected, kNone, sick, 0, nullptr, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
  workspace->runtime.currentSickAnimal = nullptr;
  SetSubState(strategy, tired != 0 ? kSubStateWait : kSubStateDone);
}

// The carry (31): the carried animal moves toward the carry point at the controller's sweet acceleration; once it is
// within half a unit or moves away again, it vanishes in the controller's collect effect and Dastardos is done (43).
void TickCarry(entityStrategyPinataAnimalInst_s* strategy, app::appScene_s* scene, scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace) {
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  const float step = CarryTimeStep(scene);
  if (collect->lifeSweet == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  ml::mlVec direction;
  meGetUnitVectorFromSweetToScarfLocators(strategy, &direction);
  const scenecontrol::entitySceneControlPinataDastardosInst_s* controller = workspace->dastardosControllerInst;
  const float speed = controller->sweetAcceleration;
  const ml::mlVec vector = direction * speed;
  collect->acceleration = vector;
  collect->velocity += vector * step;
  ml::mlVec pos;
  avatar::avatarPosGet(collect->lifeSweet, &pos);
  // Frame rate fix: the original moves the sweet by its whole velocity each frame, so above 30 fps it reached the scarf
  // sooner. Moved by the frame's console frames instead, less what the velocity gained late in a console frame.
  const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  const float early = (frames - 1.0f) * 0.5f * step;
  pos += (collect->velocity - vector * early) * frames;
  avatar::avatarPosSet(collect->lifeSweet, &pos);
  avatar::avatarMtxBuild(collect->lifeSweet);
  const ml::mlVec origin = {0.0f, 0.0f, 0.0f};
  avatar::avatarVelocitySet(collect->lifeSweet, &origin);
  const float distance = avatar::avatarPosGetDistanceToPointSqr(collect->lifeSweet, &collect->destinationPos);
  if (collect->previousDistToDestSqr == kUnset) {
    collect->previousDistToDestSqr = distance;
  }
  if (distance < 0.5f || collect->previousDistToDestSqr < distance) {
    uint8_t aid[8];
    asset::statsCommonGetStatsAidFromTag(controller->collectSweetEmitterAid, aid);
    support::supportFxNextGenQuickPos(scene, aid, &pos);
    scene::sceneAvatarRemoveInstX(collect->lifeSweet);
    SetSubState(strategy, kSubStateDone);
  }
  collect->previousDistToDestSqr = distance;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosCollectSickAnimalCanDo(strategy): 1 for Dastardos while there are sick animals,
// else 0.
float entityStrategyPinataAnimalIdDastardosCollectSickAnimalCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->_pinata.tag == kTagDastardos && FirstSickAnimal(Workspace(actor)->dastardosControllerInst) != nullptr) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82446E80, entityStrategyPinataAnimalIdDastardosCollectSickAnimalCanDo);

// entityStrategyPinataAnimalIdDastardosCollectSickAnimalRelease(strategy): ability 3 off, 4 and 17 on, the sub state
// cleared.
void entityStrategyPinataAnimalIdDastardosCollectSickAnimalRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 1);
  entityStrategyPinataAnimalIdDastardosCollectSickAnimal_meSetSubState(strategy, 0);
}
DETIP_NATIVE(sub_824470C0, entityStrategyPinataAnimalIdDastardosCollectSickAnimalRelease);

// entityStrategyPinataAnimalIdDastardosCollectSickAnimalInit(strategy): Dastardos' mind drops its destinations and the
// controller its path destination. With a sick animal to collect: he carries none yet, the animal loses abilities 5 and
// 6 and its interaction (told over the network unless the session still waits for its host), and every service's shop
// list drops it (the remote players' boxes told by the host); then Dastardos loses abilities 3, 4 and 17 and starts
// (90). Without one he is done (43).
void entityStrategyPinataAnimalIdDastardosCollectSickAnimalInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
  scenecontrol::entitySceneControlPinataDastardosInst_s* controller = workspace->dastardosControllerInst;
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  // Retail quirk: without a controller the original writes through guest addresses 160 and 240; here nothing is.
  if (controller != nullptr) {
    ActorMind(controller->dastardosActor)->destinationPositionIndex = 0;
    controller->pathDestination = ml::mlVec{kNoPos, kNoPos, kNoPos};
  }
  avatar::avatarInst_s* sick = FirstSickAnimal(controller);
  collect->sickAnimal = sick;
  if (sick == nullptr) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  collect->lifeSweet = nullptr;
  BodyFlag(actor, kBodyFlagCollecting) = 0;
  support::supportPinataMsg_Send_AbilityModify(collect->sickAnimal, 5, 0);
  support::supportPinataMsg_Send_AbilityModify(collect->sickAnimal, 6, 0);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(collect->sickAnimal);
  if (juice != nullptr) {
    juice->interactionPossible = 0;
    if (live::liveSessionsCurrentWaitsForHost() == 0) {
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 0, juice->floaticons.pulseActive);
    }
  }
  for (uint32_t service = 0; service < kServiceLists; ++service) {
    int32_t index = 0;
    if (support::supportPinataShopDeleteItemFromList(collect->sickAnimal, &index, service) == 0) {
      continue;
    }
    const uint8_t key = static_cast<uint8_t>(support::supportPinataServiceGetSlotKeys()[service]);
    cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursor::cursorMainGetWorkspace(scene), key);
    if (cursor == nullptr) {
      continue;
    }
    cursor::cursorMarkerShopHandleItemOnListBeingRemoved(cursor::cursorInstGetMarker(cursor), index, collect->sickAnimal, service);
    if (live::liveSessionInstIsHosting(0) == 0) {
      continue;
    }
    const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
    if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
      continue;
    }
    support::supportPinataShopNetSyncSendMustRemoveItemFromList(cursor::cursorInstGetBox(cursor), collect->sickAnimal);
  }
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 0);
  SetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_82446ED0, entityStrategyPinataAnimalIdDastardosCollectSickAnimalInit);

// entityStrategyPinataAnimalIdDastardosCollectSickAnimalMessage(strategy, msg): the anim event 77 collects (8). A yoink
// of the carried animal (not a decoy) makes him stand and be done. An animal of the awaited tag near enough (twice his
// radius) while he waits or collects, carrying none, is picked up: it hits nothing and loses abilities 5, 3 and 4 (169).
void entityStrategyPinataAnimalIdDastardosCollectSickAnimalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  const uint32_t id = msg->id;
  if (id == kMsgAnimEvent) {
    if (reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg)->event->eventId == kAnimEventCollect) {
      SetSubState(strategy, kSubStateCollect);
    }
    return;
  }
  if (id == kMsgYoink) {
    avatar::avatarInst_s* avatar = reinterpret_cast<entityMsgCollectAvatar_s*>(msg)->avatar;
    if (support::supportPinataObjIsDecoy(avatar) != 0) {
      return;
    }
    avatar::avatarInst_s* carried = collect->lifeSweet;
    if (carried == nullptr || carried != avatar) {
      return;
    }
    AddTransitionGoal(ActorMind(Actor(strategy)), kTransitionStand);
    SetSubState(strategy, kSubStateDone);
    return;
  }
  if (id != kMsgNearby) {
    return;
  }
  avatar::avatarInst_s* avatar = reinterpret_cast<entityMsgCollectAvatar_s*>(msg)->avatar;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataObjIsDecoy(avatar) != 0 || avatar->_pinata.tag != collect->lifeSweetTag) {
    return;
  }
  const int32_t subState = strategy->subState;
  if ((subState != kSubStateCollect && subState != kSubStateWait) || collect->lifeSweet != nullptr) {
    return;
  }
  const float reach = ModelRadius(actor) * kReachFactor;
  ml::mlVec at;
  ml::mlVec self;
  avatar::avatarPosGet(avatar, &at);
  avatar::avatarPosGet(actor, &self);
  const float distance = DistanceSq(self, at);
  if (!(distance < reach * reach)) {
    return;
  }
  collect->lifeSweet = avatar;
  avatar->_deflect.surfaceMask = 0;
  support::supportPinataMsg_Send_AbilityModify(collect->lifeSweet, 5, 0);
  support::supportPinataMsg_Send_AbilityModify(collect->lifeSweet, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(collect->lifeSweet, 4, 0);
  SetSubState(strategy, kSubStatePickedUp);
}
DETIP_NATIVE(sub_82447830, entityStrategyPinataAnimalIdDastardosCollectSickAnimalMessage);

// meGetUnitVectorFromSweetToScarfLocators(strategy, out): the unit vector from the carried animal to the carry point,
// worked out the first time as the midpoint of Dastardos' two locators of id 273 (their distance squared kept too).
void meGetUnitVectorFromSweetToScarfLocators(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec from;
  avatar::avatarPosGet(collect->lifeSweet, &from);
  ml::mlVec& point = collect->destinationPos;
  if (point.x == 0.0f && point.y == 0.0f && point.z == 0.0f) {
    ml::mlVec ends[2];
    for (ml::mlVec& end : ends) {
      if (actor->_model.locators != nullptr) {
        db::dbLocatorGetNextUnitWithId(actor->_model.locators, &unit, kLocatorSweet);
      }
      db::dbLocatorGetPosition(unit, &actor->_mtx.basis, ModelPose(actor), &end);
    }
    const ml::mlVec& a = ends[0];
    const ml::mlVec& b = ends[1];
    const ml::mlVec delta = a - b;
    collect->collectionDistanceSqr = LengthSq(delta);
    point = b + delta * 0.5f;
  }
  const ml::mlVec offset = point - from;
  const float inverse = ml::mlFastInvSqrt(LengthSq(offset));
  *out = offset * inverse;
}
DETIP_NATIVE(sub_82447F08, meGetUnitVectorFromSweetToScarfLocators);

// entityStrategyPinataAnimalIdDastardosCollectSickAnimalTick(strategy): the start (90) waits for the mind, then for the
// anim event (66); the collection (8) takes the sick animal; the wait (151) ends when its timer runs out (43); once the
// animal is picked up (169) and held, Dastardos pauses its timer and carries it (31); the carry ends in 43, where the
// controller picks what he does next.
void entityStrategyPinataAnimalIdDastardosCollectSickAnimalTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  switch (strategy->subState) {
    case kSubStateStart:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kSubStateWaitForClick);
      }
      return;
    case kSubStateCollect:
      TickCollect(strategy, workspace);
      return;
    case kSubStateWait:
      if (scene::sceneTimerCountDown(app::appSceneGetTime(scene), &collect->delayBeforeCollectingSweets) != 0) {
        SetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStatePickedUp: {
      avatar::avatarInst_s* carried = collect->lifeSweet;
      if (carried == nullptr) {
        SetSubState(strategy, kSubStateDone);
        return;
      }
      entityMsgIsHeld_s msg;
      obj::objMsgInit(&msg.header, kMsgIsHeld);
      msg.held = 0;
      SendToAvatar(carried, &msg.header);
      if (msg.held == 0 || !GoalListEmpty(mind) || std::bit_cast<uint32_t>(collect->delayBeforeCollectingSweets) == 0) {
        return;
      }
      const float left = collect->delayBeforeCollectingSweets - actor->_timer.secs;
      const float timer = std::max(left, 0.0f);
      collect->delayBeforeCollectingSweets = timer;
      if (timer == 0.0f) {
        SetSubState(strategy, kSubStateCarry);
      }
      return;
    }
    case kSubStateCarry:
      TickCarry(strategy, scene, workspace);
      return;
    case kSubStateDone:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82447130, entityStrategyPinataAnimalIdDastardosCollectSickAnimalTick);

// entityStrategyPinataAnimalIdDastardosCollectSickAnimal_meSetSubState(strategy, subState): the carry (31) starts from
// no velocity; at the start (90), when the first sick animal is still the one to collect, Dastardos waits for its life
// sweet (the tag 1 for a pest), faces the animal and kills it, his carry point to be worked out again; otherwise he is
// done (43). The wait (151) takes the controller's delay before collecting sweets; the pick up (169) faces the carried
// animal and collects its sweets (43 without one).
void entityStrategyPinataAnimalIdDastardosCollectSickAnimal_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  ml::mlVec pos;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
  entityStrategyPinataAnimalCollectSickAnimal_s* collect = Collect(strategy);
  avatar::avatarPosGet(actor, &pos);
  strategy->subState = static_cast<int32_t>(subState);
  bool done = false;
  switch (static_cast<int32_t>(subState)) {
    case kSubStateCarry:
      collect->velocity.z = 0.0f;
      collect->velocity.y = 0.0f;
      collect->velocity.x = 0.0f;
      return;
    case kSubStateStart: {
      avatar::avatarInst_s* first = FirstSickAnimal(workspace->dastardosControllerInst);
      avatar::avatarInst_s* sick = collect->sickAnimal;
      if (sick != first || sick == nullptr || first == nullptr) {
        done = true;
        break;
      }
      avatar::avatarPosGet(first, &pos);
      collect->animalTag = first->_pinata.tag;
      if (support::supportPinataTagIsPest(first->_pinata.tag) != 0) {
        collect->lifeSweetTag = 1;
      } else {
        const int32_t baseTag = support::supportPinataAnimalGetBaseTag(collect->animalTag);
        const char* name = support::supportPinataTagGetResourceName(baseTag);
        char sweetName[kLifeSweetNameSize];
        std::snprintf(sweetName, kLifeSweetNameSize, kLifeSweetFormat, name);
        collect->lifeSweetTag = support::supportPinataTagGetFromName(sweetName);
      }
      AddTransitionThenStand(mind, kTransitionStand);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionGoal(mind, kTransitionKillAnimal);
      collect->destinationPos = {};
      return;
    }
    case kSubStateWait:
      // Retail quirk: without a controller the original reads guest address 280; here the delay is 0.
      collect->delayBeforeCollectingSweets = workspace->dastardosControllerInst != nullptr ? workspace->dastardosControllerInst->delayBeforeCollectingSweets : 0.0f;
      return;
    case kSubStatePickedUp: {
      avatar::avatarInst_s* carried = collect->lifeSweet;
      if (carried == nullptr) {
        done = true;
        break;
      }
      avatar::avatarPosGet(carried, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionGoal(mind, kTransitionCollectSweets);
      return;
    }
    default:
      return;
  }
  if (done) {
    // As the original sets 43 in its own loop: the position taken again, then the sub state (43 does nothing here).
    avatar::avatarPosGet(Actor(strategy), &pos);
    strategy->subState = kSubStateDone;
  }
}
DETIP_NATIVE(sub_82447A28, entityStrategyPinataAnimalIdDastardosCollectSickAnimal_meSetSubState);

}  // namespace detip::native::entity
