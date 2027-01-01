// entity_strategy_pinata_animal_id_playfollowleader, native: the play strategy where animals follow their leader
// around.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateWaiting = 21;
constexpr int32_t kStateCheer = 24;
constexpr int32_t kStateGiveUp = 40;
constexpr int32_t kStateLeave = 43;
constexpr int32_t kStateFollow = 102;
constexpr int32_t kStateStart = 134;

constexpr uint32_t kPlayJoined = 4;
constexpr uint32_t kPlayEventArrived = 10;
constexpr uint32_t kPlayEventFailed = 12;

// The strategies a leader runs while it leads this animal: FindPlayMate and the play strategies after PlantSeed up to
// PlayWaitForLeader.
constexpr int32_t kStrategyFindPlayMate = 1097;
constexpr int32_t kStrategyPlantSeed = 1173;
constexpr int32_t kStrategyPlayWaitForLeader = 1178;

constexpr uint32_t kPlayRegion = 2;    // the region the game is played in
constexpr float kPlaySeconds = 60.0f;  // 0x821611C0
constexpr float kTurnSeconds = 3.0f;   // 0x8212B3DC

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  entityStrategyPinataAnimalIdPlayFollowLeader_meSetSubState(strategy, static_cast<uint32_t>(state));
}

}  // namespace

// entityStrategyPinataAnimalIdPlayFollowLeaderInit(strategy): the leader told the actor joined, then the start state.
void entityStrategyPinataAnimalIdPlayFollowLeaderInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  SendPlayMessage(strategy->_play.playmate, actor, kPlayJoined, 0);
  SetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_82483E38, entityStrategyPinataAnimalIdPlayFollowLeaderInit);

// entityStrategyPinataAnimalIdPlayFollowLeaderTick(strategy): an animal no longer playing leaves the game (outside the
// start and state 21). The follow (102) gives up when the leader left the play area or stopped leading this animal;
// when the walk ends next to the leader it tells it (event 10) and cheers, or follows again when the leader does not
// answer, and a walk that failed (or keeps failing to path) tells the leader so (event 12) and gives up. The cheer and
// the give up leave the game once done, 43 at once; the start follows.
void entityStrategyPinataAnimalIdPlayFollowLeaderTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const int32_t state = strategy->subState;
  if (state != kStateWaiting && state != kStateStart && support::supportPinataAnimalIsStillPlaying(actor) == 0) {
    entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
    return;
  }
  switch (strategy->subState) {
    case kStateCheer:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      }
      return;
    case kStateLeave:
      entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      return;
    case kStateStart:
      SetSubState(strategy, kStateFollow);
      return;
    case kStateFollow:
      break;
    default:
      return;
  }
  uint32_t reached = 1;
  avatar::avatarInst_s* leader = strategy->_play.playmate;
  if (leader != nullptr) {
    ml::mlVec pos;
    avatar::avatarPosGet(leader, &pos);
    // The regions of the actor's garden's scene (actor +2728, the juice's garden, its +0's +2824).
    garden::gardenMain_s* garden = PinataActorOf(actor)->juice.garden;
    if (garden::gardenRegionContainsPosition(app::appSceneGetRegions(garden::gardenMainGetScene(garden)), &pos, kPlayRegion) == 0) {
      SetSubState(strategy, kStateGiveUp);
      return;
    }
  }
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  avatar::avatarInst_s* current = strategy->_play.playmate;
  if (current != nullptr) {
    entityStrategyPinataAnimalInst_s* leaderStrategy = ActorStrategy(current);
    const int32_t id = static_cast<int32_t>(leaderStrategy->_strategy.strategyId);
    const bool leading = id == kStrategyFindPlayMate || (id > kStrategyPlantSeed && id <= kStrategyPlayWaitForLeader);
    if (leading && static_cast<avatar::avatarInst_s*>(leaderStrategy->_play.playmate) == actor) {
      if (reached != 0 && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) == 0) {
        const int32_t answered = support::supportPinataMsg_Send_PlayMessage(current, kPlayEventArrived, actor);
        SetSubState(strategy, answered != 0 ? kStateCheer : kStateFollow);
        return;
      }
      support::supportPinataMsg_Send_PlayMessage(current, kPlayEventFailed, actor);
    }
  }
  SetSubState(strategy, kStateGiveUp);
}
DETIP_NATIVE(sub_82483EA0, entityStrategyPinataAnimalIdPlayFollowLeaderTick);

// entityStrategyPinataAnimalIdPlayFollowLeader_meSetSubState(strategy, state): the play timer starts at 60 seconds.
// The cheer (24) turns to the leader and cheers, the give up (40) looks disappointed, the follow (102) walks or runs to
// the leader, the start (134) stands.
void entityStrategyPinataAnimalIdPlayFollowLeader_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->idTimer = kPlaySeconds;
  strategy->subState = static_cast<int32_t>(state);
  switch (static_cast<int32_t>(state)) {
    case kStateCheer:
      actor::actorMindGoalListClear(mind);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, strategy->_play.playmate, kTurnSeconds);
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kStateGiveUp:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kStateFollow: {
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.moveMask = 3;
      move.startMovingQuickly = 0;
      move.ignoreCloseEnoughCheck = 1;
      entityStrategyPinataAnimalMoveToActorX(&move, strategy->_play.playmate);
      return;
    }
    case kStateStart:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824841F8, entityStrategyPinataAnimalIdPlayFollowLeader_meSetSubState);

}  // namespace detip::native::entity
