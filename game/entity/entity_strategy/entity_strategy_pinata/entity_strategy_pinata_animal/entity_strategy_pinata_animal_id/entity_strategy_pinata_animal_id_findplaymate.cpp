// entity_strategy_pinata_animal_id_findplaymate, native: the FindPlayMate strategy: an animal looks for another to
// play with (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_findplaymate.cpp).

#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "lib/crt/crt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdFindPlayMate = 1097;
constexpr int32_t kStrategyIdRomance = 1131;
constexpr int32_t kStrategyIdPlayWaitForLeader = 1178;

constexpr uint32_t kMaturityBaby = 2;
constexpr uint32_t kRelationParent = 1;  // parent and child
constexpr uint32_t kRelationFriend = 3;
constexpr uint32_t kRelationNone = 4;

// The sub states.
constexpr uint32_t kSubStateWalk = 3;
constexpr uint32_t kSubStateSpecial = 8;   // the special on the play mate
constexpr uint32_t kSubStateCheer = 24;
constexpr uint32_t kSubStateLost = 40;     // the play mate went away
constexpr uint32_t kSubStatePick = 43;     // picking the game to play together
constexpr uint32_t kSubStateExit = 48;
constexpr uint32_t kSubStateGiveUp = 56;
constexpr uint32_t kSubStateFind = 134;
constexpr uint32_t kSubStateTurn = 140;
constexpr uint32_t kSubStatePlaying = 151;

constexpr uint32_t kMsgComeAndPlay = 585;  // +4 the asker
constexpr uint32_t kMsgPlayThis = 587;     // +4 the asker, +8 the strategy, answered at +12: nonzero to play it
constexpr uint32_t kPlayEventJoined = 1;   // what the play message tells the mate as the game starts
constexpr int32_t kPlayEventGiveUp = 2;
constexpr int32_t kPlayEventPick = 3;

constexpr float kPlayTimeout = 60.0f;  // 0x821611C0
constexpr float kTurnTime = 3.0f;      // 0x8212B3DC
constexpr float kBlockTime = 30.0f;    // 0x820E74F4: 30 to 60 seconds blocked after giving up

// The body flags a busy animal has one of (meIsValidCallback), and the one a free animal has.
constexpr uint32_t kBodyBusyFlags[] = {1058, 1096, 1051, 1092, 1071, 1070, 1045, 1171, 1048};
constexpr uint32_t kBodyFree = 1053;

// objMsg_e 585: come and play.
struct MsgComeAndPlay_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> asker;  // +0x04
};

// objMsg_e 587: play this strategy with me; the answer at +12.
struct MsgPlayThis_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> asker;  // +0x04
  int32_t strategyId;               // +0x08
  int32_t answer;                   // +0x0C
};

// The search's file statics (0x83A58F68): the seeker, its position, its tag and whether it is a baby, which the
// validity and sort callbacks read.
struct FindPlayMateSearch_s {
  avatar::avatarInst_s* actor;
  ml::mlVec pos;
  int32_t tag;
  uint32_t isBaby;
};

FindPlayMateSearch_s gSearch;

// The flags meFindClose tests the candidates with (the original's stack words {0x00200800, 4, 0}).
constexpr scene::scenePinataSearchFlags_s kSearchFlags = {0x00200800, 4, 0};

bool IsBaby(avatar::avatarInst_s* avatar) {
  return support::supportPinataObjGetMaturity(avatar) == kMaturityBaby;
}

// The kind of the relationship the seeker has with avatar (kRelationNone when there is none): the seeker's juice's
// relation units (+532), either avatar of a unit matching.
uint32_t RelationshipKind(avatar::avatarInst_s* seeker, avatar::avatarInst_s* avatar) {
  const ds::dsList_s* list = JuiceOf(seeker)->juiceRelations.units;
  for (const uint8_t* entry = list->base; entry < static_cast<const uint8_t*>(list->top); entry += list->blockSize) {
    const auto* unit = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(entry);
    if (unit->relative == avatar || unit->owner == avatar) {
      return unit->type;
    }
  }
  return kRelationNone;
}

// The target list's avatar at index.
avatar::avatarInst_s* TargetAt(const ds::dsList2_s* list, uint32_t index) {
  return *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<const uint8_t*>(list->base) + list->blockSize * index);
}

void SendComeAndPlay(avatar::avatarInst_s* mate, avatar::avatarInst_s* actor) {
  MsgComeAndPlay_s msg;
  obj::objMsgInit(&msg.header, kMsgComeAndPlay);
  msg.asker = actor;
  SendToAvatar(mate, &msg.header);
}

// meIsValidCallback(search, avatar): a play mate the seeker may pick: free (none of the body's busy flags +1058,
// +1096, +1051, +1092, +1071, +1070, +1045, +1171, +1048, but +1053 set), not taken (its strategy's controller) and not
// in a romance (1131); of the seeker's tag, or for a baby seeker any baby too.
int32_t meIsValidCallback([[maybe_unused]] void* search, avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return 0;
  }
  actor::actorBodyInst_s* body = ActorBody(avatar);
  const entityStrategyPinataAnimalInst_s* other = ActorStrategy(avatar);
  for (const uint32_t flag : kBodyBusyFlags) {
    if (BodyFlagAt(body, flag) != 0) {
      return 0;
    }
  }
  if (BodyFlagAt(body, kBodyFree) == 0 || other->_controller != nullptr || static_cast<int32_t>(other->_strategy.strategyId) == kStrategyIdRomance) {
    return 0;
  }
  if (gSearch.isBaby != 0 && IsBaby(avatar)) {
    return 1;
  }
  return avatar->_pinata.tag == gSearch.tag ? 1 : 0;
}
DETIP_NATIVE(sub_8245AE90, meIsValidCallback);

// meSortByDistance(a, b): -1 when a is closer to the seeker than b, 1 when farther, else 0.
int32_t meSortByDistance(avatar::avatarInst_s* a, avatar::avatarInst_s* b) {
  ml::mlVec pa;
  avatar::avatarPosGet(a, &pa);
  const ml::mlVec& c = gSearch.pos;
  const float toA = DistanceSq(pa, c);
  ml::mlVec pb;
  avatar::avatarPosGet(b, &pb);
  const float toB = DistanceSq(pb, c);
  if (toA < toB) {
    return -1;
  }
  return toA > toB ? 1 : 0;
}
DETIP_NATIVE(sub_8245AFB0, meSortByDistance);

// meSortBabyTargetCallback(a, b): babies first, of the seeker's own tag first among them; among the grown, friends of
// the seeker (kind 3) first; then by distance.
int32_t meSortBabyTargetCallback(const void* a, const void* b) {
  avatar::avatarInst_s* avatarA = *static_cast<const Ptr<avatar::avatarInst_s>*>(a);
  avatar::avatarInst_s* avatarB = *static_cast<const Ptr<avatar::avatarInst_s>*>(b);
  const bool babyA = IsBaby(avatarA);
  const bool babyB = IsBaby(avatarB);
  if (babyA) {
    if (!babyB) {
      return -1;
    }
    const int32_t tagA = avatarA->_pinata.tag;
    const int32_t tagB = avatarB->_pinata.tag;
    if (tagA != tagB) {
      if (tagA == gSearch.tag) {
        return -1;
      }
      if (tagB == gSearch.tag) {
        return 1;
      }
    }
    return meSortByDistance(avatarA, avatarB);
  }
  if (babyB) {
    return 1;
  }
  const bool friendA = RelationshipKind(gSearch.actor, avatarA) == kRelationFriend;
  const bool friendB = RelationshipKind(gSearch.actor, avatarB) == kRelationFriend;
  if (!friendA && friendB) {
    return 1;
  }
  if (friendA && !friendB) {
    return -1;
  }
  return meSortByDistance(avatarA, avatarB);
}
DETIP_NATIVE(sub_8245B088, meSortBabyTargetCallback);

// meSortAdultTargetCallback(a, b): the seeker's own babies (kind 1) first, then by distance.
int32_t meSortAdultTargetCallback(const void* a, const void* b) {
  avatar::avatarInst_s* avatarA = *static_cast<const Ptr<avatar::avatarInst_s>*>(a);
  avatar::avatarInst_s* avatarB = *static_cast<const Ptr<avatar::avatarInst_s>*>(b);
  const bool babyA = IsBaby(avatarA);
  const bool babyB = IsBaby(avatarB);
  const bool childA = babyA && RelationshipKind(gSearch.actor, avatarA) == kRelationParent;
  const bool childB = babyB && RelationshipKind(gSearch.actor, avatarB) == kRelationParent;
  if (childA && !childB) {
    return -1;
  }
  if (!childA && childB) {
    return 1;
  }
  return meSortByDistance(avatarA, avatarB);
}
DETIP_NATIVE(sub_8245B208, meSortAdultTargetCallback);

}  // namespace

// entityStrategyPinataAnimalIdFindPlayMateCanDo(strategy): 0 while the animal already looks for a play mate, else 1.
float entityStrategyPinataAnimalIdFindPlayMateCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyIdFindPlayMate ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_82459EE8, entityStrategyPinataAnimalIdFindPlayMateCanDo);

// entityStrategyPinataAnimalIdFindPlayMateIntendToDo(strategy): 1 when the list of play mates has someone, else 0.
float entityStrategyPinataAnimalIdFindPlayMateIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return entityStrategyPinataAnimalIdFindPlayMate_meBuildTargetList(strategy) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82459F10, entityStrategyPinataAnimalIdFindPlayMateIntendToDo);

// entityStrategyPinataAnimalIdFindPlayMateInit(strategy): no play mate yet; the search starts (sub state 134).
void entityStrategyPinataAnimalIdFindPlayMateInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.playmate = nullptr;
  strategy->_play.playmateWanted = nullptr;
  strategy->_play.isPlayLeader = 1;
  entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateFind);
}
DETIP_NATIVE(sub_82459F58, entityStrategyPinataAnimalIdFindPlayMateInit);

// entityStrategyPinataAnimalIdFindPlayMateRelease(strategy): the list destroyed and the strategy blocked for 30
// seconds.
void entityStrategyPinataAnimalIdFindPlayMateRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsList2Destruct(&strategy->_play.targetList);
  BlockForTime(strategy, kStrategyIdFindPlayMate, 30.0f);
}
DETIP_NATIVE(sub_82459F78, entityStrategyPinataAnimalIdFindPlayMateRelease);

// entityStrategyPinataAnimalIdFindPlayMateExitInterrupted(strategy): a quick stand goal (36) added, the play mate
// forgotten (sub state 48).
void entityStrategyPinataAnimalIdFindPlayMateExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actorMindGoalAdd(Mind(strategy), actor::actorMindGoalId_GetStandingQuick);
  strategy->_play.playmate = nullptr;
  strategy->subState = kSubStateExit;
}
DETIP_NATIVE(sub_8245A620, entityStrategyPinataAnimalIdFindPlayMateExitInterrupted);

// entityStrategyPinataAnimalIdFindPlayMateMessage(strategy, msg): an avatar going away (160, 316, 317) is let go; the
// play leader's play message (586) of event 2 moves on to sub state 56, of event 3 to 43.
void entityStrategyPinataAnimalIdFindPlayMateMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (IsAvatarGoingAway(msg->id)) {
    entityStrategyPinataAnimalIdFindPlayMate_meYoinkAvatar(strategy, reinterpret_cast<entityMsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (msg->id != kMsgPlay) {
    return;
  }
  const auto* play = reinterpret_cast<const entityMsgPlay_s*>(msg);
  avatar::avatarInst_s* leader = strategy->_play.playmate;
  if (leader == nullptr || play->sender != leader) {
    return;
  }
  if (play->event == kPlayEventGiveUp) {
    entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
  } else if (play->event == kPlayEventPick) {
    entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStatePick);
  }
}
DETIP_NATIVE(sub_8245A5A0, entityStrategyPinataAnimalIdFindPlayMateMessage);

// entityStrategyPinataAnimalIdFindPlayMate_meYoinkAvatar(strategy, avatar): an avatar going away comes off the target
// list (retail quirk: the next index goes up, not down, when it was at or after the removed one); the play mate
// going away is forgotten (40).
void entityStrategyPinataAnimalIdFindPlayMate_meYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  ds::dsList2_s* list = &strategy->_play.targetList;
  const uint32_t size = list->blockSize;
  uint32_t index = 0;
  bool found = false;
  for (uint8_t* block = list->base; block < static_cast<uint8_t*>(list->top); block += size, ++index) {
    if (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block) == avatar) {
      found = true;
      break;
    }
  }
  if (found) {
    uint8_t* removed = static_cast<uint8_t*>(list->base) + size * index;
    uint8_t* last = static_cast<uint8_t*>(list->top) - size;
    if (removed < last) {
      std::memmove(removed, removed + size, static_cast<size_t>(last - removed));
    }
    list->listSize = static_cast<uint16_t>(list->listSize - 1);
    list->top = static_cast<uint8_t*>(list->top) - size;
    const uint32_t next = static_cast<uint32_t>(strategy->_play.targetIndex);
    if (!(index > next)) {
      strategy->_play.targetIndex = static_cast<int32_t>(next + 1);
    }
  }
  if (avatar == strategy->_play.playmate) {
    strategy->_play.playmate = nullptr;
    entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateLost);
  }
}
DETIP_NATIVE(sub_8245ABB0, entityStrategyPinataAnimalIdFindPlayMate_meYoinkAvatar);

// entityStrategyPinataAnimalIdFindPlayMate_meBuildTargetList(strategy): the animals near the seeker it could play with
// (of its class's kind, valid by meIsValidCallback) in the target list, sorted by meSortBabyTargetCallback for a baby
// and meSortAdultTargetCallback otherwise. Nonzero when there is someone. The match is on class 0, the word the
// original stores just before testing it, so the tag match of its other branch never runs.
int32_t entityStrategyPinataAnimalIdFindPlayMate_meBuildTargetList(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  gSearch.actor = actor;
  gSearch.tag = actor->_pinata.tag;
  avatar::avatarPosGet(actor, &gSearch.pos);
  gSearch.isBaby = IsBaby(actor) ? 1u : 0u;
  ds::dsList2_s* list = &strategy->_play.targetList;
  if (list->top != list->base) {
    ds::dsList2Destruct(list);
  }
  app::appScene_s* scene = actor->scene;
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  const int32_t matchClass = 0;
  const uint32_t sameKind = support::supportPinataTagClassObjType(static_cast<uint32_t>(matchClass)) == 1 ? 1u : 0u;
  scene::meFindClose(scene, actor, nullptr, sameKind, scene::meMatchPinataClass, &matchClass, &kSearchFlags, 0, 0.0f, nullptr, 1, meIsValidCallback, actor, list);
  const int32_t any = list->base != list->top ? 1 : 0;
  if (any != 0) {
    gSearch.actor = actor;
    gSearch.tag = actor->_pinata.tag;
    avatar::avatarPosGet(actor, &gSearch.pos);
    if (list->top > list->base) {
      const crt::CompareFunc compare = gSearch.isBaby != 0 ? meSortBabyTargetCallback : meSortAdultTargetCallback;
      crt::qsort(list->base, list->listSize, list->blockSize, compare);
    }
  }
  gSearch.actor = nullptr;
  return any;
}
DETIP_NATIVE(sub_8245AC88, entityStrategyPinataAnimalIdFindPlayMate_meBuildTargetList);

// entityStrategyPinataAnimalIdFindPlayMateTick(strategy): outside 3, 56 and 134 an animal no longer playing gives up
// (56). 134 tries the targets in turn: the first it can path to (with the target off the A* graph meanwhile) that is
// still valid becomes the play mate (3); none left gives up (40). 3 walks to the mate, asking it to come and play while
// it is not waiting for a leader, and turns to it (140) on arriving. 140, 24 and 40 lead to 24 (cheer), to playing
// (151, the mate told) or 40, and to 56. 43 picks a play strategy and runs it when the mate agrees. 56 forgets the mate
// and blocks FindPlayMate for 30 to 60 seconds.
void entityStrategyPinataAnimalIdFindPlayMateTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const uint32_t subState = static_cast<uint32_t>(strategy->subState);
  if (subState != kSubStateWalk && subState != kSubStateGiveUp && subState != kSubStateFind && support::supportPinataAnimalIsStillPlaying(actor) == 0) {
    entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
    return;
  }
  entityStrategyPinataAnimalPlayCommon_s& play = strategy->_play;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateFind: {
      ds::dsList2_s* list = &play.targetList;
      bool found = false;
      result = 0;
      if (list->top == list->base || !(static_cast<uint32_t>(play.targetIndex) < list->listSize)) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateLost);
        return;
      }
      const uint32_t index = static_cast<uint32_t>(play.targetIndex);
      ml::mlVec to;
      avatar::avatarPosGet(TargetAt(list, index), &to);
      play.targetIndex = static_cast<int32_t>(index + 1);
      avatar::avatarInst_s* target = TargetAt(list, index);
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(target);
      const uint32_t affects = juice != nullptr ? juice->isAffectingAStar : 0u;
      pinataobj::pinataobjAffectAStar(target, 0);
      ml::mlVec from;
      avatar::avatarPosGet(actor, &from);
      ds::dsList_s* path = nullptr;  // the original keeps it in result's slot, which the walk overwrites
      if (support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &from, &to, 0) != 0 && meIsValidCallback(nullptr, TargetAt(list, index)) != 0) {
        found = true;
        play.isPlayLeader = 1;
        play.playmate = TargetAt(list, index);
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateWalk);
      }
      if (affects != 0) {
        pinataobj::pinataobjAffectAStar(TargetAt(list, index), 1);
      }
      if (!found && !(static_cast<uint32_t>(play.targetIndex) < list->listSize)) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateLost);
      }
      return;
    }
    case kSubStateWalk: {
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0) {
        if (result != 0 && meIsValidCallback(nullptr, play.playmate) != 0) {
          entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateTurn);
        } else {
          entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateLost);
        }
        return;
      }
      avatar::avatarInst_s* mate = play.playmate;
      if (mate == nullptr) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateLost);
        return;
      }
      if (static_cast<int32_t>(ActorStrategy(mate)->_strategy.strategyId) == kStrategyIdPlayWaitForLeader) {
        return;
      }
      SendComeAndPlay(mate, actor);
      return;
    }
    case kSubStateTurn:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateCheer);
      }
      return;
    case kSubStateCheer:
      if (GoalListEmpty(mind)) {
        const int32_t told = support::supportPinataMsg_Send_PlayMessage(play.playmate, kPlayEventJoined, actor);
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, told != 0 ? kSubStatePlaying : kSubStateLost);
      }
      return;
    case kSubStateLost:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
      }
      return;
    case kSubStatePick: {
      entityStrategyPinataSelector_s* selector = &play._selector;
      if (meBuildCanDoTable(strategy, Actor(strategy), selector, selector->runtime, &selector->totalWeight) == 0 || entityStrategyPinataSelectorSelect(selector, strategy, &play.selectedStrategyId) == 0) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      MsgPlayThis_s msg;
      obj::objMsgInit(&msg.header, kMsgPlayThis);
      msg.asker = actor;
      msg.strategyId = play.selectedStrategyId;
      msg.answer = 0;
      SendToAvatar(play.playmate, &msg.header);
      if (msg.answer == 0) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(play.selectedStrategyId));
      return;
    }
    case kSubStateGiveUp:
      play.playmate = nullptr;
      ds::dsList2Destruct(&play.targetList);
      BlockForTime(strategy, kStrategyIdFindPlayMate, actor::RandomUnit() * kBlockTime + kBlockTime);
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82459FC0, entityStrategyPinataAnimalIdFindPlayMateTick);

// entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, subState): every sub state gives the play 60
// seconds. 134 starts from the first target and stands; 3 asks the play mate to come and play and walks up to it,
// giving up (56) when no play strategy can be done; 140 turns to it; 8 aims the special at it and plays it; 24 cheers;
// 40 is disappointed.
void entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->idTimer = kPlayTimeout;
  strategy->subState = static_cast<int32_t>(subState);
  entityStrategyPinataAnimalPlayCommon_s& play = strategy->_play;
  switch (subState) {
    case kSubStateFind:
      play.targetIndex = 0;
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kSubStateWalk: {
      entityStrategyPinataSelector_s* selector = &play._selector;
      if (meBuildCanDoTable(strategy, actor, selector, selector->runtime, &selector->totalWeight) == 0) {
        entityStrategyPinataAnimalIdFindPlayMate_meSetSubState(strategy, kSubStateGiveUp);
        return;
      }
      SendComeAndPlay(play.playmate, actor);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.5f;
      entityStrategyPinataAnimalMoveToActorX(&context, play.playmate);
      return;
    }
    case kSubStateTurn:
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, play.playmate, kTurnTime);
      return;
    case kSubStateSpecial:
      PinataBody(ActorBody(actor))->targetAvatar = play.playmate;
      AddTransitionThenStand(mind, kTransitionSpecialOnTarget);
      return;
    case kSubStateCheer:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddWaitGoal(mind, 0.75f, 1.5f);  // 0x8212BF74, 0x820F5AA8
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kSubStateLost:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8245A698, entityStrategyPinataAnimalIdFindPlayMate_meSetSubState);

}  // namespace detip::native::entity
