// entity_strategy_pinata_animal_id_playcopycat, native: the play strategy where an animal copies what its leader does.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_misc.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStateNeedLeader = 21;
constexpr int32_t kStateCheer = 24;
constexpr int32_t kStateCopy = 33;
constexpr int32_t kStateDisappointed = 40;
constexpr int32_t kStateWatch = 134;
constexpr int32_t kStateWaitForLeader = 151;

// What the leader's play message reports.
constexpr uint32_t kPlayJoined = 4;
constexpr uint32_t kPlayAction = 9;
constexpr uint32_t kPlayReady = 10;

constexpr int32_t kStrategyPlayCopycat = 1097;
constexpr int32_t kStrategyPlayCopycatParams = 1174;  // its parameters' +64: the actions before the game ends

constexpr uint32_t kGardenRegionGarden = 3;

constexpr float kGameSeconds = 60.0f;                                  // 0x821611C0
constexpr float kQuarterTurnLeft = std::bit_cast<float>(0xBFC90FDBu);  // 0x82161230: -pi / 2
constexpr float kQuarterTurnRight = std::bit_cast<float>(0x3FC90FDBu); // 0x82161234: pi / 2
constexpr float kMinSidestep = 8.0f;                                   // 0x82152408
constexpr float kTurnDistance = 30.0f;                                 // 0x820E74F4
constexpr float kTurnSeconds = 5.0f;                                   // 0x820E6E90
constexpr float kSidestepSeconds = 1.5f;                               // 0x820F5AA8
constexpr float kFiveActions = 4.0f;                                   // 0x8216118C
constexpr float kSixActions = 6.0f;                                    // 0x821319B0
constexpr float kOwnChoiceChance = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kQuickWaitMin = std::bit_cast<float>(0x3E4CCCCDu);     // 0x820C92DC: 0.2
constexpr float kQuickWaitMax = std::bit_cast<float>(0x3ECCCCCDu);     // 0x820C9F6C: 0.4
constexpr float kWaitMinSeconds = std::bit_cast<float>(0x3F19999Au);   // 0x820CC430: 0.6
constexpr float kHalfSecond = 0.5f;                                    // 0x820CC70C
constexpr float kBlockTime = 30.0f;                                    // 820E74F4: blocked for 30 to 60 seconds afterwards

// A random whole number from 1: the draw scaled by count, plus 1, toward zero.
int32_t RandomAction(float count) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(actor::RandomUnit() * count + 1.0f));
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdPlayCopycat_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

// meCanSidestep(actor, other, side): the point a sidestep reaches: the direction to the other animal turned a quarter
// (+pi / 2 for side 4, else -pi / 2), as long as the animal's size but at least 8, from the animal. 1 when it is in the
// garden and the scene's visibility test from the avatar (when there is one) passes.
int32_t meCanSidestep(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t side) {
  ml::mlVec from;
  ml::mlVec to;
  avatar::avatarPosGet(actor, &from);
  avatar::avatarPosGet(other, &to);
  ml::mlVec step = to - from;
  ml::mlVecRotateYaw(&step, &step, side == 4 ? kQuarterTurnRight : kQuarterTurnLeft);
  actor::actorBodyInst_s* body = ActorBody(actor);
  float length = body->actor->scale.z * body->radius;
  length = std::max(kMinSidestep, length);
  ml::mlVecSetLength(&step, &step, length);
  const ml::mlVec point = step + from;
  // The regions of the actor's garden's scene (actor +2728, the pinata actor's juice's garden, its +0).
  garden::gardenMain_s* garden = PinataActorOf(actor)->juice.garden;
  if (garden::gardenRegionContainsPosition(app::appSceneGetRegions(garden::gardenMainGetScene(garden)), &point, kGardenRegionGarden) == 0) {
    return 0;
  }
  scene::sceneVisibilityCheckFromAvatarFunc check = scene::sceneVisibilityGetStaticWorkspace()->checkFromAvatarFn;
  if (check == nullptr) {
    return 1;
  }
  return check(actor, &point, 1, nullptr, avatar::avatarGetPathObjectSurfaces(actor));
}
DETIP_NATIVE(sub_82482FB0, meCanSidestep);

// meCheckSidestepValid(strategy, side, otherSide): side when the animal can sidestep that way (and, for the leader,
// its partner the other way); else another action, a random one but never side (a sidestep then checked the same
// way), or when that fails too, a random action other than a sidestep.
int32_t meCheckSidestepValid(entityStrategyPinataAnimalInst_s* strategy, int32_t side, int32_t otherSide) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* leader = strategy->_play.playmate;
  const bool isLeader = strategy->_play.isPlayLeader != 0;
  if (meCanSidestep(actor, leader, side) != 0 && (!isLeader || meCanSidestep(leader, actor, otherSide) != 0)) {
    return side;
  }
  const int32_t other = ml::mlRndIntRangeExluding_Single(1, 7, side);
  if (other == side) {
    return other;
  }
  if (meCanSidestep(actor, leader, otherSide) != 0 && (!isLeader || meCanSidestep(leader, actor, otherSide) != 0)) {
    return other;
  }
  int32_t action = RandomAction(kFiveActions);
  if (action >= 3) {
    ++action;
  }
  if (action >= 4) {
    ++action;
  }
  return action;
}
DETIP_NATIVE(sub_82483178, meCheckSidestepValid);

// meAddTurnAction(strategy): the animal turns to face a point 30 ahead of it, turned a quarter to the left (action 5)
// or to the right, and pops its state.
void meAddTurnAction(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(actor, &rot);
  const float yaw = rot.y;
  ml::mlVec ahead = {0.0f, 0.0f, 0.0f};
  ml::mlVecMeAddYawDist(&ahead, yaw, 1.0f);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  ahead *= kTurnDistance;
  const float turn = strategy->_play.currentPlayAction == 5 ? kQuarterTurnRight : kQuarterTurnLeft;
  ml::mlVecRotateYaw(&ahead, &ahead, turn);
  const ml::mlVec place = pos + ahead;
  auto* face = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(AddGoal(mind, actor::actorMindGoalId_TurnToFacePoint));
  AddTransitionGoal(mind, kTransitionPopState);
  face->extra.tolerance = kTurnSeconds;
  face->extra.targetPosition = place;
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}
DETIP_NATIVE(sub_82482E20, meAddTurnAction);

// meAddAction(strategy): the next action. The leader picks one at random, unless it mirrors the last: a sidestep turns
// into the other side's (when that sidestep is valid) and a turn into the other turn, except right after its mirror. A
// copier does what its leader does, mirrored the same way, but one time in ten picks something else. Then the animal
// stands and waits (0.2 to 0.4 seconds for the leader, 0.6 to 1 for a copier) and plays it: flirt, taunt, a sidestep
// (1.5 seconds on the action timer) or a turn. The actions done are counted.
void meAddAction(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  entityStrategyPinataAnimalPlayCommon_s* play = &strategy->_play;
  int32_t action = 0;
  // A random action, then a sidestep checked.
  auto pickRandom = [&] {
    action = RandomAction(kSixActions);
    if (action == 3) {
      action = meCheckSidestepValid(strategy, 3, 4);
    } else if (action == 4) {
      action = meCheckSidestepValid(strategy, 4, 3);
    }
  };
  if (play->isPlayLeader != 0) {
    const int32_t previous = play->previousPlayAction;
    switch (play->currentPlayAction) {
      case 3:
        if (previous == 4) {
          pickRandom();
        } else {
          action = meCheckSidestepValid(strategy, 4, 3);
        }
        break;
      case 4:
        if (previous == 3) {
          pickRandom();
        } else {
          action = meCheckSidestepValid(strategy, 3, 4);
        }
        break;
      case 5:
        if (previous == 6) {
          pickRandom();
        } else {
          action = 6;
        }
        break;
      case 6:
        if (previous == 5) {
          pickRandom();
        } else {
          action = 5;
        }
        break;
      default:
        pickRandom();
        break;
    }
  } else if (play->playmate != nullptr) {
    action = ActorStrategy(play->playmate)->_play.currentPlayAction;
    if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), kOwnChoiceChance) != 0) {
      action = ml::mlRndIntRangeExluding_Single(1, 7, action);
      if (action == 3) {
        action = meCheckSidestepValid(strategy, 3, 4);
      } else if (action == 4) {
        action = meCheckSidestepValid(strategy, 4, 3);
      }
    } else if (action == 3) {
      action = meCheckSidestepValid(strategy, 4, 3);
    } else if (action == 4) {
      action = meCheckSidestepValid(strategy, 3, 4);
    } else if (action == 5) {
      action = 6;
    } else if (action == 6) {
      action = 5;
    }
  }
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  auto* wait = GoalAs<actor::actorMindGoal_Wait_s>(AddGoal(mind, actor::actorMindGoalId_Wait));
  if (play->isPlayLeader != 0) {
    wait->extra.timeMax = kQuickWaitMax;
    wait->extra.timeMin = kQuickWaitMin;
  } else {
    wait->extra.timeMax = 1.0f;
    wait->extra.timeMin = kWaitMinSeconds;
  }
  const int32_t previous = play->currentPlayAction;
  play->currentPlayAction = action;
  play->previousPlayAction = previous;
  switch (action) {
    case 1:
      AddTransitionThenStand(mind, kTransitionFlirt);
      break;
    case 2:
      AddTransitionThenStand(mind, kTransitionTaunt);
      break;
    case 3:
      AddTransitionThenStand(mind, kTransitionSideStepLeft);
      strategy->generalTimer = kSidestepSeconds;
      break;
    case 4:
      AddTransitionThenStand(mind, kTransitionSideStepRight);
      strategy->generalTimer = kSidestepSeconds;
      break;
    case 5:
    case 6:
      meAddTurnAction(strategy);
      break;
    default:
      break;
  }
  ++play->numTimesDoneAction;
}
DETIP_NATIVE(sub_824829E8, meAddAction);

// meFinishContextAction(strategy, mind): when the leader's action is not the mirror of this animal's, the game is lost
// (40, or 24 for the leader). Else after the parameters' count of actions the animal stands, waits half a second and
// cheers (24); before that it waits for the leader (151), who is told it is ready (10).
void meFinishContextAction(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t leaderAction = ActorStrategy(strategy->_play.playmate)->_play.currentPlayAction;
  const auto* params = reinterpret_cast<const PlayCopycatParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyPlayCopycatParams));
  actor::actorMindGoalListClear(mind);
  int32_t mirror = strategy->_play.currentPlayAction;
  switch (mirror) {
    case 3:
      mirror = 4;
      break;
    case 4:
      mirror = 3;
      break;
    case 5:
      mirror = 6;
      break;
    case 6:
      mirror = 5;
      break;
    default:
      break;
  }
  if (leaderAction != mirror) {
    SetSubState(strategy, strategy->_play.isPlayLeader != 0 ? kStateCheer : kStateDisappointed);
    return;
  }
  if (strategy->_play.numTimesDoneAction >= params->actionsToWin) {
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
    AddWaitGoal(mind, kHalfSecond, kHalfSecond);
    SetSubState(strategy, kStateCheer);
    return;
  }
  SetSubState(strategy, kStateWaitForLeader);
  support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, kPlayReady, actor);
}
DETIP_NATIVE(sub_824832D0, meFinishContextAction);

}  // namespace

// entityStrategyPinataAnimalIdPlayCopycatInit(strategy): no actions copied yet, watching, and the leader told the
// actor joined.
void entityStrategyPinataAnimalIdPlayCopycatInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.numTimesDoneAction = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  SetSubState(strategy, kStateWatch);
  SendPlayMessage(strategy->_play.playmate, actor, kPlayJoined, 0);
}
DETIP_NATIVE(sub_824823E8, entityStrategyPinataAnimalIdPlayCopycatInit);

// entityStrategyPinataAnimalIdPlayCopycatMessage(strategy, msg): the leader's play messages: joined (or ready while
// waiting) starts copying once the game began, an action is copied; both answer the leader with event 9.
void entityStrategyPinataAnimalIdPlayCopycatMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const auto* play = reinterpret_cast<const MsgPlay_s*>(msg);
  if (msg->id != kMsgPlay || static_cast<avatar::avatarInst_s*>(play->sender) != strategy->_play.playmate) {
    return;
  }
  const uint32_t event = play->event;
  if (event == kPlayAction) {
    SetSubState(strategy, kStateCopy);
    if (strategy->_play.isPlayLeader == 0) {
      return;
    }
  } else {
    if (event != kPlayJoined && !(event == kPlayReady && strategy->subState == kStateWaitForLeader)) {
      return;
    }
    if (strategy->_play.isPlayLeader != 0) {
      SetSubState(strategy, kStateCopy);
    }
  }
  support::supportPinataMsg_Send_PlayMessage(strategy->_play.playmate, kPlayAction, actor);
}
DETIP_NATIVE(sub_824825A8, entityStrategyPinataAnimalIdPlayCopycatMessage);

// entityStrategyPinataAnimalIdPlayCopycatTick(strategy): the game ends (Release) when the leader is gone, no longer
// leads a copycat game (strategies 1097 and 1174 to 1178) with this animal, or the game's timer ran out; also once the
// cheer or the disappointment is over. Copying (33) the animal looks at the leader; when the action is done, or a
// sidestep cannot go on or its timer ran out, the action is finished.
void entityStrategyPinataAnimalIdPlayCopycatTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->subState != kStateNeedLeader) {
    avatar::avatarInst_s* leader = strategy->_play.playmate;
    if (leader == nullptr) {
      entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      return;
    }
    entityStrategyPinataAnimalInst_s* leaderStrategy = ActorStrategy(leader);
    const int32_t id = static_cast<int32_t>(leaderStrategy->_strategy.strategyId);
    if ((id != kStrategyPlayCopycat && (id <= 1173 || id > 1178)) || static_cast<avatar::avatarInst_s*>(leaderStrategy->_play.playmate) != actor) {
      entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      return;
    }
    if (WordSet(strategy->idTimer) && CountDown(&strategy->idTimer, actor) == 0.0f) {
      entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      return;
    }
  }
  switch (strategy->subState) {
    case kStateCheer:
    case kStateDisappointed:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdPlayCopycatRelease(strategy);
      }
      return;
    case kStateCopy: {
      entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, strategy->_play.playmate);
      if (!GoalListEmpty(mind)) {
        const int32_t action = strategy->_play.currentPlayAction;
        if (action < 3 || action > 4) {
          return;
        }
        if (meCanSidestep(actor, strategy->_play.playmate, action) != 0) {
          if (!WordSet(strategy->generalTimer)) {
            return;
          }
          if (CountDown(&strategy->generalTimer, actor) != 0.0f) {
            return;
          }
        }
      }
      meFinishContextAction(strategy, mind);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82482450, entityStrategyPinataAnimalIdPlayCopycatTick);

// entityStrategyPinataAnimalIdPlayCopycat_meSetSubState(strategy, subState): the game's timer back to 60 seconds; 24
// cheers, 40 is disappointed, 33 does the next action, 134 clears the goals and stands.
void entityStrategyPinataAnimalIdPlayCopycat_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->idTimer = kGameSeconds;
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kStateCheer:
      AddTransitionThenStand(mind, kTransitionCheer);
      return;
    case kStateCopy:
      meAddAction(strategy);
      return;
    case kStateDisappointed:
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kStateWatch:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82482668, entityStrategyPinataAnimalIdPlayCopycat_meSetSubState);

// entityStrategyPinataAnimalIdPlayCopycatRelease(strategy) (name proposed, 82482940 has none in IDA): the leader
// forgotten, the strategy blocked for a random 30 to 60 seconds, and the animal picks something else.
void entityStrategyPinataAnimalIdPlayCopycatRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_play.playmate = nullptr;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyPlayCopycat, actor::RandomUnit() * kBlockTime + kBlockTime);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_82482940, entityStrategyPinataAnimalIdPlayCopycatRelease);

}  // namespace detip::native::entity
