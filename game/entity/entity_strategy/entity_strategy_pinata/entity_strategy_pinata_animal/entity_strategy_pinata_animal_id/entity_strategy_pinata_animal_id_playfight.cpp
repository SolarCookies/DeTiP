// entity_strategy_pinata_animal_id_playfight, native: the play strategy where two young animals play fight, and the
// play slots the linker placed here.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_misc.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr uint32_t kMaturityYoung = 2;
constexpr uint32_t kPlayJoined = 4;
constexpr float kPlaySeconds = 60.0f;  // 0x821611C0
constexpr float kTurnSeconds = 3.0f;   // 0x8212B3DC
constexpr float kHitChance = 0.5f;     // 0x820CC70C

// The sub states.
constexpr int32_t kStatePretendAttack = 8;
constexpr int32_t kStatePretendAttackHit = 9;
constexpr int32_t kStateCheer = 21;
constexpr int32_t kStateCheerAgain = 24;
constexpr int32_t kStatePretendDie = 35;
constexpr int32_t kStateAttackBack = 37;
constexpr int32_t kStateStart = 134;
constexpr int32_t kStateTaunt = 138;
constexpr int32_t kStateWait = 151;

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  entityStrategyPinataAnimalIdPlayFight_meSetSubState(strategy, static_cast<uint32_t>(state));
}

}  // namespace

// entityStrategyPinataAnimalIdPlayFightCanDo(strategy): 1 for a young animal with a leader, else 0.
float entityStrategyPinataAnimalIdPlayFightCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_play.playmate != nullptr && support::supportPinataObjGetMaturity(Actor(strategy)) == kMaturityYoung) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82483408, entityStrategyPinataAnimalIdPlayFightCanDo);

// entityStrategyPinataAnimalIdPlayCopycatIntendToDo(strategy): 1 when the leader is visible over the actor's A*
// surfaces, else 0.
float entityStrategyPinataAnimalIdPlayCopycatIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t visible = scene::sceneVisibilityAStarCheckFromAvatarToAvatar(actor, strategy->_play.playmate, 1, nullptr, avatar::avatarGetPathObjectSurfaces(actor));
  return visible != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82483460, entityStrategyPinataAnimalIdPlayCopycatIntendToDo);

// entityStrategyPinataAnimalIdPlayFightInit(strategy): the leader told the actor joined, then the start state.
void entityStrategyPinataAnimalIdPlayFightInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  SendPlayMessage(strategy->_play.playmate, actor, kPlayJoined, 0);
  SetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_824834C8, entityStrategyPinataAnimalIdPlayFightInit);

// entityStrategyPinataAnimalIdPlayFightMessage(strategy, msg): the leader's play events (586 from the leader, +8 the
// event): 4 starts the game (a leader taunts, a follower tells the leader it joined), 5 attacks (a leader pretends,
// a follower taunts), 6 attacks back, 7 a hit taken half the time (the message's +12 answered 1), 8 pretend to die,
// 11 cheer.
void entityStrategyPinataAnimalIdPlayFightMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  auto* play = reinterpret_cast<MsgPlay_s*>(msg);
  if (msg->id != kMsgPlay || static_cast<avatar::avatarInst_s*>(play->sender) != strategy->_play.playmate) {
    return;
  }
  const bool isLeader = strategy->_play.isPlayLeader != 0;
  switch (static_cast<int32_t>(play->event)) {
    case 4:
      if (!isLeader) {
        support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, 4, actor);
      } else if (strategy->subState != kStateTaunt) {
        SetSubState(strategy, kStateTaunt);
      }
      break;
    case 5:
      SetSubState(strategy, isLeader ? kStatePretendAttack : kStateTaunt);
      break;
    case 6:
      SetSubState(strategy, kStateAttackBack);
      break;
    case 7:
      if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kHitChance) != 0) {
        SetSubState(strategy, kStatePretendAttackHit);
        play->value = 1;
      }
      break;
    case 8:
      SetSubState(strategy, kStatePretendDie);
      break;
    case 11:
      SetSubState(strategy, kStateCheer);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82483900, entityStrategyPinataAnimalIdPlayFightMessage);

// entityStrategyPinataAnimalIdPlayFight_meSetSubState(strategy, state): the play timer back to 60 seconds and the sub
// state's goals: pretend attacks (8, 9, 37), a cheer (21, 24, standing first when the sub state before was 35, which
// the original compares against the GetStanding goal's id), pretending to die (35), the start (134: stand; a leader
// goes on to taunt) and the taunt (138, turned to the leader for 3 seconds).
void entityStrategyPinataAnimalIdPlayFight_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  int32_t previous = strategy->subState;
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->idTimer = kPlaySeconds;
  strategy->subState = static_cast<int32_t>(state);
  int32_t current = static_cast<int32_t>(state);
  while (true) {
    switch (current) {
      case kStatePretendAttack:
      case kStatePretendAttackHit:
      case kStateAttackBack:
        AddTransitionThenStand(mind, kTransitionPretendAttack);
        return;
      case kStateCheer:
      case kStateCheerAgain:
        if (previous == static_cast<int32_t>(actor::actorMindGoalId_GetStanding)) {
          AddGoal(mind, actor::actorMindGoalId_GetStanding);
        }
        AddTransitionThenStand(mind, kTransitionCheer);
        return;
      case kStatePretendDie:
        AddTransitionGoal(mind, kTransitionPretendDie);
        return;
      case kStateStart:
        actor::actorMindGoalListClear(mind);
        AddGoal(mind, actor::actorMindGoalId_GetStanding);
        if (strategy->_play.isPlayLeader == 0) {
          return;
        }
        // The leader goes straight on to taunt, as a second sub state set.
        mind = Mind(strategy);
        previous = strategy->subState;
        strategy->idTimer = kPlaySeconds;
        strategy->subState = kStateTaunt;
        current = kStateTaunt;
        break;
      case kStateTaunt:
        support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_play.playmate, kTurnSeconds);
        AddTransitionThenStand(mind, kTransitionTaunt);
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82483A50, entityStrategyPinataAnimalIdPlayFight_meSetSubState);

// entityStrategyPinataAnimalIdPlayFightTick(strategy): the game ends (PlayCopycatRelease) once the animal stops
// playing, unless it is cheering (21, which ends the game itself once its goals ran out). Otherwise each sub state,
// once its goals ran out, sends the leader the next play event and moves on: a taunt (138) attacks (5) and a pretend
// attack (8) attacks back (6), both then waiting (151); an attack back (37) lands a hit (7) and waits when the leader
// took it, else is hit itself (9); a hit has the leader pretend to die (8) and cheers next (24), which has it cheer
// (11) too (21).
void entityStrategyPinataAnimalIdPlayFightTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState != kStateCheer && support::supportPinataAnimalIsStillPlaying(actor) == 0) {
    entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
    return;
  }
  const auto tellLeader = [strategy, actor](uint32_t event) { return support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, event, actor); };
  switch (strategy->subState) {
    case kStatePretendAttack:
      if (GoalListEmpty(mind)) {
        tellLeader(6);
        SetSubState(strategy, kStateWait);
      }
      break;
    case kStatePretendAttackHit:
      if (GoalListEmpty(mind)) {
        tellLeader(8);
        SetSubState(strategy, kStateCheerAgain);
      }
      break;
    case kStateCheer:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      }
      break;
    case kStateCheerAgain:
      if (GoalListEmpty(mind)) {
        tellLeader(11);
        SetSubState(strategy, kStateCheer);
      }
      break;
    case kStateAttackBack:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, tellLeader(7) != 0 ? kStateWait : kStatePretendAttackHit);
      }
      break;
    case kStateTaunt:
      if (GoalListEmpty(mind)) {
        tellLeader(5);
        SetSubState(strategy, kStateWait);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82483530, entityStrategyPinataAnimalIdPlayFightTick);

}  // namespace detip::native::entity
