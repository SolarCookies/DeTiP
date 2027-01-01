// entity_strategy_pinata_animal_id_interactwithhelper, native: the InteractWithHelper strategy: an animal goes to a
// helper and responds to what the helper does. Investigate's CanDo sits here too, as in stage 1.

#include <bit>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/pinataactor/pinataactor.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/table/table_types.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kMsgAnimalGone = 591;
constexpr uint32_t kMsgWillInteract = 589;  // +4 the animal; +8 set by a helper that will interact
constexpr uint32_t kMsgHelperAnswer = 590;  // +4 what the helper did
constexpr uint32_t kMsgInteractTime = 489;  // +20 answered: the time the target has left

constexpr int32_t kStrategyIdInteractWithHelper = 1133;
constexpr uint32_t kStrategyIdAttack = 1141;
constexpr int32_t kStrategyIdWander = 1235;
constexpr float kBlockTime = 10.0f;  // 0x8210A9F4
constexpr float kGiveUpTime = 30.0f;  // 0x820E74F4

// The sub states.
constexpr int32_t kSubStateDone = 1;
constexpr int32_t kSubStateAttack = 8;
constexpr int32_t kSubStateDisappointed = 40;
constexpr int32_t kSubStateEnd = 43;
constexpr int32_t kSubStateApproach = 59;
constexpr int32_t kSubStateRunAway = 88;
constexpr int32_t kSubStateInvestigate = 89;
constexpr int32_t kSubStateStart = 90;
constexpr int32_t kSubStateFlyOff = 94;
constexpr int32_t kSubStateAct = 108;
constexpr int32_t kSubStateScared = 126;
constexpr int32_t kSubStateWait = 134;
constexpr int32_t kSubStateTaunt = 138;
constexpr int32_t kSubStateRespond = 152;
constexpr int32_t kSubStateListen = 153;
constexpr int32_t kSubStateWalkAway = 163;

// The helper's kinds of action (the record's helperReaction): none, and the special one.
constexpr int32_t kKindNone = 1;
constexpr int32_t kKindSpecial = 13;
constexpr uint32_t kActionNone = 9;

// The helper search of the IntendToDo: pinata class 2 within 150 units (the guest's search flags at 0x820DA098).
constexpr int32_t kHelperClass = 2;
constexpr float kHelperRange = 150.0f;  // 0x82161730
constexpr scene::scenePinataSearchFlags_s kHelperSearchFlags = {0x800, 4, 0};

constexpr uint32_t kLandAnywhere = 7;
constexpr uint32_t kLandRegionAny = 3;
constexpr int32_t kRegionGarden = 3;

constexpr float kScaredSeconds = 10.0f;   // 0x8210A9F4
constexpr float kApproachUrgency = 1.5f;  // 0x820F5AA8
constexpr float kShortWait = 3.0f;        // 0x8212B3DC
constexpr float kListenWait = 2.0f;       // 0x820E6F80
constexpr float kLandMin = 20.0f;         // 0x8215C718
constexpr float kLandMax = 40.0f;         // 0x820E6E9C
constexpr float kLandRadius = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0: 0.8
constexpr float kSulkSeconds = 60.0f;     // 0x821611C0
constexpr float kHalfTurn = std::bit_cast<float>(0x40490FDBu);  // 0x8216123C: pi
constexpr float kWalkAway = 10.0f;        // 0x8210A9F4

// The responses an animal picks by its aggression level (0x820E6E2C: 5, 6, 7, 8, 9; the sixth word, 14, the guest's
// next data, when no weight matched), then the statuses a response index stands for (0x820E6E40: 14 to 18) and the
// guest's data after them, which an index from the response table past 4 reads.
constexpr uint32_t kResponseStates[] = {5, 6, 7, 8, 9, 14};
constexpr uint32_t kResponseStatuses[] = {14, 15, 16, 17, 18, 10, 5, 11, 12, 13, 0x10000BDB};
constexpr uint32_t kResponses = 5;

// objMsg_e 589: whether the helper will interact with the animal.
struct MsgWillInteract {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;  // +0x04
  int32_t answer;                    // +0x08
};

// objMsg_e 489: the time the target has left before it may interact again (+20).
struct MsgInteractTime {
  obj::objMsg_s header;
  uint32_t unknown_04[4];
  float timeLeft;  // +0x14
};

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdInteractWithHelper_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

// The helper told the interaction's status: the response the animal picked.
void TellStatus(entityStrategyPinataAnimalInteractWithHelper_s* record) {
  support::supportPinataMsg_Send_InteractionStatus(record->helper, static_cast<uint32_t>(record->reaction));
}

// The move to the helper: mask 3, urgency 1.5, failing when it cannot match the helper's move mode, the rest as the
// default context.
void ApproachContext(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy) {
  DefaultMoveContext(context, strategy);
  context->moveMask = 3;
  context->urgency = kApproachUrgency;
  context->failIfCantMatchTargetMoveMode = 1;
}

}  // namespace

// meIsTargetValid(target): 1 for a type 2 avatar whose stats let helpers interact, that is available for interaction
// and answers message 489 with no time left (not above 0); else 0. Without stats the original reads near guest address
// 0; natively that counts as not letting helpers interact.
static int32_t meIsTargetValid(avatar::avatarInst_s* target) {
  if (target->_pinata.tagClass != kTagClassType2) {
    return 0;
  }
  stats::statsActorAnimal_s* stats = ActorStats(target);
  if (stats == nullptr || *stats::statsActorAnimalGetHelpersMayInteract(stats) == 0 || support::supportPinataMsg_Send_IsAvailableForInteraction(target) == 0) {
    return 0;
  }
  MsgInteractTime msg{};
  obj::objMsgInit(&msg.header, kMsgInteractTime);
  actor::SendMsg(target, &msg.header);
  return msg.timeLeft > 0.0f ? 0 : 1;
}
DETIP_NATIVE(sub_82470738, meIsTargetValid);

// meSelectResponse(actor): the sub state of the animal's response to a helper: a roll of 1 to 100 against the five
// weights of its aggression level (the pinata workspace's interact animal action table), the first response whose
// running total reaches the roll (14 when none does).
static uint32_t meSelectResponse(avatar::avatarInst_s* actor) {
  const table::tableInteractWeights_s* table = scene::appSceneGetPinataTables(actor->scene)->interactAnimalAction;
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(actor);
  const float unit = actor::RandomUnit();
  const uint8_t* row = table->rows[static_cast<uint32_t>(level - 1)].weights;
  uint32_t weights[kResponses];
  for (uint32_t i = 0; i < kResponses; ++i) {
    weights[i] = row[i];
  }
  const uint32_t roll = static_cast<uint32_t>(static_cast<int32_t>(unit * 100.0f + 1.0f));
  uint32_t total = 0;
  uint32_t response = 0;
  while (response < kResponses) {
    total += weights[response];
    if (roll <= total) {
      break;
    }
    ++response;
  }
  return kResponseStates[response];
}
DETIP_NATIVE(sub_824704A0, meSelectResponse);

// meGetWalkAwayWp(helper, actor, out): the point 10 units from the animal straight away from its helper (the direction
// to the helper on the ground, turned half round).
static void meGetWalkAwayWp(Ptr<avatar::avatarInst_s>* helperRef, avatar::avatarInst_s* actor, mlVec* out) {
  avatar::avatarInst_s* helper = *helperRef;
  mlVec pos;
  mlVec helperPos;
  mlVec away;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarPosGet(helper, &helperPos);
  pos = {helperPos.x - pos.x, 0.0f, helperPos.z - pos.z};
  ml::mlVecRotateYaw(&away, &pos, kHalfTurn);
  ml::mlVecSetLength(out, &away, kWalkAway);
  avatar::avatarPosGet(actor, &pos);
  *out += pos;
}
DETIP_NATIVE(sub_82470800, meGetWalkAwayWp);

// entityStrategyPinataAnimalIdInteractWithHelperExitInterrupted(strategy): the helper told the animal is gone (message
// 591); the strategy ends (48).
void entityStrategyPinataAnimalIdInteractWithHelperExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgAnimalGone);
  actor::SendMsg(strategy->_interactWithHelper.helper, &msg);
  strategy->subState = kSubStateInterrupted;
}
DETIP_NATIVE(sub_8246FD18, entityStrategyPinataAnimalIdInteractWithHelperExitInterrupted);

// entityStrategyPinataAnimalIdInteractWithHelper_meFindHelperCallback(context, target): the helper search's filter.
int32_t entityStrategyPinataAnimalIdInteractWithHelper_meFindHelperCallback(void* context, avatar::avatarInst_s* target) {
  return meIsTargetValid(target);
}
DETIP_NATIVE(sub_824707F8, entityStrategyPinataAnimalIdInteractWithHelper_meFindHelperCallback);

// entityStrategyPinataAnimalIdInvestigateCanDo(strategy) (InteractWithHelper's too): 1 for an animal in the garden
// without a parent to keep near whose paths are not failing, else 0.
float entityStrategyPinataAnimalIdInvestigateCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (ActorBodyFlags(actor)[kFlagInGarden] != 0 && static_cast<avatar::avatarInst_s*>(strategy->_parent.currentParent) == nullptr && support::supportPinataAStarHasPathingFailedLots(actor) == 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_824708E8, entityStrategyPinataAnimalIdInvestigateCanDo);

// entityStrategyPinataAnimalIdInteractWithHelperInit(strategy): the interaction's state reset (nothing heard from the
// helper yet, 30 seconds to give up), InteractWithHelper blocked for 10 seconds, and the search starts (sub state 90).
void entityStrategyPinataAnimalIdInteractWithHelperInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalInteractWithHelper_s& record = strategy->_interactWithHelper;
  record.intitialAction = 1;
  record.hasHelperTurned = 0;
  record.isHelperWaitingForApproach = 0;
  record.flyApproachTimer = 0.0f;
  record.helperReaction = kKindNone;
  record.followTimer = kGiveUpTime;
  record.reaction = 1;
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdInteractWithHelper, kBlockTime);
  SetSubState(strategy, kSubStateStart);
}
DETIP_NATIVE(sub_8246F3F8, entityStrategyPinataAnimalIdInteractWithHelperInit);

// entityStrategyPinataAnimalIdInteractWithHelperIntendToDo(strategy): 1 when the animal has a helper that will interact
// with it: the target offered (taken) when it is valid, else a helper meFindClose finds within 150 units, told the
// animal wants to interact (message 589) and answering yes; else 0. The helper is kept in the record.
float entityStrategyPinataAnimalIdInteractWithHelperIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  entityStrategyPinataAnimalInteractWithHelper_s& record = strategy->_interactWithHelper;
  record.helper = nullptr;
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (offered != nullptr && meIsTargetValid(offered) != 0) {
    record.helper = offered;
  }
  if (static_cast<avatar::avatarInst_s*>(record.helper) == nullptr) {
    const int32_t helperClass = kHelperClass;
    avatar::avatarInst_s* found = scene::meFindClose(scene, actor, nullptr, 1, scene::meMatchPinataClass, &helperClass, &kHelperSearchFlags, 0, kHelperRange, nullptr, 1, entityStrategyPinataAnimalIdInteractWithHelper_meFindHelperCallback, nullptr, nullptr);
    record.helper = found;
    if (found == nullptr) {
      return 0.0f;
    }
  }
  avatar::avatarInst_s* helper = record.helper;
  MsgWillInteract msg{};
  obj::objMsgInit(&msg.header, kMsgWillInteract);
  msg.animal = actor;
  actor::SendMsg(helper, &msg.header);
  return msg.answer != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8246F2E8, entityStrategyPinataAnimalIdInteractWithHelperIntendToDo);

// entityStrategyPinataAnimalIdInteractWithHelperMessage(strategy, msg): the helper going away (160, or taken away, 316
// and 317) is forgotten; the helper's answers (590) are recorded: 3 it approached, 4 it waved, 5 and 10 to 13 the
// action it does (kept as its kind). A cancel (591) goes to sub state 1.
void entityStrategyPinataAnimalIdInteractWithHelperMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  entityStrategyPinataAnimalInteractWithHelper_s& record = strategy->_interactWithHelper;
  const uint32_t id = msg->id;
  if (id == 316 || id == 317) {
    if (record.helper == MsgAvatar(msg)) {
      record.helper = nullptr;
    }
    return;
  }
  if (id == 160) {
    avatar::avatarInst_s* helper = record.helper;
    if (helper != nullptr && MsgAvatar(msg) == helper) {
      record.helper = nullptr;
    }
    return;
  }
  if (id == kMsgAnimalGone) {
    SetSubState(strategy, kSubStateDone);
    return;
  }
  if (id != kMsgHelperAnswer) {
    return;
  }
  const uint32_t kind = reinterpret_cast<entityStrategyMsgWord_s*>(msg)->value;
  switch (kind) {
    case 3:
      record.isHelperWaitingForApproach = 1;
      return;
    case 4:
      record.hasHelperTurned = 1;
      return;
    case 5:
    case 10:
    case 11:
    case 12:
    case 13:
      record.helperReaction = static_cast<int32_t>(kind);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246FC28, entityStrategyPinataAnimalIdInteractWithHelperMessage);

// entityStrategyPinataAnimalIdInteractWithHelper_meGoToStateForAction(actor, mind, body, action): the response
// played: 5 cheer, 6 taunt, 7 flirt, 8 a random learnt trick (requested of the body; 0 when it knows none), 9 stand
// and wait 3 seconds. 1 unless the trick was missing.
int32_t entityStrategyPinataAnimalIdInteractWithHelper_meGoToStateForAction(avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, uint32_t action) {
  constexpr float kWaitSeconds = 3.0f;  // 0x8212B3DC
  switch (action) {
    case 5:
      AddTransitionGoal(mind, kTransitionCheer);
      return 1;
    case 6:
      AddTransitionGoal(mind, kTransitionTaunt);
      return 1;
    case 7:
      AddTransitionGoal(mind, kTransitionFlirt);
      return 1;
    case 8: {
      const uint32_t trick = support::supportPinataAnimalTricksSelectRandomLearntTrick(actor);
      if (trick == 0) {
        return 0;
      }
      reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->_tricks.requestedTrick = static_cast<int32_t>(trick);
      AddTransitionGoal(mind, kTransitionPerformTrick);
      return 1;
    }
    case 9:
      AddGoal(mind, kGoalGetStanding);
      AddWaitSeconds(mind, kWaitSeconds);
      return 1;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_824705C0, entityStrategyPinataAnimalIdInteractWithHelper_meGoToStateForAction);

// entityStrategyPinataAnimalIdInteractWithHelperTick(strategy): with no helper the animal picks something else;
// otherwise it keeps the helper among the avatars its body looks at and looks at it (outside the start, 90). By sub
// state: 59 approaches the helper while it stays in the garden (a flier that hovers takes off, 94, once its approach
// timer runs out), then investigates (89) once it approached, waits (134) while there is time to give up, else is
// disappointed (40); 152 picks its response by its aggression level (run away 88, scared 126, walk away 163, attack
// 8, taunt 138), or is disappointed once the helper has no action (1); 153 asks for the response (108) once the helper
// waved, or is disappointed; 126 is scared off for 10 seconds; 8 attacks; 163 walks away and wanders; the rest go on
// once their goals are done.
void entityStrategyPinataAnimalIdInteractWithHelperTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalInteractWithHelper_s& record = strategy->_interactWithHelper;
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* helper = record.helper;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (helper == nullptr) {
    DoSomething(strategy);
    return;
  }
  ds::dsList2_s* looks = &reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->pinataBody._deflect.anticipatedContacts;
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(looks)) = helper;
  if (strategy->subState != kSubStateStart) {
    entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, helper);
  }
  const auto goalsDone = [mind] { return GoalListEmpty(mind); };
  switch (strategy->subState) {
    case kSubStateDone:
    case kSubStateEnd:
      DoSomething(strategy);
      return;
    case kSubStateAttack:
      if (support::supportPinataActorTryToAttack(actor, record.helper, kStrategyIdAttack, 0) == 0) {
        SetSubState(strategy, kSubStateEnd);
      }
      TellStatus(&record);
      return;
    case kSubStateDisappointed:
      if (goalsDone()) {
        SetSubState(strategy, kSubStateEnd);
      }
      return;
    case kSubStateApproach: {
      const uint32_t flies = (JuiceFlags(actor) >> 1) & 1u;
      if (support::supportPinataAvatarGetGardenRegionAtPosition(helper) != kRegionGarden) {
        actor::actorMindGoalListClear(mind);
        DoSomething(strategy);
        return;
      }
      if (std::bit_cast<uint32_t>(record.followTimer) != 0) {
        RunDown(&record.followTimer, actor);
      }
      uint32_t reached = 0;
      const int32_t moved = entityStrategyPinataAnimalMoveTickX(strategy, &reached);
      if (moved == 0) {
        if (reached == 0) {
          SetSubState(strategy, kSubStateEnd);
        }
        return;
      }
      if (reached == 0) {
        SetSubState(strategy, kSubStateEnd);
        return;
      }
      if (flies != 0 && BodyFlags(body)[kFlagHovers] != 0 && std::bit_cast<uint32_t>(record.flyApproachTimer) != 0) {
        if (RunDown(&record.flyApproachTimer, actor) == 0.0f) {
          SetSubState(strategy, kSubStateFlyOff);
          return;
        }
      }
      if (meIsTargetValid(helper) == 0) {
        SetSubState(strategy, kSubStateEnd);
        return;
      }
      if (record.isHelperWaitingForApproach != 0) {
        SetSubState(strategy, kSubStateInvestigate);
        return;
      }
      SetSubState(strategy, record.followTimer > 0.0f ? kSubStateWait : kSubStateDisappointed);
      return;
    }
    case kSubStateRunAway:
      if (goalsDone()) {
        TellStatus(&record);
        SetSubState(strategy, kSubStateEnd);
      }
      return;
    case kSubStateInvestigate:
      if (goalsDone()) {
        SetSubState(strategy, kSubStateListen);
      }
      return;
    case kSubStateStart:
      SetSubState(strategy, kSubStateApproach);
      return;
    case kSubStateFlyOff:
      if (goalsDone()) {
        DoSomething(strategy);
      }
      return;
    case kSubStateAct:
      if (goalsDone()) {
        SetSubState(strategy, kSubStateRespond);
      }
      return;
    case kSubStateScared: {
      mlVec pos;
      avatar::avatarPosGet(record.helper, &pos);
      support::supportPinataMsg_Send_SetScared(actor, &pos, record.helper, 1, kScaredSeconds);
      TellStatus(&record);
      DoSomething(strategy);
      return;
    }
    case kSubStateWait:
      if (goalsDone()) {
        SetSubState(strategy, kSubStateApproach);
      }
      return;
    case kSubStateTaunt:
      if (goalsDone()) {
        SetSubState(strategy, kSubStateWalkAway);
      }
      return;
    case kSubStateRespond: {
      if (record.helperReaction == kKindNone) {
        if (goalsDone()) {
          SetSubState(strategy, kSubStateDisappointed);
        }
        return;
      }
      const table::tableInteractResponses_s* table = scene::appSceneGetPinataTables(actor->scene)->interactAnimalResponse;
      const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(actor);
      const uint32_t column = record.helperReaction == kKindSpecial ? 4u : 1u;
      const uint32_t index = table->levels[static_cast<uint32_t>(level - 1)].responses[column];
      const uint32_t response = kResponseStatuses[index];
      record.reaction = static_cast<int32_t>(response);
      switch (response) {
        case 14:
          SetSubState(strategy, kSubStateRunAway);
          return;
        case 15:
          SetSubState(strategy, kSubStateScared);
          return;
        case 16:
          SetSubState(strategy, kSubStateWalkAway);
          return;
        case 17:
          SetSubState(strategy, kSubStateAttack);
          return;
        case 18:
          SetSubState(strategy, kSubStateTaunt);
          return;
        default:
          return;
      }
    }
    case kSubStateListen:
      if (record.hasHelperTurned != 0) {
        record.intitialAction = static_cast<int32_t>(meSelectResponse(actor));
        SetSubState(strategy, kSubStateAct);
        return;
      }
      if (goalsDone()) {
        SetSubState(strategy, kSubStateDisappointed);
      }
      return;
    case kSubStateWalkAway:
      if (goalsDone()) {
        TellStatus(&record);
        if (TryToDo(strategy, kStrategyIdWander) == 0) {
          DoSomething(strategy);
        }
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246F470, entityStrategyPinataAnimalIdInteractWithHelperTick);

// entityStrategyPinataAnimalIdInteractWithHelper_meSetSubState(strategy, subState): leaving 108 tells the helper the
// action taken. 8 and 126 clear the goals; 40 looks disappointed; 59 gets up and approaches the helper (urgency 1.5,
// the parameters' approach time as the hover timer); 88 and 134 wait 3 seconds (88 clearing the goals first); 89
// turns to the helper and investigates it (status 2); 94 lands anywhere and sulks a minute; 108 turns to the helper and
// acts (9, no action, when there is none to take); 138 taunts twice; 152 waits 10 seconds and 153 two; 163 waits 3
// seconds and turns to the way point it walks away to.
void entityStrategyPinataAnimalIdInteractWithHelper_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  entityStrategyPinataAnimalInteractWithHelper_s& record = strategy->_interactWithHelper;
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::avatarInst_s* helper = record.helper;
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (strategy->subState == kSubStateAct && helper != nullptr) {
    support::supportPinataMsg_Send_InteractionStatus(helper, static_cast<uint32_t>(record.intitialAction));
  }
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateAttack:
    case kSubStateScared:
      actor::actorMindGoalListClear(mind);
      return;
    case kSubStateDisappointed:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kSubStateApproach: {
      const auto* params = reinterpret_cast<const InteractWithHelperParams*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdInteractWithHelper));
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, kGoalGetStanding);
      entityStrategyPinataAnimalMoveContext_s context;
      ApproachContext(&context, strategy);
      entityStrategyPinataAnimalMoveToActorX(&context, record.helper);
      record.flyApproachTimer = params->approachTime;
      return;
    }
    case kSubStateRunAway:
      actor::actorMindGoalListClear(mind);
      AddWaitSeconds(mind, kShortWait);
      return;
    case kSubStateInvestigate: {
      actor::actorMindGoalListClear(mind);
      mlVec pos;
      avatar::avatarPosGet(helper, &pos);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddTransitionThenStand(mind, kTransitionInvestigate);
      support::supportPinataMsg_Send_InteractionStatus(record.helper, 2);
      return;
    }
    case kSubStateFlyOff: {
      actor::actorMindGoalListClear(mind);
      const Ptr<ds::dsHandleUnit_s> noTarget = nullptr;
      support::supportPinataActorMindGoalAdd_LandAtTargetX(mind, static_cast<int32_t>(kLandAnywhere), &noTarget, 0, static_cast<int32_t>(kLandRegionAny), kLandMin, kLandMax, kLandRadius);
      AddLandAnywhere(mind, kSulkSeconds, 1);
      return;
    }
    case kSubStateAct:
      actor::actorMindGoalListClear(mind);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, helper, kShortWait);
      if (entityStrategyPinataAnimalIdInteractWithHelper_meGoToStateForAction(actor, mind, body, static_cast<uint32_t>(record.intitialAction)) != 0) {
        AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
        return;
      }
      record.intitialAction = static_cast<int32_t>(kActionNone);
      SetSubState(strategy, kSubStateAct);
      return;
    case kSubStateWait:
      AddWaitSeconds(mind, kShortWait);
      return;
    case kSubStateTaunt:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionTaunt);
      AddTransitionThenStand(mind, kTransitionTaunt);
      return;
    case kSubStateRespond:
      AddWaitSeconds(mind, kScaredSeconds);
      return;
    case kSubStateListen:
      AddWaitSeconds(mind, kListenWait);
      return;
    case kSubStateWalkAway: {
      actor::actorMindGoalListClear(mind);
      AddWaitSeconds(mind, kShortWait);
      mlVec away;
      meGetWalkAwayWp(&record.helper, actor, &away);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &away, 0);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246FD78, entityStrategyPinataAnimalIdInteractWithHelper_meSetSubState);

}  // namespace detip::native::entity
