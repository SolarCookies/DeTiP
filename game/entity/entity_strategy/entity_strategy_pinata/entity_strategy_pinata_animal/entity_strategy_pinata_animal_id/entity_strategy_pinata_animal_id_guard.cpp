// entity_strategy_pinata_animal_id_guard, native: the Guard strategy: a groundskeeper (398, 399) guards the garden.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/asset/asset_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id05.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace id05;

namespace {

constexpr int32_t kStrategyIdGuard = 1115;
constexpr int32_t kStrategyIdRuffianIntrude = 1083;  // the strategy before the guard's when a ruffian intrudes (name proposed)
constexpr int32_t kStrategyIdScared = 1131;           // what a scared animal is made to do
constexpr int32_t kStrategyIdBeingScared = 1211;
constexpr int32_t kStrategyIdExit = 1096;
constexpr int32_t kStrategyIdScaredOff = 1199;
constexpr int32_t kStrategyIdWander = 1235;           // the strategy supportPinataActorTryToAttack is given
constexpr int32_t kTagGroundskeeper = 398;

// The sub states.
constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateStart = 91;
constexpr uint32_t kSubStateListen = 97;
constexpr uint32_t kSubStateWalkOn = 100;     // patrolling the corners
constexpr uint32_t kSubStateScare = 126;
constexpr uint32_t kSubStateTalking = 137;
constexpr uint32_t kSubStateWait = 151;       // also the fight's pause
constexpr uint32_t kSubStateTalk = 168;

// The body's flags.
constexpr uint32_t kBodyStopGuarding = 1094;
constexpr uint32_t kBodyOccupied = 1078;
constexpr uint32_t kBodyTired = 1120;
constexpr uint32_t kBodyInGarden = 1139;
constexpr uint32_t kBodyAtGardenEdge = 1140;
constexpr uint32_t kBodyBusy = 1161;          // the guard was given something to do

constexpr uint32_t kMsgGuardSentTo = 326;     // {guard, its tag, target}: told to the target's scene
constexpr uint32_t kMsgAnimEvent = 11;        // +12 the event: its kind 80 scare, 83 talk
constexpr uint32_t kMsgSay = 549;             // {speaker, 1, phrase, answer}
constexpr uint32_t kMsgTalkAnswer = 550;      // +4 nonzero: the other refuses; +8 answered 1 when the guard listens
constexpr uint32_t kEventScared = 21;         // requirementsMemoryRememberEvent: the guard scared an animal
constexpr uint32_t kEventPatrolled = 22;      // the guard came round to its first corner again
constexpr uint16_t kAnimEventScare = 80;
constexpr uint16_t kAnimEventTalk = 83;

constexpr float kFiveSeconds = 5.0f;          // 0x820E6E90
constexpr float kTalkSearchDelay = 10.0f;     // 0x8210A9F4

// The corners' directions from a target's position (0x821342D8), by the guard's corner.
constexpr float kDiagonal = std::bit_cast<float>(0x3F3504CDu);
constexpr ml::mlVec kCornerDirections[8] = {
    {0.0f, 0.0f, -1.0f}, {kDiagonal, 0.0f, -kDiagonal}, {1.0f, 0.0f, 0.0f}, {kDiagonal, 0.0f, kDiagonal},
    {0.0f, 0.0f, 1.0f}, {-kDiagonal, 0.0f, kDiagonal}, {-1.0f, 0.0f, 0.0f}, {-kDiagonal, 0.0f, -kDiagonal},
};

// The search flags of the talker search (0x820DA08C: none) and the class it looks for (2).
constexpr scene::scenePinataSearchFlags_s kNoSearchFlags = {0, 0, 0};
constexpr int32_t kTalkerClass = 2;

// The corner every guard starts from (0x82BF7DE4, stepped by 4 per start) and whether it patrols the inner corners
// (0x83E9CE1C, toggled per start), so two guards take opposite corners. Guest .data, 4 and 0 at boot.
int32_t g_nextGuardCorner = 4;
uint32_t g_nextGuardInner = 0;

const GuardParams* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const GuardParams*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdGuard));
}

// objMsg_e 326: a guard is sent to a target.
struct MsgGuardSentTo {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> guard;   // +0x04
  int32_t tag;                       // +0x08
  Ptr<avatar::avatarInst_s> target;  // +0x0C
};

// objMsg_e 549: a groundskeeper talks to another.
struct MsgSay {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> speaker;  // +0x04
  uint32_t asking;                    // +0x08 1: the speaker asks to talk; 0: it ended the talk
  uint32_t phrase;                    // +0x0C
  uint32_t answer;                    // +0x10 answered 1 when the other talks back
};

// objMsg_e 550: the answer to a talk.
struct MsgTalkAnswer {
  obj::objMsg_s header;
  uint32_t refused;   // +0x04
  uint32_t listened;  // +0x08 answered 1 when the guard listens
};

// objMsg_e 160, 316 and 317: an avatar going away (+4).
struct MsgAvatarGone {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// objMsg_e 11: an anim event, its kind the half word at +8 of the event record at +12.
struct MsgAnimEvent {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const actor::actorStrategyActionData_s> event;  // +0x0C
};

bool IsGroundskeeper(const avatar::avatarInst_s* avatar) {
  const int32_t tag = avatar->_pinata.tag;
  return tag >= 398 && tag <= 399;
}

// The tags 390 to 393: what the guard scares off the ruffian way.
bool IsRuffianTag(int32_t tag) {
  return tag >= 390 && tag <= 393;
}

// The inlined "is rested" test: an animal of tag class 0 or 2 whose body is not tired.
bool IsRested(avatar::avatarInst_s* actor) {
  const uint32_t tagClass = actor->_pinata.tagClass;
  return (tagClass == 0 || tagClass == 2) && ActorBody(actor) != nullptr && FlagAt(actor, kBodyTired) == 0;
}

// A found avatar kept in found, unless it is the one found last time (kept in last, cleared when none was found).
void KeepFound(Ptr<avatar::avatarInst_s>& found, Ptr<avatar::avatarInst_s>& last, avatar::avatarInst_s* avatar) {
  found = avatar;
  if (avatar != nullptr) {
    if (avatar == last) {
      found = nullptr;
    }
  } else {
    last = nullptr;
  }
}

// A turn to the avatar's position, then a wait until standing.
void TurnToAvatar(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// The wait for the body flag IsStanding put at the head of the goal list.
void AddToHeadWaitForStanding(actor::actorMindInst_s* mind) {
  auto* goal = GoalAs<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WaitForFlag));
  CopyName(goal->extra.flag, kGoalFlagSize, kBodyFlagIsStanding);
  goal->extra.value = 1;
}

// A state transition goal put at the head of the goal list.
void AddToHeadTransition(actor::actorMindInst_s* mind, const char* transition) {
  auto* goal = GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, kGoalTransitionSize, transition);
}

// The speech phrase list the groundskeepers' phrases come from (the helpers' asset id array, the guest's pointer at
// 0x83D1DCFC): an aid record per phrase id.
const ds::dsList2_s* PhraseList() {
  return &support::supportPinataSpeechphraseListGetHelperList()->aidList;
}

const char* PhraseAid(uint32_t phraseId) {
  const ds::dsList2_s* list = PhraseList();
  return reinterpret_cast<const char*>(static_cast<const uint8_t*>(list->base) + list->blockSize * phraseId);
}

// The search filter for groundskeepers (meCustomSearchIsGroundskeeper's context is unused).
int32_t meCustomSearchIsGroundskeeper(void* context, avatar::avatarInst_s* avatar) {
  return IsGroundskeeper(avatar) ? 1 : 0;
}
DETIP_NATIVE(sub_82468280, meCustomSearchIsGroundskeeper);

// meCheckForUnscaredPinata(strategy): an animal still being scared (running Scared, 1131) picks something else, and
// when it is unavailable for interaction both it and the guard become available again; it is forgotten either way.
void meCheckForUnscaredPinata(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* scared = strategy->_guard.pinataToScare;
  if (scared == nullptr) {
    return;
  }
  entityStrategyPinataAnimalInst_s* scaredStrategy = ActorStrategy(scared);
  if (static_cast<int32_t>(scaredStrategy->_strategy.strategyId) == kStrategyIdScared) {
    if (support::supportPinataMsg_Send_IsAvailableForInteraction(scared) == 0) {
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(Actor(strategy), 0);
      support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(strategy->_guard.pinataToScare, 0);
    }
    DoSomething(scaredStrategy);
  }
  strategy->_guard.pinataToScare = nullptr;
}
DETIP_NATIVE(sub_824680E0, meCheckForUnscaredPinata);

// meLocateCorner(strategy, out): where the guard heads. Sent to a target: the corner's direction from the target, at
// the margin past the target's size. Else a corner of the garden's bounding box, inset by the margin and 5 (twice the
// margin for the outer corners), its height 0, then a near point the guard can stand on.
void meLocateCorner(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const GuardParams* params = Params(strategy);
  avatar::avatarInst_s* target = strategy->_guard.objectToGuard;
  if (target != nullptr) {
    float size = 0.0f;
    const db::dbModel_s* model = target->_model.model;
    if (model != nullptr) {
      const db::dbExtent_s* extent = model->runtime->unit5;
      if (extent != nullptr) {
        size = std::fabs(target->_model.scale.z * target->scale.z * extent->boundingCylinderRadius);
      }
    }
    ml::mlVec pos;
    avatar::avatarPosGet(target, &pos);
    const float reach = params->cornerMargin + size;
    const ml::mlVec& direction = kCornerDirections[strategy->_guard.currentCorner];
    *out = pos + direction * reach;
    return;
  }
  app::appScene_s* gardenScene = garden::gardenMainGetScene(scene::scenePinataGetGardenMain(app::appSceneGetPinata(actor->scene)));
  ml::mlVec low;
  ml::mlVec high;
  scene::sceneRegionGetBoundingBoxXZ(app::appSceneGetRegionWorkspace(gardenScene), 3, &low, &high);
  const float inset = params->cornerMargin + kFiveSeconds;
  low = {low.x + inset, low.y + inset, low.z + inset};
  high = {high.x - inset, high.y - inset, high.z - inset};
  if (strategy->_guard.clockwise == 0) {
    const float margin = params->cornerMargin;
    low = {low.x + margin, low.y + margin, low.z + margin};
    high = {high.x - margin, high.y - margin, high.z - margin};
  }
  *out = low;
  switch (strategy->_guard.currentCorner) {
    case 2:
    case 3:
      out->x = high.x;
      break;
    case 4:
      *out = high;
      break;
    case 5:
    case 6:
      out->z = high.z;
      break;
    default:
      break;
  }
  switch (strategy->_guard.currentCorner) {
    case 1:
    case 5:
      out->x = 0.0f;
      break;
    case 3:
    case 7:
      out->z = 0.0f;
      break;
    default:
      break;
  }
  out->y = 0.0f;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const float distance = Distance(pos, *out);
  support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, out, 0, 3, 1, 0, 0.0f, distance);
}
DETIP_NATIVE(sub_82467A38, meLocateCorner);

// meAimForCorner(strategy): the guard walks to the corner meLocateCorner picks (urgency 1, moving close when it
// cannot reach it).
void meAimForCorner(entityStrategyPinataAnimalInst_s* strategy) {
  ml::mlVec corner;
  meLocateCorner(strategy, &corner);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;
  context.radiusThreshold = -1.0f;
  context.moveCloseWhenFail = 1;
  meMoveToPosition(&context, &corner);
}
DETIP_NATIVE(sub_82467D30, meAimForCorner);

// mePlayPatrolAnimation(strategy, actor, mind): at the head of the goals: a turn to face the point mirrored through the
// guard from its target (twice its position across the ground without one) for 5 seconds, the pop state and patrol
// transitions, then a wait until standing. It no longer wants to patrol.
void mePlayPatrolAnimation(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarInst_s* target = strategy->_guard.objectToGuard;
  ml::mlVec point;
  if (target == nullptr) {
    point = {pos.x * 2.0f, 0.0f, pos.z * 2.0f};
  } else {
    ml::mlVec at;
    avatar::avatarPosGet(target, &at);
    point = pos + pos - at;
  }
  AddToHeadWaitForStanding(mind);
  AddToHeadTransition(mind, kTransitionPatrol);
  AddToHeadTransition(mind, kTransitionPopState);
  auto* turn = GoalAs<actor::actorMindGoal_TurnToFacePoint_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_TurnToFacePoint));
  turn->extra.tolerance = kFiveSeconds;
  turn->extra.targetPosition = point;
  strategy->_guard.playPatrolAnim = 0;
}
DETIP_NATIVE(sub_82467DE0, mePlayPatrolAnimation);

// meScareOrFightPinata(strategy): the animal to scare is scared off (a ruffian tag always, an animal below the scare
// level always, up to the random level on a coin) or else fought. Both become available again. A scare tells a ruffian
// to be scared, or sends an animal message 490 from where it stands; the guard remembers the scare and walks on. A
// fight that cannot start walks on too.
void meScareOrFightPinata(entityStrategyPinataAnimalInst_s* strategy) {
  const GuardParams* params = Params(strategy);
  avatar::avatarInst_s* victim = strategy->_guard.pinataToScare;
  avatar::avatarInst_s* actor = Actor(strategy);
  bool scare = false;
  if (IsRuffianTag(victim->_pinata.tag)) {
    scare = true;
  } else {
    const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(victim);
    if (level < params->scareLevel) {
      scare = true;
    } else if (level <= params->scareRandomLevel) {
      scare = static_cast<int32_t>(NextRandomSeed()) > 0;
    }
  }
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(Actor(strategy), 0);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(strategy->_guard.pinataToScare, 0);
  if (!scare) {
    const obj::objInst_s* const attacked = support::supportPinataActorTryToAttack(strategy->_guard.pinataToScare, actor, kStrategyIdWander, 0);
    entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, attacked != nullptr ? kSubStateWait : kSubStateWalkOn);
    return;
  }
  avatar::avatarInst_s* scared = strategy->_guard.pinataToScare;
  if (IsRuffianTag(scared->_pinata.tag)) {
    ml::mlVec pos;
    avatar::avatarPosGet(scared, &pos);
    support::supportPinataMsg_Send_TryScareRuffian(strategy->_guard.pinataToScare, &pos, 1);
  } else {
    support::supportPinataMsg_Send_SetScared(scared, nullptr, nullptr, 1, kFiveSeconds);
  }
  FlagAt(actor, kBodyBusy) = 0;
  requirements::requirementsMemoryRememberEvent(kEventScared, actor, actor, 1);
  entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
}
DETIP_NATIVE(sub_82467F30, meScareOrFightPinata);

}  // namespace

// meCustomSearchShouldBeScared(avatar, other): the scare search's filter: an animal of this box, not running the
// strategies Exit (1096) or Scared (1199), in the garden and available for interaction; then any ruffian tag, or a
// rested animal. The guard (avatar) is not looked at.
int32_t meCustomSearchShouldBeScared(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other) {
  actor::actorBodyInst_s* body = ActorBody(other);
  if (!pinataactor::IsLocal(body->actor)) {
    return 0;
  }
  const int32_t running = static_cast<int32_t>(ActorStrategy(other)->_strategy.strategyId);
  if (running == kStrategyIdExit || running == kStrategyIdScaredOff) {
    return 0;
  }
  const uint32_t where = FlagAt(body, kBodyInGarden) != 0 ? 3u : (FlagAt(body, kBodyAtGardenEdge) != 0 ? 2u : 1u);
  const uint32_t available = static_cast<uint32_t>(support::supportPinataMsg_Send_IsAvailableForInteraction(other));
  if (((available & (where == 3 ? 1u : 0u)) & 1u) == 0) {
    return 0;
  }
  if (IsRuffianTag(other->_pinata.tag)) {
    return 1;
  }
  return IsRested(other) ? 1 : 0;
}
DETIP_NATIVE(sub_82468168, meCustomSearchShouldBeScared);

// entityStrategyPinataAnimalIdGuardTick(strategy): a guard told to stop picks something else (through its actor's own
// strategy). Otherwise by sub state: 43 picks something else; 91 walks to its start and patrols (100); 97 listens once
// its goals are done; 100 searches when it is time, plays a patrol animation when it wants one and otherwise goes to
// scare (126) or talk to (168) what it found, walking the corners (a lap remembered as event 22); 137 talks while the
// phrase plays, then goes on listening (97) or patrolling (100); 151 waits out its timer (43); 168 asks the other
// groundskeeper to talk (message 549) and listens (97), or waits (151) when it was asked.
void entityStrategyPinataAnimalIdGuardTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (FlagAt(actor, kBodyStopGuarding) != 0) {
    DoSomething(ActorStrategy(actor));
    return;
  }
  entityStrategyPinataAnimalGuard_s& guard = strategy->_guard;
  switch (strategy->subState) {
    case kSubStateDone:
      DoSomething(strategy);
      return;
    case kSubStateStart: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
      }
      return;
    }
    case kSubStateListen:
      if (GoalListEmpty(mind)) {
        AddTransitionThenStand(mind, kTransitionListen);
      }
      return;
    case kSubStateWalkOn: {
      entityStrategyPinataAnimalIdGuard_meSearchIfNeeded(strategy);
      if (guard.playPatrolAnim != 0) {
        mePlayPatrolAnimation(strategy, actor, mind);
        return;
      }
      if (guard.pinataToScare != nullptr) {
        entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateScare);
      } else if (guard.gkToGreet != nullptr) {
        guard.isGreeter = 1;
        entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateTalk);
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0 || !GoalListEmpty(mind)) {
        return;
      }
      // The next corner round the garden (one way round the inner corners, the other way round the outer ones); the
      // corner it started from completes a lap.
      const uint32_t inner = guard.clockwise;
      const int32_t next = static_cast<int32_t>(inner == 0 ? 7u : 1u) + guard.currentCorner;
      const int32_t corner = next % 8;
      const int32_t start = inner == 0 ? 4 : 0;
      avatar::avatarInst_s* owner = Actor(strategy);
      guard.currentCorner = corner;
      if (corner == start) {
        requirements::requirementsMemoryRememberEvent(kEventPatrolled, owner, owner, 1);
      }
      meAimForCorner(strategy);
      return;
    }
    case kSubStateTalking:
      if (GoalListEmpty(mind)) {
        bool talk = guard.speechStarted == 0;
        if (!talk) {
          pinataactor::pinataactorSpeechPhrase_s* phrase = guard.speechPhrase;
          talk = phrase != nullptr && pinataactor::pinataactorSpeechPhraseIsAudioActive(phrase) != 0;
        }
        if (talk) {
          AddTransitionThenStand(mind, kTransitionTalk);
        } else {
          uint32_t next = kSubStateWalkOn;
          if (support::supportPinataMsg_Send_FinishedTalking(guard.gkToGreet, 0) != 0 && guard.isGreeter != 0) {
            next = kSubStateListen;
          }
          entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, next);
          if (guard.speechPhrase != nullptr) {
            pinataactor::pinataactorSpeechPhraseRelease(guard.speechPhrase);
            guard.speechPhrase = nullptr;
          }
        }
      }
      if (guard.speechPhrase != nullptr) {
        pinataactor::pinataactorSpeechPhraseTick(guard.speechPhrase, StepOf(actor));
      }
      return;
    case kSubStateWait: {
      if (!IsSet(guard.searchTimer)) {
        return;
      }
      const float left = guard.searchTimer - StepOf(actor);
      const float timer = std::max(left, 0.0f);
      guard.searchTimer = timer;
      if (timer == 0.0f) {
        entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateDone);
      }
      return;
    }
    case kSubStateTalk: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (guard.isGreeter != 0) {
        entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWait);
        return;
      }
      MsgSay msg;
      obj::objMsgInit(&msg.header, kMsgSay);
      msg.speaker = actor;
      msg.asking = 0;
      msg.phrase = 0;
      msg.answer = 0;
      actor::SendMsg(guard.gkToGreet, &msg.header);
      entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateListen);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82466880, entityStrategyPinataAnimalIdGuardTick);

// entityStrategyPinataAnimalIdGuardMessage(strategy, msg): an avatar going away (160, 316, 317) is forgotten as the
// guard's target, scare, talker or the last of them; losing the target, scare or talker sends it back to patrolling
// (100). The anim events scare or fight the animal (80), or turn to the talker and start the phrase (83). An answer to
// a talk (550) shrugs and patrols when refused, else listens (97) or talks (137). Another groundskeeper's talk (549)
// is answered with a talk of its own (a different phrase when there is more than one) while walking or patrolling,
// refused in the other talking sub states, and makes the guard talk (137) when it ended.
void entityStrategyPinataAnimalIdGuardMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t id = msg->id;
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalGuard_s& guard = strategy->_guard;
  if (id == 160 || id == 316 || id == 317) {
    avatar::avatarInst_s* gone = reinterpret_cast<MsgAvatarGone*>(msg)->avatar;
    bool lost = false;
    if (gone == guard.objectToGuard) {
      lost = true;
      guard.objectToGuard = nullptr;
    }
    if (gone == guard.pinataToScare) {
      lost = true;
      guard.pinataToScare = nullptr;
    }
    if (gone == guard.pinataScared) {
      guard.pinataScared = nullptr;
    }
    if (gone == guard.gkToGreet) {
      lost = true;
      guard.gkToGreet = nullptr;
    }
    if (gone == guard.gkGreeted) {
      guard.gkToGreet = nullptr;  // Retail quirk: the last talker clears the talker, not itself.
    }
    if (lost && strategy->subState != static_cast<int32_t>(kSubStateWalkOn)) {
      entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
    }
    return;
  }
  if (id == kMsgAnimEvent) {
    const uint16_t event = reinterpret_cast<MsgAnimEvent*>(msg)->event->kind;
    if (event == kAnimEventScare) {
      if (guard.pinataToScare != nullptr) {
        meScareOrFightPinata(strategy);
      }
    } else if (event == kAnimEventTalk) {
      avatar::avatarInst_s* talker = guard.gkToGreet;
      if (talker == nullptr || guard.speechStarted != 0) {
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(talker, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      const char* phraseAid = PhraseAid(static_cast<uint32_t>(guard.conversation));
      if (phraseAid != nullptr) {
        pinataactor::pinataactorSpeechPhrase_s* phrase = pinataactor::pinataactorSpeechPhraseInit(phraseAid);
        guard.speechPhrase = phrase;
        pinataactor::pinataactorSpeechPhraseStartSpeaking(phrase, actor, 1);
      }
      guard.speechStarted = 1;
    }
    return;
  }
  if (id == kMsgTalkAnswer) {
    auto* answer = reinterpret_cast<MsgTalkAnswer*>(msg);
    if (answer->refused != 0) {
      AddTransitionThenStand(mind, kTransitionShrug);
      entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
      return;
    }
    if (strategy->subState != static_cast<int32_t>(kSubStateListen)) {
      answer->listened = 0;
      return;
    }
    entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, guard.isGreeter != 0 ? kSubStateWalkOn : kSubStateTalking);
    answer->listened = 1;
    return;
  }
  if (id != kMsgSay) {
    return;
  }
  auto* say = reinterpret_cast<MsgSay*>(msg);
  if (say->asking == 0) {
    entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateTalking);
    return;
  }
  switch (strategy->subState) {
    case kSubStateStart:
    case kSubStateWalkOn: {
      avatar::avatarInst_s* talker = say->speaker;
      const int32_t previous = guard.conversation;
      guard.isGreeter = 0;
      guard.gkToGreet = talker;
      const uint16_t phrases = PhraseList()->listSize;
      uint32_t phrase = support::supportPinataSpeechphraseListGetPhraseId(kTagGroundskeeper, previous);
      while (phrase == say->phrase && phrases > 1) {
        phrase = support::supportPinataSpeechphraseListGetPhraseId(kTagGroundskeeper, guard.conversation);
      }
      guard.conversation = static_cast<int32_t>(phrase);
      entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateTalk);
      say->answer = 1;
      return;
    }
    case kSubStateListen:
    case kSubStateScare:
    case kSubStateTalking:
    case kSubStateWait:
    case kSubStateTalk:
      say->answer = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82466E28, entityStrategyPinataAnimalIdGuardMessage);

// entityStrategyPinataAnimalIdGuardCanDo(strategy): 1 for a groundskeeper in the garden that is not busy (given
// something to do without being busy), else 0.
float entityStrategyPinataAnimalIdGuardCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (!IsGroundskeeper(actor) || FlagAt(actor, kBodyInGarden) == 0) {
    return 0.0f;
  }
  if (FlagAt(actor, kBodyOccupied) != 0 && FlagAt(actor, kBodyBusy) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_824665D8, entityStrategyPinataAnimalIdGuardCanDo);

// entityStrategyPinataAnimalIdGuardInit(strategy): the actor's timer scalar set to 1; the guard starts in sub state 91,
// or 126 with an animal to scare already.
void entityStrategyPinataAnimalIdGuardInit(entityStrategyPinataAnimalInst_s* strategy) {
  Actor(strategy)->_timer.scalar = 1.0f;
  avatar::avatarInst_s* target = strategy->_guard.pinataToScare;
  strategy->_guard.speechPhrase = nullptr;
  entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, target == nullptr ? kSubStateStart : kSubStateScare);
}
DETIP_NATIVE(sub_824667B8, entityStrategyPinataAnimalIdGuardInit);

// entityStrategyPinataAnimalIdGuardRelease(strategy): the scared animal let go; one the guard was talking to (sub
// states 168, 137, 97, or 151 with a talker) is told the talk is finished; the speech phrase released and the sub
// state cleared.
void entityStrategyPinataAnimalIdGuardRelease(entityStrategyPinataAnimalInst_s* strategy) {
  meCheckForUnscaredPinata(strategy);
  const int32_t subState = strategy->subState;
  if (subState == 168 || subState == 137 || subState == 97 || (subState == 151 && strategy->_guard.gkToGreet != nullptr)) {
    support::supportPinataMsg_Send_FinishedTalking(strategy->_guard.gkToGreet, 1);
  }
  if (strategy->_guard.speechPhrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(strategy->_guard.speechPhrase);
    strategy->_guard.speechPhrase = nullptr;
  }
  strategy->subState = 0;
}
DETIP_NATIVE(sub_824667F0, entityStrategyPinataAnimalIdGuardRelease);

// entityStrategyPinataAnimalIdGuardIntendToDo(strategy): the target offered (taken) decides, by its tag class: an
// animal (class 0, or a ruffian tag of class 2) to scare; a house, a sign, a toy pod or a prop (5, 6, 18, 27) to go to
// while the guard is not busy, telling the scene (message 326). Without a target the guard wants to guard unless it is
// busy; a busy guard is no longer busy and answers 0.
float entityStrategyPinataAnimalIdGuardIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_guard.pinataToScare = nullptr;
  if (target == nullptr) {
    if (static_cast<int32_t>(strategy->_strategy.previousStrategyId) == kStrategyIdRuffianIntrude) {
      strategy->_guard.objectToGuard = nullptr;
    }
  } else {
    const uint32_t kind = target->_pinata.tagClass;
    if (kind == 0 || (kind == 2 && IsRuffianTag(target->_pinata.tag))) {
      strategy->_guard.pinataToScare = target;
      return 1.0f;
    }
    if (kind != 5 && kind != 6 && kind != 18 && kind != 27) {
      return 0.0f;
    }
  }
  if (FlagAt(actor, kBodyBusy) != 0) {
    FlagAt(actor, kBodyBusy) = 0;
    return 0.0f;
  }
  if (target != nullptr) {
    MsgGuardSentTo msg;
    obj::objMsgInit(&msg.header, kMsgGuardSentTo);
    msg.guard = actor;
    msg.tag = actor->_pinata.tag;
    msg.target = target;
    scene::sceneObjMsgSendToAllInScene(target->scene, &msg.header);
    strategy->_guard.objectToGuard = target;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_82466630, entityStrategyPinataAnimalIdGuardIntendToDo);

// entityStrategyPinataAnimalIdGuard_meSearchIfNeeded(strategy): when the search timer runs out the guard searches and
// the timer starts again; when the patrol timer has run out too, it may want to patrol (the parameters' chance) for
// the next patrol interval.
void entityStrategyPinataAnimalIdGuard_meSearchIfNeeded(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalGuard_s& guard = strategy->_guard;
  bool search = false;
  if (IsSet(guard.searchTimer)) {
    const float left = guard.searchTimer - StepOf(actor);
    guard.searchTimer = std::max(left, 0.0f);
    search = guard.searchTimer == 0.0f;
  }
  const float patrol = guard.animTimer - StepOf(actor);
  guard.animTimer = patrol;
  const GuardParams* params = Params(strategy);
  if (!search) {
    return;
  }
  entityStrategyPinataAnimalIdGuard_meDoSearch(strategy);
  guard.searchTimer = params->searchInterval;
  const bool patrolDue = !(patrol > 0.0f);
  if (!patrolDue) {
    return;
  }
  const float roll = RandomUnitStep();
  if (roll < params->patrolChance) {
    guard.playPatrolAnim = 1;
    guard.animTimer = params->patrolInterval;
  }
}
DETIP_NATIVE(sub_824677E0, entityStrategyPinataAnimalIdGuard_meSearchIfNeeded);

// entityStrategyPinataAnimalIdGuard_meDoSearch(strategy): around the guard, the closest animal it should scare and,
// while it has no target, the closest groundskeeper to talk to; neither the same as last time.
void entityStrategyPinataAnimalIdGuard_meDoSearch(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  entityStrategyPinataAnimalGuard_s& guard = strategy->_guard;
  // Retail quirk: without a stats record the radius is read from guest address 0 + 1296.
  const float radius = *stats::statsCommonGetSearchRadius(JuiceStats(actor));
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  // The original passes more registers (and the filter's address); the search reads the scene, the avatar and f1,
  // and filters with meCustomSearchShouldBeScared itself.
  avatar::avatarInst_s* scared = scene::sceneSearchFindClosestScaryAvatar(scene, actor, radius);
  KeepFound(guard.pinataToScare, guard.pinataScared, scared);
  if (guard.objectToGuard != nullptr) {
    return;
  }
  avatar::avatarInst_s* talker = scene::meFindClose(scene, actor, &pos, 1, scene::meMatchPinataClass, &kTalkerClass, &kNoSearchFlags, 0, radius, nullptr, 1, meCustomSearchIsGroundskeeper, nullptr, nullptr);
  KeepFound(guard.gkToGreet, guard.gkGreeted, talker);
}
DETIP_NATIVE(sub_824678F8, entityStrategyPinataAnimalIdGuard_meDoSearch);

// entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, subState): leaving the start for the walk moves the guard
// on to the next corner (one step on the inner round, seven on the outer). The start takes the next corner the
// guards share and heads there; the walk lets the scared animal go, resets the timers and heads for the corner. The
// scare freezes an animal that can be scared (not running 1211, available, and taking 1131): both become
// unavailable and the guard turns to it and scares it; otherwise it walks on. A pause delays the search; the talk
// says a phrase (549, walking on when it is refused) and waves; the walks to talk turn to the groundskeeper.
void entityStrategyPinataAnimalIdGuard_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  const GuardParams* params = Params(strategy);
  entityStrategyPinataAnimalGuard_s& guard = strategy->_guard;
  if (strategy->subState == static_cast<int32_t>(kSubStateStart) && subState == kSubStateWalkOn) {
    const int32_t corner = guard.currentCorner + (guard.clockwise != 0 ? 1 : 7);
    guard.currentCorner = corner % 8;
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateStart: {
      guard.conversation = -1;
      guard.pinataToScare = nullptr;
      guard.pinataScared = nullptr;
      const int32_t corner = g_nextGuardCorner + 4;
      g_nextGuardCorner = corner;
      guard.gkToGreet = nullptr;
      guard.gkGreeted = nullptr;
      const uint32_t inner = g_nextGuardInner == 0 ? 1u : 0u;
      g_nextGuardInner = inner;
      guard.playPatrolAnim = 0;
      guard.clockwise = inner;
      guard.currentCorner = corner % 8;
      meAimForCorner(strategy);
      return;
    }
    case kSubStateWalkOn:
      meCheckForUnscaredPinata(strategy);
      guard.playPatrolAnim = 0;
      guard.gkToGreet = nullptr;
      guard.searchTimer = params->searchInterval;
      guard.animTimer = params->patrolInterval;
      meAimForCorner(strategy);
      return;
    case kSubStateScare: {
      avatar::avatarInst_s* victim = guard.pinataToScare;
      entityStrategyPinataAnimalInst_s* victimStrategy = ActorStrategy(victim);
      actor::actorBodyInst_s* victimBody = ActorBody(victim);
      const int32_t running = static_cast<int32_t>(victimStrategy->_strategy.strategyId);
      guard.pinataScared = victim;
      if ((victimBody->_flag.bitArray.base[1] & 1) == 0 && running != kStrategyIdBeingScared && support::supportPinataMsg_Send_IsAvailableForInteraction(victim) != 0 && entityStrategyPinataSelectorTryToDo(victimStrategy, kStrategyIdScared, &victimStrategy->_selector) != 0) {
        support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(Actor(strategy), 1);
        support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(guard.pinataToScare, 1);
        actor::actorMindGoalListClear(mind);
        ml::mlVec pos;
        avatar::avatarPosGet(guard.pinataToScare, &pos);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
        AddTransitionThenStand(mind, kTransitionScare);
        return;
      }
      entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
      return;
    }
    case kSubStateWait:
      guard.searchTimer = kTalkSearchDelay;
      return;
    case kSubStateTalk: {
      guard.gkGreeted = guard.gkToGreet;
      if (guard.isGreeter != 0) {
        const uint32_t phrase = support::supportPinataSpeechphraseListGetPhraseId(kTagGroundskeeper, guard.conversation);
        avatar::avatarInst_s* listener = guard.gkToGreet;
        guard.conversation = static_cast<int32_t>(phrase);
        MsgSay msg;
        obj::objMsgInit(&msg.header, kMsgSay);
        msg.speaker = actor;
        msg.asking = 1;
        msg.phrase = phrase;
        msg.answer = 0;
        actor::SendMsg(listener, &msg.header);
        if (msg.answer == 0) {
          entityStrategyPinataAnimalIdGuard_meSetSubState(strategy, kSubStateWalkOn);
          return;
        }
      }
      ml::mlVec pos;
      avatar::avatarPosGet(guard.gkToGreet, &pos);
      actor::actorMindGoalListClear(mind);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionThenStand(mind, kTransitionWave);
      return;
    }
    case kSubStateListen:
    case kSubStateTalking:
      TurnToAvatar(mind, guard.gkToGreet);
      guard.speechStarted = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824672C8, entityStrategyPinataAnimalIdGuard_meSetSubState);

}  // namespace detip::native::entity
