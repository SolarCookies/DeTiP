// entity_strategy_pinata_animal_id_growup, native: the GrowUp strategy: a baby animal grows up.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"

namespace detip::native::entity {

using namespace id05;

namespace {

// The GrowUp strategy's mode (its own field, not the shared sub state).
constexpr int32_t kModeWalk = 0;    // to the place it cocoons
constexpr int32_t kModeCocoon = 1;  // in the cocoon until the body's cocooned flag clears
constexpr int32_t kModeWrap = 2;    // the cocoon transition plays
constexpr int32_t kModeHatch = 3;

// The body's flags.
constexpr uint32_t kBodyGrowing = 1093;
constexpr uint32_t kBodyCocooned = 1117;
constexpr uint32_t kBodyDisturbed = 1118;  // hit or fought while growing up

constexpr uint32_t kMsgHatched = 505;
constexpr uint32_t kMsgFightOff = 633;
constexpr uint32_t kHappyEventHatched = 30;
constexpr uint32_t kHappyEventHit = 31;
constexpr uint32_t kHappyEventValue = 32000;

constexpr uint32_t kCharacter = 383;  // the game event character who announces a hatch
constexpr uint32_t kLineHatched = 37;
constexpr uint32_t kLineFirstHatch = 72;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// objMsg_e 505: the animal hatched ({0}).
struct MsgHatched {
  obj::objMsg_s header;
  uint32_t value;  // +0x04
};

// objMsg_e 633: the fight against the sender is off.
struct MsgFightOff {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> sender;  // +0x04
};

// objMsg_e 467: a fight; +8 the animal it is aimed at.
struct MsgFight {
  obj::objMsg_s header;
  uint32_t unknown_04;
  Ptr<avatar::avatarInst_s> target;  // +0x08
};

// objMsg_e 624: answered at +4.
struct MsgAnswer {
  obj::objMsg_s header;
  uint32_t answer;  // +0x04
};

// The trapped test's reference count (the mind's +448), which the cocoon lowers: raised back while it is not positive.
void RaiseTrappedCount(avatar::avatarInst_s* actor) {
  int32_t& count = AnimalMind(actor)->_trapped.enabledRefCount;
  if (count <= 0) {
    ++count;
  }
}

// The hatch: no longer growing, the mind's trapped count raised back while not positive, grown up (age 1), the first
// hatch of its tag recorded, the hatched message (505) sent to itself, a happy meter event, something else to do and
// the hatch announced.
void Hatch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  FlagAt(actor, kBodyGrowing) = 0;
  RaiseTrappedCount(actor);
  support::supportPinataMsg_Send_SetAge(actor, 1.0f);
  entityStrategyPinataAnimalIdGrowUp_meRecordFirstHatch(actor->_pinata.tag);
  MsgHatched msg;
  obj::objMsgInit(&msg.header, kMsgHatched);
  msg.value = 0;
  actor::SendMsg(actor, &msg.header);
  entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, kHappyEventHatched, kHappyEventValue);
  DoSomething(strategy);
  entityStrategyPinataAnimalIdGrowUp_meSendHatchedAlert(actor);
}

}  // namespace

// entityStrategyPinataAnimalIdGrowUpInit(strategy): the growing starts (mode 0).
void entityStrategyPinataAnimalIdGrowUpInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdGrowUp_meSetMode(strategy, kModeWalk);
}
DETIP_NATIVE(sub_82465D50, entityStrategyPinataAnimalIdGrowUpInit);

// entityStrategyPinataAnimalIdGrowUpRelease(strategy): the body's growing flag cleared; the mind's trapped count raised
// while it is not positive.
void entityStrategyPinataAnimalIdGrowUpRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  FlagAt(actor, kBodyGrowing) = 0;
  RaiseTrappedCount(actor);
}
DETIP_NATIVE(sub_82465D58, entityStrategyPinataAnimalIdGrowUpRelease);

// entityStrategyPinataAnimalIdGrowUpCanDo(strategy): 1 for a tag class 0 animal, except tag 65 while player stat 9217
// is set.
float entityStrategyPinataAnimalIdGrowUpCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float result = 0.0f;
  if (actor->_pinata.tagClass == 0) {
    result = 1.0f;
    if (actor->_pinata.tag == 65 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9217, player::playerInstGetCurrentPlayer()) != 0) {
      result = 0.0f;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82465CA0, entityStrategyPinataAnimalIdGrowUpCanDo);

// entityStrategyPinataAnimalIdGrowUp_meSetMode(strategy, mode): the walk to where it cocoons, the cocoon (the mind's
// trapped count lowered), the cocoon transition, or the hatch. Modes past 3 only record the mode.
void entityStrategyPinataAnimalIdGrowUp_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->_growUp.mode = static_cast<int32_t>(mode);
  switch (static_cast<int32_t>(mode)) {
    case kModeWalk: {
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.moveMask = 3;
      context.urgency = 1.0f;
      context.allowClipping = 1;
      context.moveCloseWhenFail = 1;
      meMoveToPosition(&context, &pos);
      return;
    }
    case kModeCocoon:
      AnimalMind(actor)->_trapped.enabledRefCount -= 1;
      return;
    case kModeWrap:
      AddTransitionGoal(mind, kTransitionCocoon);
      return;
    case kModeHatch:
      Hatch(strategy, actor, EntityPinataBodyOf(ActorBody(actor)));
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82466268, entityStrategyPinataAnimalIdGrowUp_meSetMode);

// entityStrategyPinataAnimalIdGrowUpTick(strategy): the walk ends in the cocoon transition; once it is over and the
// body cocooned, the animal waits in the cocoon; once the body's cocoon flag clears and the goals are done it hatches.
void entityStrategyPinataAnimalIdGrowUpTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t mode = static_cast<uint32_t>(strategy->_growUp.mode);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (mode < static_cast<uint32_t>(kModeCocoon)) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
      strategy->_growUp.mode = kModeWrap;
      AddTransitionGoal(Mind(strategy), kTransitionCocoon);
    }
    return;
  }
  if (mode == static_cast<uint32_t>(kModeCocoon)) {
    if (FlagAt(actor, kBodyCocooned) != 0 || !GoalListEmpty(mind)) {
      return;
    }
    strategy->_growUp.mode = kModeHatch;
    Hatch(strategy, actor, EntityPinataBodyOf(ActorBody(actor)));
    return;
  }
  if (mode >= static_cast<uint32_t>(kModeHatch)) {
    return;
  }
  if (FlagAt(actor, kBodyCocooned) == 0 || !GoalListEmpty(mind)) {
    return;
  }
  strategy->_growUp.mode = kModeCocoon;
  AnimalMind(actor)->_trapped.enabledRefCount -= 1;
}
DETIP_NATIVE(sub_82465D88, entityStrategyPinataAnimalIdGrowUpTick);

// entityStrategyPinataAnimalIdGrowUp_meRecordFirstHatch(tag): the first hatch of a tag 29 or tag 32 animal: unless the
// current player's stat 9342 (29) or 9341 (32) is set, it is set and the character announces it (line 72).
void entityStrategyPinataAnimalIdGrowUp_meRecordFirstHatch(int32_t tag) {
  uint32_t stat;
  if (tag == 29) {
    stat = 9342;
  } else if (tag == 32) {
    stat = 9341;
  } else {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
    return;
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  game::gameEventSendCharacterFromTable(kCharacter, kLineFirstHatch, nullptr, nullptr, nullptr, 1);
}
DETIP_NATIVE(sub_82466420, entityStrategyPinataAnimalIdGrowUp_meRecordFirstHatch);

// entityStrategyPinataAnimalIdGrowUp_meSendHatchedAlert(actor): the character announces the hatch (line 37) with the
// animal's tag name as its text argument, locally and over the network.
void entityStrategyPinataAnimalIdGrowUp_meSendHatchedAlert(avatar::avatarInst_s* actor) {
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTagNameArg(args, actor->_pinata.tag);
  game::gameEventSendCharacterFromTableEx(kCharacter, kLineHatched, kNone, actor, 0, nullptr, 0, 0, args, 0, 0, 0, 1, kNone, 0, kNone);
  game_event::gameEventNetSyncSendCharacterEvent(kNone, kCharacter, kLineHatched, actor, nullptr, nullptr);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_82466508, entityStrategyPinataAnimalIdGrowUp_meSendHatchedAlert);

// entityStrategyPinataAnimalIdGrowUpMessage(strategy, msg): while growing up, a hit (455, 456) is a happy meter event
// (31); a fight against it (467, aimed at this animal) tells its opponent the fight is off (633); either marks the
// body disturbed. Message 624 is answered with 0.
void entityStrategyPinataAnimalIdGrowUpMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityBodyPinataInst_s* body = EntityPinataBodyOf(ActorBody(actor));
  switch (msg->id) {
    case 455:
    case 456:
      entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, kHappyEventHit, kHappyEventValue);
      FlagAt(actor, kBodyDisturbed) = 1;
      return;
    case 467: {
      if (reinterpret_cast<MsgFight*>(msg)->target != actor) {
        return;
      }
      avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
      MsgFightOff off;
      obj::objMsgInit(&off.header, kMsgFightOff);
      off.sender = actor;
      actor::SendMsg(opponent, &off.header);
      FlagAt(actor, kBodyDisturbed) = 1;
      return;
    }
    case 624:
      reinterpret_cast<MsgAnswer*>(msg)->answer = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82465F00, entityStrategyPinataAnimalIdGrowUpMessage);

}  // namespace detip::native::entity
