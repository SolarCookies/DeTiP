// entity_strategy_pinata_animal_id_playwaitforleader, native: the play strategy where an animal waits for the leader
// that invited it, and the lead strategy's exit the linker placed here (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_playwaitforleader.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr float kWaitTime = 60.0f;     // 0x821611C0
constexpr float kTurnSeconds = 3.0f;   // 0x8212B3DC

// The sub states.
constexpr int32_t kStateStartGame = 22;   // the game the leader asked for is tried
constexpr int32_t kStateCheer = 24;       // the animal cheers as it joins
constexpr int32_t kStateWait = 134;
constexpr int32_t kStateFaceLeader = 140;
constexpr int32_t kStatePlaying = 151;

// The play messages a leader sends (+4 the leader, +8 what, +12 set to 1 when taken).
constexpr uint32_t kMsgPlayInvite = 586;  // +8 1: come and play
constexpr uint32_t kMsgPlayGame = 587;    // +8 the game: 1174, 1175 or 1177
constexpr uint32_t kPlayInvite = 1;
constexpr uint32_t kPlayEventLeft = 2;
constexpr uint32_t kPlayEventJoined = 3;

// The play strategies: 1097 the lead strategy, 1174 to 1178 the games and the waits.
constexpr int32_t kStrategyPlayLead = 1097;
constexpr int32_t kStrategyPlayFirst = 1174;
constexpr int32_t kStrategyPlayLast = 1178;
constexpr uint32_t kStrategyPlayWaitForLeader = 1178;
constexpr int32_t kGameChase = 1174;
constexpr int32_t kGameCopy = 1175;
constexpr int32_t kGameAsked = 1177;
constexpr int32_t kGamePlayed = 1176;

constexpr uint32_t kMaturityGrown = 2;

// The leader still leads this animal: its strategy one of the play ones, its play leader the animal.
bool LeaderStillLeads(avatar::avatarInst_s* leader, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalInst_s* leaderStrategy = ActorStrategy(leader);
  const int32_t id = static_cast<int32_t>(leaderStrategy->_strategy.strategyId);
  if (id != kStrategyPlayLead && (id < kStrategyPlayFirst || id > kStrategyPlayLast)) {
    return false;
  }
  return static_cast<avatar::avatarInst_s*>(leaderStrategy->_play.playmate) == actor;
}

// The wait for the leader given up: the leader forgotten, something else picked.
void GiveUp(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.playmate = nullptr;
  DoSomething(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdPlayWaitForLeaderCanDo(strategy): 1 while an invitation is pending, else 0.
float entityStrategyPinataAnimalIdPlayWaitForLeaderCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return static_cast<avatar::avatarInst_s*>(strategy->_play.playmateWanted) != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_824850A8, entityStrategyPinataAnimalIdPlayWaitForLeaderCanDo);

// entityStrategyPinataAnimalIdPlayWaitForLeaderInit(strategy): the invitation taken (its leader becomes the play
// leader), a minute to wait, the goals cleared and stand.
void entityStrategyPinataAnimalIdPlayWaitForLeaderInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* leader = strategy->_play.playmateWanted;
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_play.playmateWanted = nullptr;
  strategy->_play.isPlayLeader = 0;
  strategy->_play.playmate = leader;
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->idTimer = kWaitTime;
  strategy->subState = kStateWait;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
}
DETIP_NATIVE(sub_824850D0, entityStrategyPinataAnimalIdPlayWaitForLeaderInit);

// entityStrategyPinataAnimalIdPlayWaitForLeaderTick(strategy): while the animal still plays (its leader leading it,
// the wait not run out) it moves on: the game asked for is tried, the cheer ends in the playing state with the leader
// told it joined, and facing the leader ends in the cheer. When the wait is over (the leader told it left) or the
// leader stopped, it gives up.
void entityStrategyPinataAnimalIdPlayWaitForLeaderTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t state = strategy->subState;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (state == kStateCheer) {
    avatar::avatarInst_s* leader = strategy->_play.playmate;
    if (leader == nullptr || !LeaderStillLeads(leader, actor)) {
      GiveUp(strategy);
      return;
    }
  } else if (state == kStateWait) {
    if (support::supportPinataAnimalIsStillPlaying(actor) == 0) {
      avatar::avatarInst_s* leader = strategy->_play.playmate;
      if (leader != nullptr) {
        support::supportPinataMsg_Send_PlayMessage(leader, kPlayEventLeft, actor);
      }
      GiveUp(strategy);
      return;
    }
  } else if (support::supportPinataAnimalIsStillPlaying(actor) == 0) {
    GiveUp(strategy);
    return;
  }
  const int32_t now = strategy->subState;
  if (now == kStateStartGame) {
    if (TryToDo(strategy, strategy->_play.selectedStrategyId) == 0) {
      GiveUp(strategy);
    }
  } else if (now == kStateCheer) {
    if (GoalListEmpty(mind)) {
      support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, kPlayEventJoined, actor);
      strategy->subState = kStatePlaying;
      strategy->idTimer = kWaitTime;
    }
  } else if (now == kStateFaceLeader) {
    if (GoalListEmpty(mind)) {
      entityStrategyPinataAnimalIdPlayWaitForLeader_meSetSubState(strategy, kStateCheer);
    }
  }
}
DETIP_NATIVE(sub_82485138, entityStrategyPinataAnimalIdPlayWaitForLeaderTick);

// entityStrategyPinataAnimalIdPlayWaitForLeaderMessage(strategy, msg): the leader's invitation is taken by a grown
// animal (maturity 2), or by any other with the chance its aggression level gives (the wait's parameters), and the
// animal turns to the leader; a game the leader asks for (1174, 1175, or 1177 played as 1176) is taken when the animal
// can do it. A message taken gets +12 set.
void entityStrategyPinataAnimalIdPlayWaitForLeaderMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  auto* play = reinterpret_cast<MsgPlay_s*>(msg);
  const uint32_t id = msg->id;
  if (id == kMsgPlayInvite) {
    if (static_cast<avatar::avatarInst_s*>(play->sender) != static_cast<avatar::avatarInst_s*>(strategy->_play.playmate) || play->event != kPlayInvite) {
      return;
    }
    if (support::supportPinataObjGetMaturity(actor) != kMaturityGrown) {
      const uint32_t level = static_cast<uint32_t>(pinataactor::pinataactorStatsGetAggressionLevel(actor)) - 1;
      const auto* params = reinterpret_cast<const PlayWaitForLeaderParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPlayWaitForLeader));
      if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), params->joinChance[level]) == 0) {
        return;
      }
    }
    avatar::avatarInst_s* leader = strategy->_play.playmate;
    actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
    strategy->idTimer = kWaitTime;
    strategy->subState = kStateFaceLeader;
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, leader, kTurnSeconds);
    play->value = 1;
    return;
  }
  if (id != kMsgPlayGame || static_cast<avatar::avatarInst_s*>(play->sender) != static_cast<avatar::avatarInst_s*>(strategy->_play.playmate)) {
    return;
  }
  int32_t game = 0;
  switch (static_cast<int32_t>(play->event)) {
    case kGameChase:
      game = kGameChase;
      break;
    case kGameCopy:
      game = kGameCopy;
      break;
    case kGameAsked:
      game = kGamePlayed;
      break;
    default:
      return;
  }
  entityStrategyPinataSelectorEntry_s* entry = nullptr;
  if (meCanDo(strategy, game, &strategy->_selector, &entry) == 0) {
    return;
  }
  strategy->_play.selectedStrategyId = game;
  strategy->subState = kStateStartGame;
  strategy->idTimer = kWaitTime;
  play->value = 1;
}
DETIP_NATIVE(sub_82485290, entityStrategyPinataAnimalIdPlayWaitForLeaderMessage);

// entityStrategyPinataAnimalIdPlayWaitForLeader_meSetSubState(strategy, state): the wait timer back to a minute; the
// cheer plays the cheer transition and waits until the animal stands, the wait clears the goals and stands, and facing
// the leader turns the animal to it for 3 seconds.
void entityStrategyPinataAnimalIdPlayWaitForLeader_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->idTimer = kWaitTime;
  strategy->subState = static_cast<int32_t>(state);
  if (static_cast<int32_t>(state) == kStateCheer) {
    AddTransitionThenStand(mind, kTransitionCheer);
  } else if (static_cast<int32_t>(state) == kStateWait) {
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  } else if (static_cast<int32_t>(state) == kStateFaceLeader) {
    support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_play.playmate, kTurnSeconds);
  }
}
DETIP_NATIVE(sub_82485410, entityStrategyPinataAnimalIdPlayWaitForLeader_meSetSubState);

// entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted(strategy): the leader forgotten and sub state 48.
void entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.playmate = nullptr;
  strategy->subState = 48;
}
DETIP_NATIVE(sub_824853F8, entityStrategyPinataAnimalIdPlayLeadTheWayExitInterrupted);

}  // namespace detip::native::entity
