// entity_strategy_pinata_animal_message, native: the animal strategy's messages: the current strategy's own handler
// first, then the default one, and the references an avatar leaves behind when it is removed.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_message_support.h"
#include "game/cursor/cursor_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/garden/garden_types.h"
#include "game/actor/actor_mind.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/generator2/generator2_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/table/table.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kMsgBecomeResident = 529;
constexpr int32_t kResidentStrategy = 1056;

// The word the original passes the current strategy's message slot as a third argument: set, the default handler is
// skipped.
uint32_t gMessageHandled;

// The messages the default handler answers, named by what it does with them.
constexpr uint32_t kMsgSceneInsert = 44;             // the animal joined a scene
constexpr uint32_t kMsgAvatarExchanged = 159;        // an avatar and the one that takes its place
constexpr uint32_t kMsgAvatarRemoved = 160;          // the avatar
constexpr uint32_t kMsgForgetInvite = 164;           // the avatar
constexpr uint32_t kMsgSceneRemove = 167;            // the animal leaves the scene
constexpr uint32_t kMsgLookAtRemoved = 172;          // the avatar
constexpr uint32_t kMsgSceneLoaded = 173;
constexpr uint32_t kMsgScenePostLoaded = 174;
constexpr uint32_t kMsgRefreshJointEffects = 260;
constexpr uint32_t kMsgEaten = 263;                  // the animal was eaten
constexpr uint32_t kMsgWatered = 264;
constexpr uint32_t kPermissionsFull = 2;  // a player's full permissions (playerInst_s permissions)
constexpr uint32_t kMsgGetFoodSource = 269;          // the answer
constexpr uint32_t kMsgCursorSelect = 300;           // nonzero when selected, the cursor
constexpr uint32_t kMsgAvatarGone = 316;             // the avatar
constexpr uint32_t kMsgStayForObject = 318;          // the scene, the object
constexpr uint32_t kMsgAvatarGoneB = 321;            // the avatar
constexpr uint32_t kMsgDrinkSourceGone = 322;        // the food source
constexpr uint32_t kMsgGuardSentTo = 326;            // the guard, its tag, the target
constexpr uint32_t kMsgInterruptDastardos = 455;
constexpr uint32_t kMsgSweetEaten = 457;             // the sweet's kind, set: the animal coughs it up
constexpr uint32_t kMsgClearStayForObject = 476;
constexpr uint32_t kMsgTargetRemoved = 481;          // the kind of target
constexpr uint32_t kMsgCanTrample = 487;             // the answer, the trampler
constexpr uint32_t kMsgCanTrampleFlagged = 488;      // the answer
constexpr uint32_t kMsgDirect = 515;                 // the actor, the target, where, the command, a flag
constexpr uint32_t kMsgSetInvite = 516;              // the avatar
constexpr uint32_t kMsgAskNoController = 521;        // the answer
constexpr uint32_t kMsgAskNotClimbing = 524;         // the answer
constexpr uint32_t kMsgSetLookAtDisabled = 531;      // stage 1 calls it the look at's owner
constexpr uint32_t kMsgControllerFirst = 534;        // 534 to 536 and 538 go on to the controller
constexpr uint32_t kMsgControllerSecond = 535;
constexpr uint32_t kMsgControllerThird = 536;
constexpr uint32_t kMsgIsFollowingParent = 537;      // the avatar, the answer
constexpr uint32_t kMsgControllerFourth = 538;
constexpr uint32_t kMsgWretched = 540;               // nonzero: ignored
constexpr uint32_t kMsgHitByFallingAvatar = 548;     // the kind, where
constexpr uint32_t kMsgSetRivalTarget = 571;         // the rival
constexpr uint32_t kMsgAbortState = 572;             // nonzero to abort
constexpr uint32_t kMsgMoveRequest = 573;            // the sender, where, the radius, the answer bits
constexpr uint32_t kMsgHomeInterrupted = 575;
constexpr uint32_t kMsgForceRest = 576;              // the time
constexpr uint32_t kMsgBadSmell = 581;               // the source
constexpr uint32_t kMsgPlayInvite = 585;             // the leader
constexpr uint32_t kMsgNoticeHelper = 588;           // the avatar
constexpr uint32_t kMsgOfferAnimal = 589;            // the animal, the answer
constexpr uint32_t kMsgAskNotBusy = 624;             // the answer
constexpr uint32_t kMsgSmashAvatarRemoved = 633;     // the avatar

// The messages' layouts (objMsg_s and their words, as the guest lays them out).
struct MsgAvatar {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

struct MsgAvatarExchanged {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> from;
  Ptr<avatar::avatarInst_s> to;
};

struct MsgWord {
  obj::objMsg_s header;
  uint32_t value;
};

struct MsgFloat {
  obj::objMsg_s header;
  float value;
};

struct MsgFoodSource {
  obj::objMsg_s header;
  Ptr<scene::scenePinataFoodSource_s> source;
};

struct MsgWatered {
  obj::objMsg_s header;
  ml::mlVec centre;                 // +0x04 the water's centre
  float reach;                      // +0x10
  uint8_t unknown_14[4];
  Ptr<player::playerInst_s> player;  // +0x18 the player whose water it is
  Ptr<cursor::cursorInst_s> cursor;  // +0x1C the cursor watering, or null
};

struct MsgCursorSelect {
  obj::objMsg_s header;
  uint32_t selected;
  Ptr<cursor::cursorInst_s> cursor;
};

// A crate's "made" message (entityAvatarPinataCrateStorageCreate's): the avatar made, its scene and the crate it came
// out of. The guest's +4, +8 and +12; natively each a pointer, laid out as the crate sends it.
struct MsgStayForObject {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> made;
  Ptr<app::appScene_s> scene;
  Ptr<avatar::avatarInst_s> object;
};

struct MsgGuardSentTo {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> guard;
  int32_t tag;
  Ptr<avatar::avatarInst_s> target;
};

struct MsgSweetEaten {
  obj::objMsg_s header;
  uint8_t unknown_04[4];
  int32_t kind;
  uint32_t coughUp;
};

struct MsgCanTrample {
  obj::objMsg_s header;
  uint32_t answer;
  Ptr<avatar::avatarInst_s> trampler;
};

struct MsgDirect {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> actor;
  Ptr<avatar::avatarInst_s> target;
  ml::mlVec pos;
  int32_t command;
  uint8_t flag;
  uint8_t unknown_1D[3];
};

struct MsgAvatarAnswer {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t answer;
};

struct MsgWretched {
  obj::objMsg_s header;
  uint8_t unknown_04[4];
  uint32_t ignored;
};

struct MsgHitByFallingAvatar {
  obj::objMsg_s header;
  int32_t kind;
  ml::mlVec where;
};

struct MsgMoveRequest {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> sender;
  ml::mlVec wp;
  float radius;
  uint32_t answer;
};

// The messages the watering asks of the actor before the experience of being watered counts.
struct MsgGetCheered {
  obj::objMsg_s header;
  float cheered;
};

struct MsgGetScared {
  obj::objMsg_s header;
  uint8_t unknown_04[16];
  float scared;  // +20
  uint8_t unknown_18[8];
};

constexpr uint32_t kMsgGetCheered = 450;
constexpr uint32_t kMsgGetScared = 489;

// The home strategy's sub states a home message moves between.
constexpr int32_t kHomeDone = 56;
constexpr int32_t kHomeExitReady = 82;
constexpr int32_t kHomeFindExit = 83;
constexpr uint32_t kDrinkModeDone = 5;

// The body's flag bytes, by their offset.
constexpr uint32_t kBodyResident = 1084;
constexpr uint32_t kBodySelected = 1064;
constexpr uint32_t kBodyReacting = 1065;
constexpr uint32_t kBodyDislikesWater = 1085;  // a helper's taste for water, picked at random once
constexpr uint32_t kBodyLikesWater = 1086;
constexpr uint32_t kBodyAttached = 1092;
constexpr uint32_t kBodyTrampleFlagged = 1103;
constexpr uint32_t kBodyIgnoresFallingAvatars = 1151;
constexpr uint32_t kBodyPlayInvited = 1178;
constexpr uint32_t kBodyNoticedHelper = 1180;
constexpr uint32_t kBodyEggGuarded = 1129;
constexpr uint32_t kBodyStateHidden = 59;

// The load balance counters of the pinata workspace (its flags).
constexpr uint32_t kLoadBalanceProximity = 4;
constexpr uint32_t kLoadBalanceMoveAvoid = 10;
constexpr uint32_t kLoadBalanceThird = 14;

// The tags, classes and strategies the handler tests.
constexpr int32_t kTagCoughsUpGoodSweets = 63;  // never rolls for a bad sweet
constexpr int32_t kTagCatcherA = 41;
constexpr int32_t kTagCatcherB = 101;
constexpr int32_t kTagDedos = 383;
constexpr int32_t kTagSeedos = 387;
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagProfessor = 403;
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassHelper = 2;
constexpr int32_t kStrategyIdApproachRival = 1053;
constexpr int32_t kStrategyIdClimb = 1062;
constexpr uint32_t kStrategyIdTrampled = 1221;
constexpr int32_t kStrategyIdTrampleRuffian = 1222;
constexpr uint32_t kStrategyIdWretched = 1239;

// The player stats of who was watered.
constexpr uint32_t kStatWateredRuffian = 9276;
constexpr uint32_t kStatWateredHelper = 9275;
constexpr uint32_t kStatWateredAnimal = 9274;

// The happy meter events, feelings, experience and net correct actions the handler adds.
constexpr uint32_t kHappyWatered = 1;
constexpr uint32_t kHappyHitByFallingAvatar = 6;
constexpr uint32_t kHappyHelperWateredLike = 65;
constexpr uint32_t kHappyHelperWateredDislike = 66;
constexpr uint32_t kHappyPriority = 32000;
constexpr uint32_t kFeelingWatered = 6;
constexpr uint32_t kFeelingHit = 9;
constexpr uint32_t kEventWatered = 2;          // requirementsEvent_Watered
constexpr uint32_t kExperienceWateringCan = 3;  // supportPinataMemory_WateringCan
constexpr uint32_t kNetCorrectSelected = 8;
constexpr uint32_t kNetCorrectDeselected = 9;
constexpr uint32_t kNoOwner = 0xFFFFFFFEu;      // -2

constexpr int32_t kSweetBad = 11;
constexpr uint32_t kTargetKindPest = 3;
constexpr int32_t kHitKindA = 17;
constexpr int32_t kHitKindB = 36;
constexpr uint32_t kTrampleBySize = 4;
constexpr uint32_t kTrampleFlaggedBit = 3;

constexpr float kHalfDay = 43200.0f;  // 0x821618F0

// An avatar field of the strategy that holds `avatar` cleared.
template <typename Field>
void ClearIfAvatar(Field& field, avatar::avatarInst_s* avatar) {
  if (field == avatar) {
    field = nullptr;
  }
}

// An avatar field of the strategy that holds `from` takes `to` instead.
void ReplaceAvatar(Ptr<avatar::avatarInst_s>& field, avatar::avatarInst_s* from, avatar::avatarInst_s* to) {
  if (field == from) {
    field = to;
  }
}

// sceneMainPinataLoadBalanceGetNewKey, inlined: a key the strategy keeps (a byte, 0 until it has one) taken from one of
// the pinata workspace's load balance counters, which count from 1 to 127.
void TakeLoadBalanceKey(uint8_t& key, avatar::avatarInst_s* actor, uint32_t context) {
  uint8_t& counter = *entityScenePinataLoadBalanceCounter(actor->scene, context);
  if (key != 0) {
    return;
  }
  key = counter;
  const uint8_t next = static_cast<uint8_t>(counter + 1);
  counter = next;
  if (next > 127) {
    counter = 1;
  }
}

// The look at's joint effects row for the animal's tag, -1 for a decoy.
void SetLookAtJointEffects(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  if (support::supportPinataObjIsDecoy(actor) == 0) {
    strategy->_lookAt.tagIndex = table::tableJointEffectsGetTagIndex(entityScenePinataJointEffects(actor->scene), Tag(actor));
  } else {
    strategy->_lookAt.tagIndex = -1;
  }
}

// entityStrategyPinataAnimalDrinkMessage, inlined: 167 lets the drink source go, 322 ends the drink when it is about
// the source drunk from.
void DrinkMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgSceneRemove:
      if (scene::scenePinataFoodSource_s* source = strategy->_drink.foodSource; source != nullptr) {
        scene::scenePinataFoodSourceCloseRef(source);
        strategy->_drink.foodSource = nullptr;
      }
      break;
    case kMsgDrinkSourceGone:
      if (actor::AsMsg<MsgFoodSource>(msg)->source == strategy->_drink.foodSource) {
        entityStrategyPinataAnimalDrink_meSetMode(strategy, kDrinkModeDone);
      }
      break;
    default:
      break;
  }
}

// entityStrategyPinataAnimalHomeMessage, inlined: 160 forgets the home when it is the avatar removed; an interrupted
// visit (575) waiting to be let out looks for an exit, one on the way in, queued or in no visit sub state ends, and the
// rest carry on.
void HomeMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAvatarRemoved:
      if (actor::AsMsg<MsgAvatar>(msg)->avatar == strategy->_home.target) {
        strategy->_home.target = nullptr;
      }
      break;
    case kMsgHomeInterrupted:
      switch (strategy->subState) {
        case 75:
        case 76:
        case 79:
        case 80:
        case 81:
        case 83:
        case 84:
        case 85:
          break;
        case kHomeExitReady:
          entityStrategyPinataAnimalHome_meSetSubState(strategy, static_cast<uint32_t>(kHomeFindExit));
          break;
        default:
          entityStrategyPinataAnimalHome_meSetSubState(strategy, static_cast<uint32_t>(kHomeDone));
          break;
      }
      break;
    default:
      break;
  }
}

// 44: the animal joined a scene: its selectors built, the look at and proximity reset, its food source entry and load
// balance keys taken.
void OnSceneInsert(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalSelectorConstruct(strategy, actor->scene);
  entityStrategyPinataAnimalPointToPointSelectorConstruct(strategy, actor->scene);
  entityStrategyPinataAnimalRecreationSelectorConstruct(strategy, actor->scene);
  entityStrategyPinataAnimalPestSelectorConstruct(strategy, actor->scene);
  entityStrategyPinataAnimalSubGardenSelectorConstruct(strategy, actor->scene);
  entityStrategyPinataAnimalPlaySelectorConstruct(strategy, actor->scene);
  SetLookAtJointEffects(strategy, Actor(strategy));
  avatar::avatarInst_s* lookAtActor = Actor(strategy);
  strategy->_lookAt.isDisabled = 0;
  strategy->_proximity.disabledCount = 0;
  strategy->_lookAt.searchLoadBalanceTimer = 1.0f;
  TakeLoadBalanceKey(strategy->_proximity.proximityTickKey, lookAtActor, kLoadBalanceProximity);
  if (strategy->_selfFoodSource == nullptr) {
    avatar::avatarInst_s* self = Actor(strategy);
    strategy->_selfFoodSource = scene::scenePinataFoodSourceInsert(entityScenePinataFoodSources(self->scene), self, self, nullptr, 2, 1);
  }
  TakeLoadBalanceKey(strategy->_move.avoidGrowSlot, actor, kLoadBalanceMoveAvoid);
  TakeLoadBalanceKey(strategy->_move.avoidShrinkSlot, actor, kLoadBalanceMoveAvoid);
  TakeLoadBalanceKey(strategy->_exit.loadBalanceKey, actor, kLoadBalanceThird);
}

// A handle the strategy holds on the scene's targets released.
void ReleaseHandle(ds::dsHandleWorkspace_s* handles, Ptr<ds::dsHandleUnit_s>& field) {
  ds::dsHandleUnit_s* handle = field;
  ds::dsHandleCompare(handles, &handle);
  field = handle;
}

// 167: the animal leaves the scene: every handle on the scene's targets released (in the original's order), and the
// strategy marked removed.
void OnSceneRemove(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  ds::dsHandleWorkspace_s* handles = entityScenePinataTargetHandles(actor->scene);
  ReleaseHandle(handles, strategy->_exit.handle);
  ReleaseHandle(handles, strategy->_walkFromEgg.handle);
  ReleaseHandle(handles, strategy->_home.handle);
  ReleaseHandle(handles, strategy->_approachGarden.handle);
  ReleaseHandle(handles, strategy->handle_1360);
  ReleaseHandle(handles, strategy->_storkDeliverEgg.handle);
  ReleaseHandle(handles, strategy->_selectorTryToDoTargets.handle);
  strategy->sceneEnded = 1;
}

// 173: the scene loaded: the load balance keys taken and the last three counts of the spade and watering can
// reactions cleared.
void OnSceneLoaded(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  TakeLoadBalanceKey(strategy->_move.avoidGrowSlot, actor, kLoadBalanceMoveAvoid);
  TakeLoadBalanceKey(strategy->_move.avoidShrinkSlot, actor, kLoadBalanceMoveAvoid);
  TakeLoadBalanceKey(strategy->_exit.loadBalanceKey, actor, kLoadBalanceThird);
  for (uint32_t i = 1; i < 4; ++i) {
    strategy->_reactToSpadeHit.numberOfTimes[i] = 0;
    strategy->_reactToWateringCan.numberOfTimes[i] = 0;
  }
}

// 263: the animal was eaten: an animal's species gets the been eaten timer (the generator's eaten boost time added,
// generator2GeneratorSetSpeciesHasBeenEaten inlined), and the animal leaves the scene.
void OnEaten(avatar::avatarInst_s* actor) {
  const int32_t tag = Tag(actor);
  generator2::generator2ActiveList_s* list = entityScenePinataGenerator(actor->scene)->activeList;
  if (support::supportPinataTagClassify(tag) == kTagClassAnimal) {
    generator2::generator2ActivationData_s* data = &list->activeData[tags::SpeciesOf(tag)];
    if (data->isUsable != 0) {
      data->beenEatenTimer += list->eatenBoostTime;
      data->diedPenaltyTimer = 0.0f;
    }
  }
  scene::sceneAvatarRemoveInstX(actor);
}

// 264: the animal watered, when it is local, can be interacted with, is not reacting or hidden and stands within the
// water's reach: the player's stat of who was watered; a calm animal (class 0) feels it by its taste for water, cheered
// or scared and learning the watering can when that was new; a helper (class 2) watered from a source at node 2, or
// one that likes water, drinks it in, a hired helper picking its taste at random first.
void OnWatered(entityStrategyPinataAnimalInst_s* strategy, MsgWatered* msg, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  if (strategy->sceneEnded != 0 || pinataobj::pinataobjGetInteractionPossible(actor) == 0) {
    return;
  }
  if (BodyFlag(body, kBodyReacting) != 0 || body->_state.id == kBodyStateHidden) {
    return;
  }
  if (!avatar::IsLocal(actor)) {
    return;
  }
  ml::mlVec pos;
  avatarPosGet(actor, &pos);
  const float distance = DistanceXZ(pos, msg->centre);
  if (!(distance < msg->reach)) {
    return;
  }

  const int32_t tag = Tag(actor);
  if ((tag >= kTagRuffianFirst && tag <= kTagRuffianLast) || tag == kTagProfessor) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWateredRuffian);
  } else if (const int32_t tagClass = support::supportPinataTagClassify(tag); tagClass == kTagClassHelper) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWateredHelper);
  } else if (tagClass == kTagClassAnimal) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWateredAnimal);
  }

  // Water from a player with full permissions (2) reaches any animal, whether it likes water or not.
  const player::playerInst_s* const player = msg->player;
  const bool fullPlayer = player != nullptr && player->permissions == kPermissionsFull;
  const int32_t fighting = scenecontrol::entitySceneControlPinataFight2IsActorFighting(actor);
  entityBodyPinataAnimalInst_s* animal = AsAnimalBody(body);
  if (TagClass(actor) == 0) {
    const int32_t response = statsCommonGetWateredResponse(Stats(actor));
    if (fullPlayer || response == 1 || fighting != 0) {
      entityBodyPinataAnimalFeelingsSet(animal, &animal->_feelings, kFeelingWatered, 10.0f, 0);
      requirements::requirementsMemoryRememberEvent(kEventWatered, actor, actor, 1);
      entityBodyPinataAddHappyMeterEvent(&animal->pinataBody, &animal->pinataBody._happyMeter, kHappyWatered, kHappyPriority);
    }
    if (response == 1) {
      MsgGetCheered ask = MakeMsg<MsgGetCheered>(kMsgGetCheered);
      SendTo(actor, &ask);
      if (!(ask.cheered > 0.0f)) {
        support::supportPinataMemoryAddExperience(actor, kExperienceWateringCan, 0, 0);
      }
      support::supportPinataMsg_Send_SetCheered(actor, 1.0f, 0);
    } else if (response == 2 && (fullPlayer || fighting != 0)) {
      MsgGetScared ask = MakeMsg<MsgGetScared>(kMsgGetScared);
      SendTo(actor, &ask);
      if (!(ask.scared > 0.0f)) {
        support::supportPinataMemoryAddExperience(actor, kExperienceWateringCan, 0, 0);
      }
      support::supportPinataMsg_Send_SetScared(actor, &msg->centre, nullptr, 1, 5.0f);
    }
  }

  if (TagClass(actor) != 2) {
    return;
  }
  if (!fullPlayer && BodyFlag(ActorBody(actor), kBodyLikesWater) == 0) {
    return;
  }
  uint8_t& lastPlayer = pinataactor::PinataActorOf(actor)->talkToPlayerData.sessionKey;
  if (const cursor::cursorInst_s* cursor = msg->cursor; cursor != nullptr) {
    lastPlayer = static_cast<uint8_t>(cursor->sessionKey);
  } else {
    lastPlayer = msg->player->key;
  }
  entityBodyPinataAnimalFeelingsSet(animal, &animal->_feelings, kFeelingWatered, 10.0f, 0);
  requirements::requirementsMemoryRememberEvent(kEventWatered, actor, actor, 1);
  if (support::supportPinataTagIsHiredHelp(tag) != 0) {
    actor::actorBodyInst_s* tasteBody = ActorBody(actor);
    if (BodyFlag(tasteBody, kBodyLikesWater) == 0 && BodyFlag(tasteBody, kBodyDislikesWater) == 0) {
      // mlRndInstInt inlined: a positive draw likes water.
      uint32_t* seed = ml::mlRndGetGlobalPtr();
      *seed = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
      BodyFlag(body, static_cast<int32_t>(*seed) > 0 ? kBodyLikesWater : kBodyDislikesWater) = 1;
    }
    const char* transition = nullptr;
    if (BodyFlag(ActorBody(actor), kBodyLikesWater) != 0) {
      entityBodyPinataAddHappyMeterEvent(&animal->pinataBody, &animal->pinataBody._happyMeter, kHappyHelperWateredLike, kHappyPriority);
      transition = kTransitionCheer;
    } else {
      entityBodyPinataAddHappyMeterEvent(&animal->pinataBody, &animal->pinataBody._happyMeter, kHappyHelperWateredDislike, kHappyPriority);
      transition = kTransitionDisappoint;
    }
    actor::actorMindGoal_s* goal = actor::actorMindGoalAddToHead(ActorMind(actor), actor::actorMindGoalId_GoToStateUsingButtons);
    CopyName(GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(goal)->extra.transitionDb, kGoalTransitionSize, transition);
  }
  if (Tag(actor) == kTagDedos) {
    support::supportPinataMsg_Send_ActorInteruptDastardos(actor, 0.0f);
  }
}

// 300: a cursor selected the animal or let it go: the selection count and the body's selected flag, the player told,
// and the net correction added.
void OnCursorSelect(entityStrategyPinataAnimalInst_s* strategy, MsgCursorSelect* msg, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  if (msg->selected != 0) {
    if (strategy->selected == 0) {
      BodyFlag(body, kBodySelected) = 1;
    }
    ++strategy->selected;
    support::supportPinataMsg_Send_PlayerFocused(actor, MsgWordAsPointer<player::playerInst_s>(1));
    scenecontrol::entitySceneControlPinataNetCorrectAddObject(actor, kNetCorrectSelected, static_cast<uint8_t>(msg->cursor->sessionKey));
    return;
  }
  const int32_t count = strategy->selected - 1;
  strategy->selected = count;
  if (count == 0) {
    BodyFlag(body, kBodySelected) = 0;
  }
  support::supportPinataMsg_Send_PlayerFocused(actor, nullptr);
  scenecontrol::entitySceneControlPinataNetCorrectAddObject(actor, kNetCorrectDeselected, kNoOwner);
}

// 457: a sweet eaten: a bad one (kind 11) is coughed up by the species that always does, else by the chance the illness
// table gives the animal's logical size failing.
void OnSweetEaten(entityStrategyPinataAnimalInst_s* strategy, MsgSweetEaten* msg, avatar::avatarInst_s* actor) {
  if (msg->kind != kSweetBad) {
    return;
  }
  if (Tag(actor) != kTagCoughsUpGoodSweets) {
    const uint32_t size = support::supportPinataMsg_Send_GetLogicalSize(actor);
    const float chance = strategy->_table.illness[size + 10];
    if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance) != 0) {
      return;
    }
  }
  msg->coughUp = 1;
}

// 487: whether the trampler may trample the animal: never the professor by a catcher trampling ruffians (answered 0
// and the handler's result 0); else only with trampling by size on, the trampler big enough by the trampled strategy's
// margin, and walking at the animal.
uint32_t OnCanTrample(entityStrategyPinataAnimalInst_s* strategy, MsgCanTrample* msg, avatar::avatarInst_s* actor) {
  const auto* params = reinterpret_cast<const entityStrategyPinataAnimalIdMoveParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdTrampled));
  avatar::avatarInst_s* trampler = msg->trampler;
  if (Tag(actor) == kTagProfessor) {
    const int32_t tramplerTag = Tag(trampler);
    if ((tramplerTag == kTagCatcherA || tramplerTag == kTagCatcherB) && static_cast<int32_t>(ActorStrategy(trampler)->_strategy.strategyId) == kStrategyIdTrampleRuffian) {
      msg->answer = 0;
      return 0;
    }
  }
  if ((static_cast<uint32_t>(strategy->_trample.enabledMask) & kTrampleBySize) != 0) {
    const uint32_t tramplerSize = support::supportPinataMsg_Send_GetLogicalSize(trampler);
    const uint32_t animalSize = support::supportPinataMsg_Send_GetLogicalSize(actor);
    if (static_cast<int32_t>(tramplerSize - animalSize) >= static_cast<int32_t>(params->avoidStep)) {
      if (support::supportAvatarVelocityIsTowardsAvatarXZ(msg->trampler, actor) != 0) {
        msg->answer = 1;
        return 1;
      }
    }
  }
  msg->answer = 0;
  return 1;
}

// 548: hit by a falling avatar (kinds 17 and 36), unless removed or ignoring them: the happy meter's event, and a
// local animal that dislikes it is scared from where it was hit, and feels it.
void OnHitByFallingAvatar(entityStrategyPinataAnimalInst_s* strategy, MsgHitByFallingAvatar* msg, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  if (strategy->sceneEnded != 0 || BodyFlag(body, kBodyIgnoresFallingAvatars) != 0) {
    return;
  }
  const int32_t kind = msg->kind;
  if (kind != kHitKindA && kind != kHitKindB) {
    return;
  }
  entityBodyPinataAnimalInst_s* animal = AsAnimalBody(body);
  entityBodyPinataAddHappyMeterEvent(&animal->pinataBody, &animal->pinataBody._happyMeter, kHappyHitByFallingAvatar, kHappyPriority);
  if (!avatar::IsLocal(actor)) {
    return;
  }
  if (statsCommonGetHitByFallingResponse(Stats(actor)) == 1) {
    support::supportPinataMsg_Send_SetScared(actor, &msg->where, nullptr, 1, 5.0f);
  }
  entityBodyPinataAnimalFeelingsSet(animal, &animal->_feelings, kFeelingHit, 10.0f, 0);
}

// 573: a move request: refused (the answer bits stored back unchanged) while attached, while one is accepted or while
// entering a home; else taken as the request, with a 3 second expiry, and bit 0 of the answer set.
void OnMoveRequest(entityStrategyPinataAnimalInst_s* strategy, MsgMoveRequest* msg, actor::actorBodyInst_s* body) {
  if (BodyFlag(body, kBodyAttached) != 0) {
    return;
  }
  entityStrategyPinataAnimalMoveRequestInst_s& request = strategy->_moveRequest;
  const uint32_t accepted = request.isAccepted;
  const float radius = msg->radius;
  avatar::avatarInst_s* sender = msg->sender;
  if (accepted != 0 || strategy->subState == 77) {
    // Retail quirk: the refusal ORs 0 into the answer bits and stores them back.
    msg->answer = msg->answer;
    return;
  }
  request.radius = radius;
  request.sender = sender;
  request.isAccepted = 0;
  request.expireTimer = 3.0f;
  request.wp = msg->wp;
  msg->answer |= 1u;
}

// 581: a bad smell: an animal (class 0) whose stats dislike bad smells is scared from the source.
void OnBadSmell(MsgAvatar* msg, avatar::avatarInst_s* actor) {
  if (TagClass(actor) != 0 || statsCommonGetDislikesBadSmells(Stats(actor)) == 0) {
    return;
  }
  ml::mlVec pos;
  avatarPosGet(msg->avatar, &pos);
  support::supportPinataMsg_Send_SetScared(actor, &pos, msg->avatar, 1, 5.0f);
}

}  // namespace

// The word the current strategy's message slot sets to keep the default handler from seeing the message. Native only.
uint32_t& entityStrategyPinataAnimalMessageHandled() {
  return gMessageHandled;
}

// entityStrategyPinataAnimalMessage(strategy, msg): a "become resident" message (529) the animal may take makes it a
// resident (a pest through the resident message, others by asking for strategy 1056); then the current strategy's
// handler (its table entry's message slot) sees the message, and when it did not take it, the default handler. The
// actor strategy's handler runs last unless the default handler refused.
uint32_t entityStrategyPinataAnimalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  gMessageHandled = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (msg->id == kMsgBecomeResident && entityStrategyPinataAnimalResidentCanBecomeResident(strategy, 0) != 0) {
    BodyFlag(body, kBodyResident) = 1;
    if (support::supportPinataTagIsPest(Tag(actor)) != 0) {
      support::supportPinataMsg_Send_SetResident(actor, 1, 1);
    } else {
      ActorStrategy(actor)->_selector.priorityNextStrategy = kResidentStrategy;
    }
  }
  const int32_t current = strategy->_selector.staticTableActiveEntryIndex;
  if (current != -1) {
    entityStrategyPinataSelectorEntry_s* entry = &static_cast<entityStrategyPinataSelectorEntry_s*>(strategy->_selector.table)[current];
    if (entry != nullptr && entry->message != nullptr) {
      entry->message(strategy, msg);
    }
  }
  if (gMessageHandled == 0) {
    const uint32_t result = entityStrategyPinataAnimal_meDefaultHandler(strategy, msg);
    if (result == 0) {
      return result;
    }
  }
  return actor::_actorStrategyMessageHandler(&strategy->_strategy, msg);
}
DETIP_NATIVE(sub_824A99F0, entityStrategyPinataAnimalMessage);

// entityStrategyPinataAnimal_meAvatarRemoved(strategy, avatar): every field of the strategy that refers to the avatar
// cleared, with what goes with it: the body's noticed helper and guarded egg flags, the completed directed command,
// the home (whose failure is handled), and the move request.
void entityStrategyPinataAnimal_meAvatarRemoved(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  ClearIfAvatar(strategy->_now.target, avatar);
  ClearIfAvatar(strategy->_next.target, avatar);
  ClearIfAvatar(strategy->_prev.target, avatar);
  ClearIfAvatar(strategy->_protectBaby.baby, avatar);
  ClearIfAvatar(strategy->_protectBaby.smashTarget, avatar);
  ClearIfAvatar(strategy->_guard.objectToGuard, avatar);
  ClearIfAvatar(strategy->_drink.target, avatar);
  ClearIfAvatar(strategy->_sleepingGround.ignoreAvatar, avatar);
  ClearIfAvatar(strategy->_helperGiveProp.prop, avatar);
  ClearIfAvatar(strategy->_trappedBreakout.smashTarget, avatar);
  ClearIfAvatar(strategy->_play.playmate, avatar);
  ClearIfAvatar(strategy->_play.playmateWanted, avatar);
  if (strategy->_reactToNearbyInterest.nearbyCandidate == avatar) {
    actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
    strategy->_reactToNearbyInterest.nearbyCandidate = nullptr;
    BodyFlag(body, kBodyNoticedHelper) = 0;
  }
  ClearIfAvatar(strategy->_helperInteractWithAnimal.animalWaiting, avatar);
  ClearIfAvatar(strategy->_helperInteractWithAnimal.animalInteracting, avatar);
  ClearIfAvatar(strategy->_interactWithHelper.helper, avatar);
  entityStrategyPinataAnimalSmashAvatarRemoved(strategy, avatar);
  ClearIfAvatar(strategy->_directed.current.target, avatar);
  ClearIfAvatar(strategy->_directed.wanted.target, avatar);
  entityStrategyPinataAnimalDirectedCommand_s& completed = strategy->_directed.pending;
  if (completed.target == avatar) {
    completed.isSet = 0;
    completed.target = nullptr;
    completed.reason = 0;
    completed.wp = {};
    completed.pendingCount = 0;
    completed.expireTimer = 0.0f;
  }
  ClearIfAvatar(strategy->_parent.currentParent, avatar);
  if (strategy->_egg.currentEgg == avatar) {
    actor::actorBodyInst_s* body = ActorBody(Actor(strategy));
    strategy->_egg.currentEgg = nullptr;
    BodyFlag(body, kBodyEggGuarded) = 0;
  }
  if (strategy->_goHome.anyHome == avatar) {
    strategy->_goHome.anyHome = nullptr;
    entityStrategyPinataAnimalHomeFailX(strategy);
  }
  ClearIfAvatar(strategy->_home.target, avatar);
  entityStrategyPinataAnimalMoveRequestInst_s& request = strategy->_moveRequest;
  if (request.sender == avatar) {
    request.expireTimer = 0.0f;
    request.isAccepted = 0;
    request.radius = 0.0f;
    request.sender = nullptr;
    request.wp = {};
  }
}
DETIP_NATIVE(sub_824AB650, entityStrategyPinataAnimal_meAvatarRemoved);

// The animal was busy with someone, or remembers them, who is not there because a mod is missing
// (game/tags/tags_dormant.h): the pointers were read as none, and what else goes with them is done here as
// entityStrategyPinataAnimal_meAvatarRemoved does it. A running strategy expects the one it is about, so the animal finds
// something else to do, unless a controller has it (which looks for itself) or it is at home. Native only.
void entityStrategyPinataAnimalLostSomeone(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const actor = Actor(strategy);
  actor::actorBodyInst_s* const body = ActorBody(actor);
  if (strategy->_reactToNearbyInterest.nearbyCandidate == nullptr) {
    BodyFlag(body, kBodyNoticedHelper) = 0;
  }
  if (strategy->_egg.currentEgg == nullptr) {
    BodyFlag(body, kBodyEggGuarded) = 0;
  }
  if (strategy->_goHome.anyHome == nullptr) {
    entityStrategyPinataAnimalHomeFailX(strategy);
  }
  if (TagClass(actor) == kTagClassAnimal && strategy->_home.hasEntered == 0 && entityStrategyPinataAnimalGetController(strategy) == nullptr) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}

// entityStrategyPinataAnimal_meDefaultHandler(strategy, msg): the messages every animal strategy shares, after the
// running strategy's own handler passed on one: the eat, drink and home strategies see it first, then the case for its
// id (scene insert, load and removal, avatars removed or exchanged, watering, cursor selection, trampling, directing,
// move requests, the controller's messages and the rest). Returns 1, or 0 when a trampling of the professor is
// refused, which keeps the actor strategy's handler from seeing the message.
uint32_t entityStrategyPinataAnimal_meDefaultHandler(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalEatMessage(strategy, msg);
  DrinkMessage(strategy, msg);
  HomeMessage(strategy, msg);

  switch (msg->id) {
    case kMsgSceneInsert:
      OnSceneInsert(strategy, actor);
      break;
    case kMsgAvatarExchanged: {
      const MsgAvatarExchanged* exchanged = actor::AsMsg<MsgAvatarExchanged>(msg);
      avatar::avatarInst_s* from = exchanged->from;
      avatar::avatarInst_s* to = exchanged->to;
      ReplaceAvatar(strategy->_directed.current.target, from, to);
      ReplaceAvatar(strategy->_directed.wanted.target, from, to);
      ReplaceAvatar(strategy->_moveRequest.sender, from, to);
      ReplaceAvatar(strategy->_now.target, from, to);
      ReplaceAvatar(strategy->_next.target, from, to);
      break;
    }
    case kMsgAvatarRemoved:
    case kMsgAvatarGone:
    case kMsgAvatarGoneB:
      entityStrategyPinataAnimal_meAvatarRemoved(strategy, actor::AsMsg<MsgAvatar>(msg)->avatar);
      break;
    case kMsgForgetInvite:
      if (actor::AsMsg<MsgAvatar>(msg)->avatar == strategy->_fightAudience.fightAudience) {
        strategy->_fightAudience.fightAudience = nullptr;
      }
      break;
    case kMsgSceneRemove:
      OnSceneRemove(strategy, actor);
      break;
    case kMsgLookAtRemoved: {
      // The look at's current and next points are compared with the avatar's address, as the original does.
      const void* removed = static_cast<avatar::avatarInst_s*>(actor::AsMsg<MsgAvatar>(msg)->avatar);
      if (static_cast<const void*>(strategy->_lookAt.current) == removed) {
        strategy->_lookAt.current = nullptr;
      }
      if (static_cast<const void*>(strategy->_lookAt.next) == removed) {
        strategy->_lookAt.next = nullptr;
      }
      break;
    }
    case kMsgSceneLoaded:
      OnSceneLoaded(strategy, actor);
      break;
    case kMsgScenePostLoaded:  // native only
      if (tags::GardenDormant().LostSomeone(strategy)) {
        entityStrategyPinataAnimalLostSomeone(strategy);
      }
      break;
    case kMsgRefreshJointEffects: {
      avatar::avatarInst_s* self = Actor(strategy);
      if (self->scene != nullptr) {
        SetLookAtJointEffects(strategy, self);
      }
      break;
    }
    case kMsgEaten:
      OnEaten(actor);
      break;
    case kMsgWatered:
      OnWatered(strategy, actor::AsMsg<MsgWatered>(msg), actor, body);
      break;
    case kMsgGetFoodSource:
      actor::AsMsg<MsgFoodSource>(msg)->source = strategy->_selfFoodSource;
      break;
    case kMsgCursorSelect:
      OnCursorSelect(strategy, actor::AsMsg<MsgCursorSelect>(msg), actor, body);
      break;
    case kMsgStayForObject: {
      const MsgStayForObject* stay = actor::AsMsg<MsgStayForObject>(msg);
      avatar::avatarInst_s* object = stay->object;
      // Retail quirk: an object without stats reads guest address 840 instead; natively that is taken as 0.
      if (object != nullptr && JuiceOf(object) != nullptr && Stats(object) != nullptr && statsCommonGetStaysForObject(Stats(object)) != 0) {
        app::appScene_s* scene = stay->scene;
        const garden::gardenMain_s* garden = entityScenePinataGarden(scene);
        strategy->_exit.cameFromTrapTimer = kHalfDay / garden->time->timeScale;
      }
      break;
    }
    case kMsgGuardSentTo: {
      const MsgGuardSentTo* sent = actor::AsMsg<MsgGuardSentTo>(msg);
      if (Tag(actor) == sent->tag && actor != sent->guard) {
        entityStrategyPinataAnimalInst_s* own = ActorStrategy(actor);
        if (own->_guard.objectToGuard == sent->target) {
          own->_guard.objectToGuard = nullptr;
        }
      }
      break;
    }
    case kMsgInterruptDastardos: {
      const int32_t tag = Tag(actor);
      if (tag == kTagDedos || tag == kTagSeedos) {
        support::supportPinataMsg_Send_ActorInteruptDastardos(actor, 0.0f);
      }
      break;
    }
    case kMsgSweetEaten:
      OnSweetEaten(strategy, actor::AsMsg<MsgSweetEaten>(msg), actor);
      break;
    case kMsgClearStayForObject:
      strategy->_exit.cameFromTrapTimer = 0.0f;
      break;
    case kMsgTargetRemoved:
      if (actor::AsMsg<MsgWord>(msg)->value == kTargetKindPest && support::supportPinataTagIsPest(Tag(actor)) != 0) {
        // entityStrategyPinataAnimalPestSetInitialBadBehaviourDelay, inlined.
        strategy->_pestSelectBehaviour.badBehaviourDelayTime = statsCommonGetPestBadBehaviourDelay(Stats(Actor(strategy)));
      }
      break;
    case kMsgCanTrample:
      return OnCanTrample(strategy, actor::AsMsg<MsgCanTrample>(msg), actor);
    case kMsgCanTrampleFlagged:
      if (BodyFlag(body, kBodyTrampleFlagged) == 0) {
        actor::AsMsg<MsgWord>(msg)->value = 0;
      } else {
        actor::AsMsg<MsgWord>(msg)->value = (static_cast<uint32_t>(strategy->_trample.enabledMask) >> kTrampleFlaggedBit) & 1u;
      }
      break;
    case kMsgDirect: {
      // entityStrategyPinataAnimalDirectedCancelPending, inlined: the completed command cleared.
      entityStrategyPinataAnimalDirectedCommand_s& completed = strategy->_directed.pending;
      completed.isSet = 0;
      completed.target = nullptr;
      completed.reason = 0;
      completed.wp = {};
      completed.pendingCount = 0;
      completed.expireTimer = 0.0f;
      MsgDirect* direct = actor::AsMsg<MsgDirect>(msg);
      entityStrategyPinataAnimalDirectedGive(strategy, direct->actor, direct->target, &direct->pos, direct->command, direct->flag);
      break;
    }
    case kMsgSetInvite:
      strategy->_fightAudience.fightAudience = actor::AsMsg<MsgAvatar>(msg)->avatar;
      break;
    case kMsgAskNoController:
      if (strategy->_controller != nullptr) {
        actor::AsMsg<MsgWord>(msg)->value = 0;
      }
      break;
    case kMsgAskNotClimbing:
      if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdClimb) {
        actor::AsMsg<MsgWord>(msg)->value = 0;
      }
      break;
    case kMsgSetLookAtDisabled:
      strategy->_lookAt.isDisabled = actor::AsMsg<MsgWord>(msg)->value;
      break;
    case kMsgControllerFirst:
    case kMsgControllerSecond:
    case kMsgControllerThird:
    case kMsgControllerFourth:
      if (avatar::avatarInst_s* controller = strategy->_controller; controller != nullptr) {
        actor::SendMsg(controller, msg);
      }
      break;
    case kMsgIsFollowingParent: {
      MsgAvatarAnswer* asked = actor::AsMsg<MsgAvatarAnswer>(msg);
      asked->answer = asked->avatar == strategy->_parent.currentParent ? 1u : 0u;
      break;
    }
    case kMsgWretched:
      if (TagClass(actor) == 0 && actor::AsMsg<MsgWretched>(msg)->ignored == 0) {
        const auto* params = reinterpret_cast<const WretchedParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdWretched));
        // fcfid of the zero extended word, rounded to float.
        strategy->_wretched.leaveChance = static_cast<float>(params->leaveChance);
      }
      break;
    case kMsgHitByFallingAvatar:
      OnHitByFallingAvatar(strategy, actor::AsMsg<MsgHitByFallingAvatar>(msg), actor, body);
      break;
    case kMsgSetRivalTarget:
      if (static_cast<int32_t>(ActorStrategy(actor)->_strategy.strategyId) != kStrategyIdApproachRival) {
        AsAnimalBody(body)->rivalTarget = actor::AsMsg<MsgAvatar>(msg)->avatar;
      }
      break;
    case kMsgAbortState:
      strategy->isUnavailableForInteractionExtra = actor::AsMsg<MsgWord>(msg)->value != 0 ? 1u : 0u;
      break;
    case kMsgMoveRequest:
      OnMoveRequest(strategy, actor::AsMsg<MsgMoveRequest>(msg), body);
      break;
    case kMsgForceRest:
      strategy->isBeingDirectedTo = 1;
      strategy->restTimer = actor::AsMsg<MsgFloat>(msg)->value;
      break;
    case kMsgBadSmell:
      OnBadSmell(actor::AsMsg<MsgAvatar>(msg), actor);
      break;
    case kMsgPlayInvite:
      strategy->_play.playmateWanted = actor::AsMsg<MsgAvatar>(msg)->avatar;
      BodyFlag(body, kBodyPlayInvited) = 1;
      break;
    case kMsgNoticeHelper: {
      avatar::avatarInst_s* helper = actor::AsMsg<MsgAvatar>(msg)->avatar;
      strategy->_reactToNearbyInterest.nearbyCandidate = helper;
      strategy->_reactToNearbyInterest.nearbyCandidateAbortTimer = 0.5f;
      BodyFlag(body, kBodyNoticedHelper) = 1;
      break;
    }
    case kMsgOfferAnimal: {
      MsgAvatarAnswer* offer = actor::AsMsg<MsgAvatarAnswer>(msg);
      if (strategy->_helperInteractWithAnimal.animalWaiting != nullptr) {
        offer->answer = 0;
      } else {
        strategy->_helperInteractWithAnimal.animalWaiting = offer->avatar;
        offer->answer = 1;
      }
      break;
    }
    case kMsgAskNotBusy:
      if (strategy->_controller != nullptr) {
        actor::AsMsg<MsgWord>(msg)->value = 0;
      }
      if (strategy->isUnavailableForInteractionExtra != 0) {
        actor::AsMsg<MsgWord>(msg)->value = 0;
      }
      break;
    case kMsgSmashAvatarRemoved:
      entityStrategyPinataAnimalSmashAvatarRemoved(strategy, actor::AsMsg<MsgAvatar>(msg)->avatar);
      break;
    default:
      break;
  }
  return 1;
}
DETIP_NATIVE(sub_824A9AD8, entityStrategyPinataAnimal_meDefaultHandler);

}  // namespace detip::native::entity
