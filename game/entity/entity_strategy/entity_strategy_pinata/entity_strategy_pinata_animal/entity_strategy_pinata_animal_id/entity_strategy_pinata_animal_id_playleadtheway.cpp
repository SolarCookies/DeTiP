// entity_strategy_pinata_animal_id_playleadtheway, native: the play strategy where the leader leads the others around
// the garden, and the play slots the linker placed here.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateNeedLeader = 21;
constexpr int32_t kStateCelebrate = 24;
constexpr int32_t kStateGiveUp = 40;
constexpr int32_t kStateDone = 43;
constexpr int32_t kStateLead = 102;
constexpr int32_t kStatePause = 122;
constexpr int32_t kStateStart = 134;
constexpr int32_t kStateWaitForFollowers = 151;

constexpr uint32_t kPlayJoined = 4;
constexpr uint32_t kPlayReady = 10;
constexpr uint32_t kPlayQuit = 12;

constexpr int32_t kLegsBeforeWait = 4;  // the walks before the leader waits for the followers
constexpr uint32_t kRegionPerimeter = 3;

constexpr float kGameSeconds = 60.0f;      // 0x821611C0
constexpr float kFollowersWaitMin = 7.0f;  // 0x82161188
constexpr float kFollowersWaitMax = 8.0f;  // 0x82152408
constexpr float kSizeFactor = 2.0f;        // 0x820E6F80
constexpr float kLeast = 100.0f;           // 0x8215C72C
constexpr float kFarthest = 128.0f;        // 0x82161134
constexpr float kFullTurn = std::bit_cast<float>(0x40C90FDBu);  // 0x82161148, 2 pi
constexpr float kSector = std::bit_cast<float>(0x3EC90FDBu);    // 0x82161504, pi / 8

// A stand and a wait of min to max seconds.
void AddStandAndWait(actor::actorMindInst_s* mind, float min, float max) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddWaitGoal(mind, min, max);
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdPlayLeadTheWay_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

}  // namespace

// entityStrategyPinataAnimalIdPlayCopycatCanDo(strategy): 1 with a leader of the actor's own tag, else 0.
float entityStrategyPinataAnimalIdPlayCopycatCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* leader = strategy->_play.playmate;
  if (leader != nullptr && leader->_pinata.tag == Actor(strategy)->_pinata.tag) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824845A0, entityStrategyPinataAnimalIdPlayCopycatCanDo);

// entityStrategyPinataAnimalIdPlayLeadTheWayInit(strategy): no actions yet, the leader told the actor joined, then the
// start state.
void entityStrategyPinataAnimalIdPlayLeadTheWayInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.numTimesDoneAction = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* leader = strategy->_play.playmate;
  SendPlayMessage(leader, actor, kPlayJoined, 0);
  SetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_824845D8, entityStrategyPinataAnimalIdPlayLeadTheWayInit);

// entityStrategyPinataAnimalIdPlayFollowLeaderRelease(strategy): the leader forgotten.
void entityStrategyPinataAnimalIdPlayFollowLeaderRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.playmate = nullptr;
}
DETIP_NATIVE(sub_82484640, entityStrategyPinataAnimalIdPlayFollowLeaderRelease);

// entityStrategyPinataAnimalIdPlayLeadTheWayMessage(strategy, msg): the leader's play messages: ready while waiting
// celebrates (and the message is marked answered at +12), quitting gives up.
void entityStrategyPinataAnimalIdPlayLeadTheWayMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  auto* play = reinterpret_cast<MsgPlay_s*>(msg);
  if (msg->id != kMsgPlay || static_cast<avatar::avatarInst_s*>(play->sender) != strategy->_play.playmate) {
    return;
  }
  const uint32_t event = play->event;
  if (event == kPlayReady) {
    if (strategy->subState == kStateWaitForFollowers) {
      SetSubState(strategy, kStateCelebrate);
      play->value = 1;
    }
  } else if (event == kPlayQuit) {
    SetSubState(strategy, kStateGiveUp);
  }
}
DETIP_NATIVE(sub_82484990, entityStrategyPinataAnimalIdPlayLeadTheWayMessage);

// entityStrategyPinataAnimalIdPlayLeadTheWayTick(strategy): the game ends (Release) once the animal no longer plays
// (outside 21), when done (43) and once the cheer or disappointment is over. Leading (102) it pauses between walks
// (122) and after four of them waits for the followers (151); a failed walk, or pathing failing a lot, ends the game.
// A wait that runs out without the followers tells them the game is over (12) and disappoints the leader.
void entityStrategyPinataAnimalIdPlayLeadTheWayTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState != kStateNeedLeader && support::supportPinataAnimalIsStillPlaying(actor) == 0) {
    entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
    return;
  }
  switch (strategy->subState) {
    case kStateCelebrate:
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      }
      return;
    case kStateDone:
      entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      return;
    case kStateLead: {
      uint32_t reached = 1;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0 || support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) != 0) {
        SetSubState(strategy, kStateDone);
        return;
      }
      SetSubState(strategy, strategy->_play.numTimesDoneAction < kLegsBeforeWait ? kStatePause : kStateWaitForFollowers);
      return;
    }
    case kStatePause:
      if (GoalListEmpty(mind)) {
        SetSubState(strategy, kStateLead);
      }
      return;
    case kStateStart:
      SetSubState(strategy, kStateLead);
      return;
    case kStateWaitForFollowers:
      if (GoalListEmpty(mind)) {
        support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, kPlayQuit, actor);
        SetSubState(strategy, kStateGiveUp);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82484650, entityStrategyPinataAnimalIdPlayLeadTheWayTick);

// entityStrategyPinataAnimalIdPlayLeadTheWay_meSetSubState(strategy, subState): the game's timer back to 60 seconds.
// 102 walks somewhere new (the walk counted), or without anywhere to go is done (43); 122 stands half a second to a
// second; 151 stands and waits 7 to 8 seconds for the followers; 134 clears the goals and stands; 24 cheers, 40 is
// disappointed.
void entityStrategyPinataAnimalIdPlayLeadTheWay_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->idTimer = kGameSeconds;
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kStateLead:
      ++strategy->_play.numTimesDoneAction;
      if (entityStrategyPinataAnimalIdPlayLeadTheWay_meSelectAndGoToDestination(strategy, mind, actor) == 0) {
        strategy->idTimer = kGameSeconds;
        strategy->subState = kStateDone;
      }
      return;
    case kStateStart:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    case kStatePause:
      AddStandAndWait(mind, 0.5f, 1.0f);
      return;
    case kStateCelebrate:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kStateGiveUp:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kStateWaitForFollowers:
      actor::actorMindGoalListClear(mind);
      AddStandAndWait(mind, kFollowersWaitMin, kFollowersWaitMax);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82484A20, entityStrategyPinataAnimalIdPlayLeadTheWay_meSetSubState);

// entityStrategyPinataAnimalIdPlayLeadTheWay_meSelectAndGoToDestination(strategy, mind, actor): the leader runs to a
// free place in a sector of pi / 8 around a random angle, from its meander range's low end less twice its size (kept
// between 0 and 100, then at most 128) out to the garden's reach (+32). 1 when it found one, else 0.
uint32_t entityStrategyPinataAnimalIdPlayLeadTheWay_meSelectAndGoToDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  auto* owner = stats::StatsAs<stats::statsActorCommon_s>(ActorParams(actor));
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* source = avatar::avatarGetPathObjectSurfaces(actor);
  garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float space = pinataactor::StandSpace(body);
  float meanderMin = 0.0f;
  float meanderMax = 0.0f;
  stats::statsActorMovementGetMeander(&owner->movement, &meanderMin, &meanderMax);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  actor::actorBodyInst_s* own = ActorBody(actor);
  const float size = own->actor->scale.z * own->radius;
  const float fromSize = meanderMin - size * kSizeFactor;
  const float low = std::max(fromSize, kLeast);
  const float least = std::min(std::max(0.0f, low), kFarthest);
  const float angle = ml::mlRndAngle(0.0f, kFullTurn);
  // The perimeter region (type 3) of the actor's garden's scene (actor +2728, the juice's garden, its +0).
  scene::sceneRegionWorkspace_s* regions = app::appSceneGetRegions(garden::gardenMainGetScene(PinataActorOf(actor)->juice.garden));
  scene::sceneRegion_s* perimeter = nullptr;
  for (uint32_t i = 0; i < scene::sceneRegionWorkspaceGetCount(regions); ++i) {
    scene::sceneRegion_s* region = scene::sceneRegionWorkspaceGetRegion(regions, i);
    if (scene::sceneRegionGetRegionId(region) == kRegionPerimeter) {
      perimeter = region;
      break;
    }
  }
  const int32_t reach = garden::gardenMainGetReach(garden);
  if (support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &pos, angle, kSector, 8, least, static_cast<float>(reach), size, space, perimeter, nullptr, &pos, 0, 1, 0, source, 0) == 0) {
    return 0;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.moveMask = 3;
  context.urgency = kSizeFactor;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
  return 1;
}
DETIP_NATIVE(sub_82484E30, entityStrategyPinataAnimalIdPlayLeadTheWay_meSelectAndGoToDestination);

}  // namespace detip::native::entity
