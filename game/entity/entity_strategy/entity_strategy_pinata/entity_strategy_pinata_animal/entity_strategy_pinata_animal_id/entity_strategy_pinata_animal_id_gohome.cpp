// entity_strategy_pinata_animal_id_gohome, native: the GoHome strategy: an animal goes home (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_gohome.cpp).

#include <algorithm>
#include <bit>
#include <cstdlib>

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyNone = 1000;
constexpr int32_t kStrategyIdGoHome = 1108;
constexpr uint32_t kGroupFirst = 0x10000000;   // an interrupt of the first group
constexpr uint32_t kGroupSecond = 0x20000000;  // an interrupt of the second group

constexpr uint32_t kStatGoHomeBlocked = 9032;  // player stats
constexpr uint32_t kStatGoHomeAllowed = 9064;
constexpr uint32_t kMsgHomeAvailable = 289;    // +4 the animals coming, +8 the animal, +12 the answer
constexpr uint32_t kRequirementHome = 4;       // the home requirement of the tag's requirements unit (+16)

// The GoHome sub states.
constexpr uint32_t kSubStateReachedEntrance = 3;   // moving to the home's entrance
constexpr uint32_t kSubStateGiveUp = 40;            // disappointed, then the next home or something else
constexpr uint32_t kSubStateEnter = 47;
constexpr uint32_t kSubStateExit = 48;
constexpr uint32_t kSubStateInside = 56;            // what the Home strategy's enter leaves once the animal is in
constexpr uint32_t kSubStateWaitToEnter = 58;
constexpr uint32_t kSubStateApproachA = 78;
constexpr uint32_t kSubStateApproachB = 84;
constexpr uint32_t kSubStateWaitForGround = 85;
constexpr uint32_t kSubStateMoveToEntrance = 91;
constexpr uint32_t kSubStateHomeClosed = 105;       // disappointed after a minute's wait
constexpr uint32_t kSubStateScout = 127;            // scouting towards the home
constexpr uint32_t kHomeEnterHome = 0;              // entityStrategyPinataAnimalHomeEnterInit's mode for a home

constexpr int32_t kScoutModeGivenUp = 3;
constexpr uint32_t kInterruptsMoving = 0x10000080;  // handled one at a time on the way
constexpr interruptMask_s kInterruptsElsewhere = {{0x16800BDB, 0x20000197}};  // 0x820E6E78: the other sub states
constexpr interruptMask_s kInterruptsSpecial = {{0x1FFFFFFF, 0x200007FF}};    // 0x820E6E80: the special characters

constexpr int32_t kTagShopper = 383;    // crosses reluctant surfaces on the way home
constexpr int32_t kTagStork = 385;
constexpr int32_t kTagSeedos = 387;
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagDastardos = 402;
constexpr uint32_t kClassHome = 18;
constexpr uint32_t kTagClassHungry = 2;  // the actor's tag class the special characters handle their own mask in

constexpr uint32_t kBodyFirstVisit = 1139;
constexpr uint32_t kBodyCanEnterHome = 1107;
constexpr uint32_t kBodyOnGround = 1062;
constexpr uint32_t kBodyInHome = 1051;
constexpr uint32_t kBodyVisitFailed = 1124;
constexpr uint32_t kBodyKeepsAway = 1190;
constexpr uint32_t kBodyOfferedHome = 1191;
constexpr uint32_t kSeedosHomeIgnoreBits = 0xFFFF3EF7;  // Seedos' body drops these hit resolver ignore bits

constexpr float kHomeClosedWait = 60.0f;  // 0x821611C0
constexpr float kFarAway = 1e9f;          // 0x8216182C

// objMsg_e 289: whether a home takes the animal.
struct MsgHomeAvailable_s {
  obj::objMsg_s header;
  int32_t count;                    // +0x04 the animals coming
  Ptr<avatar::avatarInst_s> actor;  // +0x08
  uint32_t answer;                  // +0x0C
};

bool HandleSingle(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask) {
  return entityStrategyPinataAnimalInterruptHandleSingle(strategy, mask) != 0;
}

uint32_t QueryPlayerStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
}

// An allocated home list destroyed and freed.
void FreeList(ds::dsList2_s* list) {
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
}

// A home list's avatar at index.
avatar::avatarInst_s* HomeAt(const ds::dsList2_s* list, uint32_t index) {
  return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<const uint8_t*>(list->base) + list->blockSize * index);
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalIdGoHome_meSetSubState(strategy, subState);
}

// meFindClosestAvailableInList(list, actor): the closest home of list (within 1e9 squared) whose target the animal can
// reach: its home target found, or a safe front position at the home within twice the body's reach. Null for none.
avatar::avatarInst_s* meFindClosestAvailableInList(ds::dsList2_s* list, avatar::avatarInst_s* actor) {
  const uint32_t count = list->listSize;
  if (count == 0) {
    return nullptr;
  }
  ml::mlVec own;
  avatar::avatarPosGet(actor, &own);
  avatar::avatarInst_s* best = nullptr;
  float bestDistance = kFarAway;
  for (uint32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* home = HomeAt(list, i);
    ml::mlVec pos;
    avatar::avatarPosGet(home, &pos);
    const float distance = DistanceSq(own, pos);
    if (!(distance < bestDistance)) {
      continue;
    }
    bool reachable = false;
    ds::dsHandleUnit_s* group = pinataavatar::pinataavatarGetTargetGroup(home);
    if (group != nullptr) {
      const Ptr<ds::dsHandleUnit_s> handle = group;
      Ptr<ds::dsHandleUnit_s> found = nullptr;
      reachable = *meGetHomeTarget(&found, actor, &handle, home, 1, 0, 0) != nullptr;
    }
    if (!reachable) {
      entityStrategyPinataAnimalInst_s* strategy = ActorStrategy(actor);
      const float reach = BodyReach(Body(strategy)) * 2.0f;
      ml::mlVec front;
      reachable = support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &front, 0, home, 1, 0, 0.0f, reach) != 0;
    }
    if (reachable) {
      bestDistance = distance;
      best = home;
    }
  }
  return best;
}
DETIP_NATIVE(sub_82460048, meFindClosestAvailableInList);

// meCheckVisitedHomes(strategy): one visited home a tick (at the visit index, which wraps): when the current home is
// still available and this one is closer, the animal turns to approach it instead.
void meCheckVisitedHomes(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  avatar::avatarInst_s* current = strategy->_now.target;
  avatar::avatarInst_s* home = HomeAt(goHome.visitedHomeList, static_cast<uint32_t>(goHome.checkOldIdx));
  if (home != current && entityStrategyPinataAnimalIdGoHome_meIsAvailable(strategy, current) != 0) {
    ml::mlVec own;
    ml::mlVec other;
    avatar::avatarPosGet(Actor(strategy), &own);
    avatar::avatarPosGet(strategy->_now.target, &other);
    const ml::mlVec centre = own - other;
    avatar::avatarPosGet(home, &other);
    const float currentDistance = LengthSq(centre);
    const float homeDistance = DistanceSq(own, other);
    if (homeDistance < currentDistance) {
      actor::actorMindGoalListClear(Mind(strategy));
      if (entityStrategyPinataAnimalIdGoHome_meInitApproach(strategy, home) != 0) {
        strategy->_now.target = home;
      }
    }
  }
  const uint32_t next = static_cast<uint32_t>(goHome.checkOldIdx) + 1;
  goHome.checkOldIdx = static_cast<int32_t>(next);
  if (next >= static_cast<ds::dsList2_s*>(goHome.visitedHomeList)->listSize) {
    goHome.checkOldIdx = 0;
  }
}
DETIP_NATIVE(sub_824601B8, meCheckVisitedHomes);

// meOnFailedToApproachHomeAfterScout(strategy): reluctant surfaces avoided again and the strategy ends (sub state 40);
// Seedos (tag 387) instead tries strategy 1209 when his body's +1139 is set, else leaves the same way the failed
// visits of tag 385 do.
void meOnFailedToApproachHomeAfterScout(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  if (actor->_pinata.tag != kTagSeedos) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
    SetSubState(strategy, kSubStateGiveUp);
    return;
  }
  if (BodyFlagAt(ActorBody(actor), kBodyFirstVisit) != 0) {
    TryToDo(strategy, 1209);
    return;
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  support::supportPinataHelperTryToGoHome(strategy);
}
DETIP_NATIVE(sub_824608F0, meOnFailedToApproachHomeAfterScout);

// meGotIntoHome(strategy): the mind remembers the home; the special characters go on in their own way (tag 385, 387,
// 402), any other animal tries strategy 1054, or ends the visit (its body flagged +1124).
void meGotIntoHome(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  AnimalMind(actor)->memoryHome = strategy->_now.target;
  switch (actor->_pinata.tag) {
    case kTagStork:
      scenecontrol::entitySceneControlPinataStorkAtHomeInit(actor);
      return;
    case kTagSeedos:
      scenecontrol::entitySceneControlPinataSeedosHasGotHome(actor);
      return;
    case kTagDastardos:
      scenecontrol::entitySceneControlPinataDastardosAtHomeInit(&strategy->_strategy);
      return;
    default:
      if (TryToDo(strategy, 1054) == 0) {
        entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 1, 0);
      }
      return;
  }
}
DETIP_NATIVE(sub_824602F0, meGotIntoHome);

// meEntityStrategyPinataAnimalIdGoHomeYoinkAvatar(strategy, avatar): a home taken away (an avatar of class 18) is
// dropped from the home candidates and the homes visited, and the visit index wrapped to the visited list's new size.
// Retail quirk: an empty visited list traps on the division (the original's twllei); natively the program stops.
void meEntityStrategyPinataAnimalIdGoHomeYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  if (support::supportPinataTagClassify(avatar->_pinata.tag) != static_cast<int32_t>(kClassHome)) {
    return;
  }
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  for (ds::dsList2_s* list : {static_cast<ds::dsList2_s*>(goHome.homeList), static_cast<ds::dsList2_s*>(goHome.visitedHomeList)}) {
    if (list == nullptr) {
      if (list == goHome.visitedHomeList) {
        return;
      }
      continue;
    }
    for (uint8_t* block = list->base; block < static_cast<uint8_t*>(list->top); block += list->blockSize) {
      if (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block) == avatar) {
        ds::dsList2RemoveBlockQuick(list, block);
        break;
      }
    }
  }
  const uint32_t index = static_cast<uint32_t>(goHome.checkOldIdx);
  const uint32_t count = static_cast<ds::dsList2_s*>(goHome.visitedHomeList)->listSize;
  if (count == 0) {
    std::abort();
  }
  goHome.checkOldIdx = static_cast<int32_t>(index - (index / count) * count);
}
DETIP_NATIVE(sub_82460810, meEntityStrategyPinataAnimalIdGoHomeYoinkAvatar);

// The home candidates without the current home, which moves to the homes visited (a list made on the first visit);
// the closest available candidate left becomes the current home, null for none.
avatar::avatarInst_s* meNextHomeCandidate(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  avatar::avatarInst_s* current = strategy->_now.target;
  ds::dsList2_s* candidates = goHome.homeList;
  if (current != nullptr && candidates != nullptr) {
    for (uint8_t* block = candidates->base; block < static_cast<uint8_t*>(candidates->top); block += candidates->blockSize) {
      if (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block) != current) {
        continue;
      }
      ds::dsList2RemoveBlockQuick(candidates, block);
      ds::dsList2_s* left = goHome.homeList;
      if (left->top != left->base) {
        if (goHome.visitedHomeList == nullptr) {
          auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
          ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 1, 0);
          goHome.visitedHomeList = list;
        }
        ds::dsList2InsertAndSetBlock(goHome.visitedHomeList, &strategy->_now.target);
      }
      break;
    }
  }
  candidates = goHome.homeList;
  avatar::avatarInst_s* next = candidates != nullptr ? meFindClosestAvailableInList(candidates, actor) : nullptr;
  strategy->_now.target = next;
  return next;
}

}  // namespace

// entityStrategyPinataAnimalIdGoHomeMessage(strategy, msg): an avatar going away (160, 316, 317) is handled; a request
// for the animal's home (536) is answered.
void entityStrategyPinataAnimalIdGoHomeMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  auto* avatarMsg = reinterpret_cast<entityMsgAvatar_s*>(msg);
  if (IsAvatarGoingAway(msg->id)) {
    meEntityStrategyPinataAnimalIdGoHomeYoinkAvatar(strategy, avatarMsg->avatar);
  } else if (msg->id == kMsgQueryTarget) {
    avatarMsg->avatar = strategy->_now.target;
  }
}
DETIP_NATIVE(sub_8245FA00, entityStrategyPinataAnimalIdGoHomeMessage);

// entityStrategyPinataAnimalIdGoHomeExitInterrupted(strategy): Seedos (387) drops his body's home ignore bits (0xC108 of
// its hit resolver's ignore mask); the home visit failed and let go (sub state 48).
void entityStrategyPinataAnimalIdGoHomeExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->_pinata.tag == kTagSeedos) {
    pinataactor::pinataactorBodyInst_s* body = PinataBody(ActorBody(actor));
    body->hit.ignoreMask &= kSeedosHomeIgnoreBits;
  }
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  strategy->subState = kSubStateExit;
}
DETIP_NATIVE(sub_8245FA50, entityStrategyPinataAnimalIdGoHomeExitInterrupted);

// meHandleCommonInterrupts(strategy) (name proposed; GoGym's and Evolve's ticks call it): each of the first group's
// interrupts 0, 1, 3, 4, 6, 8, 9 and 11 is handled in turn. The last one handled that names a strategy (0: 1221,
// 6: 1083, 4: 1182, 8: 1211, 11: 1219, which wins outright) is tried, or the animal picks something else when it cannot
// be done; interrupts 1, 3 and 9 only make it pick again. 1 when any was handled, else 0.
int32_t meHandleCommonInterrupts(entityStrategyPinataAnimalInst_s* strategy) {
  int32_t next = kStrategyNone;
  bool chooseAgain = false;
  if (HandleSingle(strategy, kGroupFirst | 0x1)) {
    next = 1221;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x8)) {
    chooseAgain = true;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x40)) {
    next = 1083;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x10)) {
    next = 1182;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x2)) {
    chooseAgain = true;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x100)) {
    next = 1211;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x200)) {
    chooseAgain = true;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x800)) {
    next = 1219;
  } else if (next == kStrategyNone) {
    if (!chooseAgain) {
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
DETIP_NATIVE(sub_8245EBE8, meHandleCommonInterrupts);

// entityStrategyPinataAnimalIdGoHomeCanDo(strategy): 1 for an animal that is not a garden family helper, whose body's
// +1139 is set, unless player stat 9032 is set without 9064; a baby waiting on its parent needs the parent at home, and
// without an offered home there must be one meeting its requirements.
float entityStrategyPinataAnimalIdGoHomeCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) != 0 || BodyFlagAt(ActorBody(actor), kBodyFirstVisit) == 0) {
    return 0.0f;
  }
  if (QueryPlayerStat(kStatGoHomeBlocked) != 0 && QueryPlayerStat(kStatGoHomeAllowed) == 0) {
    return 0.0f;
  }
  if (actor->_pinata.isMature == 0 && strategy->_parent.currentParent != nullptr && entityStrategyPinataAnimalParentIsAtHome(strategy) == 0) {
    return 0.0f;
  }
  if (strategy->_selectorTryToDoTargets.avatar == nullptr && entityStrategyPinataAnimalHomeFindAnyHomeMeetingRequirements(actor) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8245ED48, entityStrategyPinataAnimalIdGoHomeCanDo);

// entityStrategyPinataAnimalIdGoHomeIntendToDo(strategy): 1 when the animal has a home to go to: the offered one (its
// body then flagged +1191) or the one kept (not while its body's +1190 is set) when its home requirement accepts it,
// else the closest available one of the homes meeting its requirements (their list kept as the next home list).
float entityStrategyPinataAnimalIdGoHomeIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* home = strategy->_selectorTryToDoTargets.avatar;
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  bool offered = false;
  if (home == nullptr) {
    home = goHome.anyHome;
    if (BodyFlagAt(body, kBodyKeepsAway) != 0) {
      return 0.0f;
    }
  } else {
    offered = true;
  }
  if (home != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
    const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
    if (unit == nullptr || unit->requirements[kRequirementHome] == nullptr || requirements::requirementsMet(juice->garden, unit->requirements[kRequirementHome], home, 0, actor, nullptr) == 0) {
      return 0.0f;
    }
    strategy->_next.target = home;
    goHome.homeList = nullptr;
  } else {
    auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
    goHome.nextHomeList = list;
    support::supportPinataAnimalGetHomeListMeetingRequirements(actor, list);
    ds::dsList2_s* homes = goHome.nextHomeList;
    if (homes->top == homes->base) {
      FreeList(homes);
      goHome.nextHomeList = nullptr;
      return 0.0f;
    }
    avatar::avatarInst_s* closest = meFindClosestAvailableInList(homes, actor);
    strategy->_next.target = closest;
    if (closest == nullptr) {
      FreeList(goHome.nextHomeList);
      goHome.nextHomeList = nullptr;
      return 0.0f;
    }
  }
  if (offered) {
    BodyFlagAt(body, kBodyOfferedHome) = 1;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8245EE60, entityStrategyPinataAnimalIdGoHomeIntendToDo);

// entityStrategyPinataAnimalIdGoHomeInit(strategy): the next home list becomes the candidates, the approach timer is
// set from the GoHome parameters, reluctant surfaces crossed only by tag 383, Seedos's controller told he goes home for
// tag 387, and the strategy starts (sub state 91).
void entityStrategyPinataAnimalIdGoHomeInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityMindPinataAnimalInst_s* mind = AnimalMind(strategy);
  const auto* params = reinterpret_cast<const GoHomeParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGoHome));
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  ds::dsList2_s* list = goHome.nextHomeList;
  avatar::avatarInst_s* actor = Actor(strategy);
  goHome.nextHomeList = nullptr;
  goHome.homeList = list;
  goHome.searchTimer = params->approachTime;
  goHome.checkOldIdx = 0;
  if (actor->_pinata.tag == kTagShopper) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1);
  } else if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
  if (actor->_pinata.tag == kTagSeedos) {
    auto* seedos = reinterpret_cast<scenecontrol::entitySceneControlPinataSeedosInst_s*>(garden::gardenMainGetSeedosController(Juice(actor)->garden));
    seedos->runtime.isGoingHome = 1;
  }
  strategy->_scout.mode = 0;
  SetSubState(strategy, kSubStateMoveToEntrance);
}
DETIP_NATIVE(sub_8245EFC0, entityStrategyPinataAnimalIdGoHomeInit);

// entityStrategyPinataAnimalIdGoHomeRelease(strategy): the body's offered home flag (+1191) cleared, reluctant
// surfaces avoided again, the home, sub state and the three home lists dropped, and the animal available for
// interaction again.
void entityStrategyPinataAnimalIdGoHomeRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInst_s* mind = AnimalMind(actor);
  BodyFlagAt(ActorBody(actor), kBodyOfferedHome) = 0;
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  ds::dsList2_s* candidates = goHome.homeList;
  strategy->_now.target = nullptr;
  strategy->subState = 0;
  if (candidates != nullptr) {
    FreeList(candidates);
    goHome.homeList = nullptr;
  }
  for (Ptr<ds::dsList2_s>* field : {&goHome.nextHomeList, &goHome.visitedHomeList}) {
    ds::dsList2_s* list = *field;
    if (list != nullptr) {
      FreeList(list);
      *field = nullptr;
    }
  }
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
}
DETIP_NATIVE(sub_8245F060, entityStrategyPinataAnimalIdGoHomeRelease);

// entityStrategyPinataAnimalIdGoHome_meIsAvailable(strategy, home): whether the home takes the animal: it is asked
// (289) with the number of babies following the animal plus one, and answers at +12.
int32_t entityStrategyPinataAnimalIdGoHome_meIsAvailable(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home) {
  avatar::avatarInst_s* actor = Actor(strategy);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  pinataactor::pinataactorCountFollowingBabies_s count{1, 0, juice};
  ds::dsListIterateAll(juice->juiceRelations.units, pinatajuice::meCountFollowingBabies, &count);
  MsgHomeAvailable_s msg;
  obj::objMsgInit(&msg.header, kMsgHomeAvailable);
  msg.actor = actor;
  msg.answer = 0;
  msg.count = count.count + 1;
  SendToAvatar(home, &msg.header);
  return msg.answer != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8245FAB8, entityStrategyPinataAnimalIdGoHome_meIsAvailable);

// entityStrategyPinataAnimalIdGoHome_meInitApproach(strategy, home): the move to the home's entrance (Seedos, tag 387,
// at the run speed of his hits and taps, else 1); then sub state 58 for an animal that waits at the entrance, else 3. 1
// when the move started. Retail quirk: with no hit or tap yet the speed is read one before the run speeds, the last
// spade avoid chance.
int32_t entityStrategyPinataAnimalIdGoHome_meInitApproach(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* home) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float speed = 1.0f;  // 0x8215C734
  if (actor->_pinata.tag == kTagSeedos) {
    const auto* seedos = reinterpret_cast<const scenecontrol::entitySceneControlPinataSeedosInst_s*>(garden::gardenMainGetSeedosController(Juice(actor)->garden));
    int32_t stage = seedos->runtime.timesHit + seedos->runtime.timesTapped - 1;
    stage = std::min(4, stage);
    speed = stage < 0 ? seedos->avoidSpadeChances[scenecontrol::kSeedosPerHit - 1] : seedos->runSpeeds[stage];
  }
  if (entityStrategyPinataAnimalHomeMoveToEntrance(strategy, home, 0, 0, speed) == 0) {
    return 0;
  }
  SetSubState(strategy, strategy->_home.isFlyApproachingEntryTarget != 0 ? kSubStateWaitToEnter : kSubStateReachedEntrance);
  return 1;
}
DETIP_NATIVE(sub_8245FB48, entityStrategyPinataAnimalIdGoHome_meInitApproach);

// entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, flagBody, forgetHome): the home visit fails; the special
// characters go on in their own way (tag 385, 387, 402); any other animal (its body flagged +1124 and the kept home
// forgotten when asked) picks something else.
void entityStrategyPinataAnimalIdGoHome_meDoSomething(entityStrategyPinataAnimalInst_s* strategy, int32_t flagBody, int32_t forgetHome) {
  actor::actorBodyInst_s* body = Body(strategy);
  avatar::avatarInst_s* avatar = body->actor;
  const int32_t tag = avatar->_pinata.tag;
  entityStrategyPinataAnimalHomeFailX(strategy);
  entityStrategyPinataAnimalHomeStrategyChanged(strategy);
  switch (tag) {
    case kTagStork:
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    case kTagSeedos:
      meOnFailedToApproachHomeAfterScout(strategy);
      return;
    case kTagDastardos:
      scenecontrol::entitySceneControlPinataDastardosDoSomething(garden::gardenMainGetDastardosWorkspace(app::appSceneGetGarden(avatar->scene)));
      return;
    default:
      if (flagBody != 0) {
        BodyFlagAt(body, kBodyVisitFailed) = 1;
      }
      if (forgetHome != 0) {
        strategy->_goHome.anyHome = nullptr;
      }
      DoSomething(strategy);
      return;
  }
}
DETIP_NATIVE(sub_82460758, entityStrategyPinataAnimalIdGoHome_meDoSomething);

// entityStrategyPinataAnimalIdGoHome_meSetSubState(strategy, subState): leaving the scouting (127) lets the animal
// cross reluctant surfaces again. 40 turns to the home and is disappointed; 47 makes the animal unavailable for
// interaction and goes in (the Home strategy's enter); 91 starts the approach; 105 waits a minute and is disappointed;
// 127 scouts to a safe place in front of the home, or (not on a first visit) fails the visit at once. A scout that
// cannot start gives up (40).
void entityStrategyPinataAnimalIdGoHome_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  for (;;) {
    actor::actorMindInst_s* mind = Mind(strategy);
    avatar::avatarInst_s* mindActor = mind->actor;
    if (strategy->subState == static_cast<int32_t>(kSubStateScout)) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(strategy), 1);
    }
    strategy->subState = static_cast<int32_t>(subState);
    switch (subState) {
      case kSubStateGiveUp: {
        actor::actorMindGoalListClear(mind);
        avatar::avatarInst_s* home = strategy->_now.target;
        if (home != nullptr) {
          ml::mlVec pos;
          avatar::avatarPosGet(home, &pos);
          support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
        }
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      }
      case kSubStateEnter:
        support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(mindActor, 1);
        entityStrategyPinataAnimalHomeEnterInit(strategy, kHomeEnterHome, 0);
        return;
      case kSubStateMoveToEntrance:
        entityStrategyPinataAnimalIdGoHome_meInitApproach(strategy, strategy->_now.target);
        return;
      case kSubStateHomeClosed:
        AddLandAnywhere(mind, 3, kHomeClosedWait, 0, 1);
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      case kSubStateScout: {
        if (BodyFlagAt(ActorBody(mindActor), kBodyFirstVisit) == 0) {
          entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 0, 0);
          return;
        }
        const float reach = BodyReach(Body(strategy)) * 2.0f;
        ml::mlVec pos;
        if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, 0, strategy->_now.target, 1, 0, 0.0f, reach) != 0) {
          SetUpScout(strategy, &pos, AggressionScoutRange(strategy));
          if (entityStrategyPinataAnimalScout_meSetMode(strategy, 1) != 0) {
            return;
          }
        }
        subState = kSubStateGiveUp;
        continue;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8245FC10, entityStrategyPinataAnimalIdGoHome_meSetSubState);

// entityStrategyPinataAnimalIdGoHomeTick(strategy): the approach timer runs down (to 0). On the way (3, 40, 58, 78, 84,
// 105, 127) the strategy's own interrupts come first (any handled ends the tick), then the moving ones one at a time;
// elsewhere the other mask is handled. Then: 3 checks one visited home, looks at the home and moves there: once there
// (or close enough to the approach point) an available home is entered (47), an unavailable one given up (40); with an
// interrupt a first visit approaches again, any other fails; a scout given up fails, else it scouts (127). 40 waits for
// its goals and, while the approach timer runs, tries the next closest home, else gives up on the ground or fails. 58
// enters an available home once its goals ran out. 127 scouts and approaches once there. 56 is in the home, or waits
// for the ground (85) without one. 91 and 105 fail; the others run the Home strategy's enter or leave tick.
void entityStrategyPinataAnimalIdGoHomeTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalGoHome_s& goHome = strategy->_goHome;
  int32_t interrupted = 0;
  if (std::bit_cast<uint32_t>(goHome.searchTimer) != 0) {
    goHome.searchTimer = RunDown(goHome.searchTimer, actor->_timer.secs);
  }
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance:
    case kSubStateGiveUp:
    case kSubStateWaitToEnter:
    case kSubStateApproachA:
    case kSubStateApproachB:
    case kSubStateHomeClosed:
    case kSubStateScout:
      if (entityStrategyPinataAnimalIdGoHome_meHandleInterrupts(strategy) != 0) {
        return;
      }
      interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptsMoving);
      break;
    default:
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsElsewhere);
      break;
  }
  const auto isAvailable = [strategy]() {
    return entityStrategyPinataAnimalIdGoHome_meIsAvailable(strategy, strategy->_now.target) != 0;
  };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateReachedEntrance: {
      if (goHome.visitedHomeList != nullptr) {
        meCheckVisitedHomes(strategy);
      }
      if (strategy->_now.target == nullptr) {
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      if (!isAvailable()) {
        entityStrategyPinataAnimalMoveAbort(strategy);
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_now.target);
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        SetSubState(strategy, isAvailable() ? kSubStateEnter : kSubStateGiveUp);
        return;
      }
      if (interrupted != 0) {
        if (BodyFlagAt(ActorBody(actor), kBodyFirstVisit) == 0) {
          entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 0, 0);
          return;
        }
        entityStrategyPinataAnimalHomeFailX(strategy);
        entityStrategyPinataAnimalHomeStrategyChanged(strategy);
        entityStrategyPinataAnimalIdGoHome_meInitApproach(strategy, strategy->_now.target);
        return;
      }
      avatar::avatarInst_s* mindActor = Mind(strategy)->actor;
      const float reach = BodyReach(ActorBody(mindActor));
      const float distance = avatar::avatarPosGetDistanceToPoint(mindActor, &goHome.lastDestinationBODGE);
      if (!(distance > reach) && isAvailable()) {
        SetSubState(strategy, kSubStateEnter);
        return;
      }
      if (strategy->_scout.mode == kScoutModeGivenUp) {
        meOnFailedToApproachHomeAfterScout(strategy);
        return;
      }
      SetSubState(strategy, kSubStateScout);
      return;
    }
    case kSubStateGiveUp:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (!(goHome.searchTimer > 0.0f)) {
        entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 1, 1);
        return;
      }
      if (meNextHomeCandidate(strategy, actor) != nullptr) {
        SetSubState(strategy, kSubStateMoveToEntrance);
        return;
      }
      if (BodyFlagAt(ActorBody(actor), kBodyOnGround) != 0) {
        SetSubState(strategy, kSubStateHomeClosed);
        return;
      }
      entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 1, 1);
      return;
    case kSubStateWaitToEnter: {
      avatar::avatarInst_s* home = strategy->_now.target;
      if (home == nullptr) {
        strategy->subState = kSubStateGiveUp;
        return;
      }
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlagAt(ActorBody(actor), kBodyCanEnterHome) == 0 || entityStrategyPinataAnimalIdGoHome_meIsAvailable(strategy, home) == 0) {
        strategy->subState = kSubStateGiveUp;
        return;
      }
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
      entityStrategyPinataAnimalHomeEnterInit(strategy, kHomeEnterHome, 0);
      return;
    }
    case kSubStateScout: {
      uint32_t result = 0;
      if (entityStrategyPinataAnimalScoutTick(strategy, &result) == 0) {
        return;
      }
      SetSubState(strategy, strategy->_now.target != nullptr && result != 0 ? kSubStateMoveToEntrance : kSubStateGiveUp);
      return;
    }
    case kSubStateHomeClosed:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 1, 1);
      }
      return;
    case kSubStateInside:
      if (strategy->_now.target == nullptr) {
        strategy->subState = kSubStateWaitForGround;
        return;
      }
      if (BodyFlagAt(ActorBody(actor), kBodyInHome) != 0) {
        meGotIntoHome(strategy);
        return;
      }
      [[fallthrough]];
    case kSubStateWaitForGround:
      if (BodyFlagAt(Body(strategy), kBodyOnGround) == 0) {
        SetSubState(strategy, kSubStateGiveUp);
        return;
      }
      strategy->subState = kSubStateGiveUp;
      return;
    case kSubStateMoveToEntrance:
      entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 1, 1);
      return;
    default:
      entityStrategyPinataAnimalHomeEnterOrLeaveTickX(strategy);
      return;
  }
}
DETIP_NATIVE(sub_8245F120, entityStrategyPinataAnimalIdGoHomeTick);

// entityStrategyPinataAnimalIdGoHome_meHandleInterrupts(strategy) (name proposed): the GoHome interrupts, each handled
// in turn; the last handled that names a strategy wins. A hungry animal (tag class 2) that is a special character (385,
// 390 to 393, 402) handles its own mask and nothing else; Seedos (387) asked to stop (interrupt 8) handles that mask
// too and tries 1203. The stork (385) is never interrupted. Otherwise the visit ends (sub state 48) and, with a strategy
// named, GoHome is blocked for two seconds while that one is tried (a failed 1219 stops talking to the player); without
// one (or when it fails) the animal picks again only when an interrupt asked for that. 1 when the animal was
// interrupted, else 0.
int32_t entityStrategyPinataAnimalIdGoHome_meHandleInterrupts(entityStrategyPinataAnimalInst_s* strategy) {
  int32_t next = kStrategyNone;
  bool chooseAgain = false;
  if (HandleSingle(strategy, kGroupSecond | 0x80)) {
    next = 1178;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x100)) {
    next = 1184;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x1)) {
    next = 1221;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x2)) {
    chooseAgain = true;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->_pinata.tagClass == kTagClassHungry) {
    const int32_t tag = actor->_pinata.tag;
    if (tag == kTagStork || (tag >= kTagRuffianFirst && tag <= kTagRuffianLast) || tag == kTagDastardos) {
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsSpecial);
      return 0;
    }
    if (tag == kTagSeedos && HandleSingle(strategy, kGroupFirst | 0x8)) {
      entityStrategyPinataAnimalInterruptHandleMask(strategy, &kInterruptsSpecial);
      if (TryToDo(strategy, 1203) != 0) {
        return 1;
      }
    }
  } else if (HandleSingle(strategy, kGroupFirst | 0x8)) {
    chooseAgain = true;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x10)) {
    next = 1182;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x40)) {
    next = 1083;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x100)) {
    next = 1211;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x200)) {
    chooseAgain = true;
  }
  if (HandleSingle(strategy, kGroupFirst | 0x800)) {
    next = 1219;
  }
  if (HandleSingle(strategy, 0x10800000)) {
    next = 1215;
  }
  if (HandleSingle(strategy, 0x12000000) && Actor(strategy)->_pinata.tag != kTagSeedos) {
    next = 1139;
  }
  if (HandleSingle(strategy, 0x14000000)) {
    next = 1060;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x1)) {
    next = 1132;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x2)) {
    next = 1057;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x10)) {
    next = 1131;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x4)) {
    next = 1094;
  }
  if (HandleSingle(strategy, kGroupSecond | 0x20)) {
    next = 1148;
  }
  if (Actor(strategy)->_pinata.tag == kTagStork) {
    return 0;
  }
  if (next == kStrategyNone) {
    if (!chooseAgain) {
      return 0;
    }
    entityStrategyPinataAnimalIdGoHomeExitInterrupted(strategy);
    entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 0, 0);
    return 1;
  }
  entityStrategyPinataAnimalIdGoHomeExitInterrupted(strategy);
  BlockForTime(strategy, kStrategyIdGoHome, 2.0f);
  if (TryToDo(strategy, next) == 0) {
    if (next == 1219) {
      support::supportPinataMsg_Send_TalkToPlayerStop(Actor(strategy), nullptr);
    }
    entityStrategyPinataAnimalIdGoHome_meDoSomething(strategy, 0, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_824603B8, entityStrategyPinataAnimalIdGoHome_meHandleInterrupts);

}  // namespace detip::native::entity
