// entity_strategy_pinata_animal_id_coughupsweet, native: the CoughUpSweet strategy (whose CanDo, Init and
// ExitInterrupted other strategies share), and the retail only CrapSelf strategy (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_coughupsweet.cpp). The CrapSelf helpers that make
// and place the droppings (meCreateDropping, meFindCrapSpot) sit in the dastardosapproachsickanimal file, as the
// source map places them.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_halo.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kRegionGarden = 3;
constexpr int32_t kTagSweet = 1355;          // the sweet coughed up, and the dropping CrapSelf makes
constexpr int32_t kTagClassSweet = 35;
constexpr int32_t kStrategyIdCoughUp = 1168;
constexpr int32_t kSubStateCoughUp = 34;
constexpr int32_t kSubStateEnded = 48;

// The CrapSelf strategy (retail only): the animal looks dizzy under a halo, then walks to a spot and drops up to three
// droppings (tag 1355) while the budget has room.
constexpr int32_t kCrapCoughUp = 34;
constexpr int32_t kCrapDizzy = 41;
constexpr int32_t kCrapStop = 50;
constexpr int32_t kCrapHalo = 53;
constexpr int32_t kCrapWalk = 102;
constexpr int32_t kCrapDone = 132;
constexpr uint32_t kCrapMaxCount = 3;
constexpr int32_t kStrategyAfterCrap = 1140;
constexpr int32_t kCalloutCrap = 10;
constexpr uint32_t kFeelingDizzy = 0;        // the feeling whose halo the dizzy animal wears
constexpr uint32_t kHaloNameSize = 128;

constexpr uint32_t kMsgCrapQuery = 444;      // answered: +8 yes, +4 for how long
constexpr uint32_t kMsgCrapCancel = 624;     // answered: +4 no

constexpr float kDizzySeconds = 5.0f;        // 0x820E6E90
constexpr float kFarthest = 128.0f;          // 0x82161134
constexpr float kNearest = 16.0f;            // 0x8200843C
constexpr float kSizeFactor = 2.0f;          // 0x820E6F80
constexpr float kUrgency = 1.0f;             // 0x8215C734

// objMsg_e 444 as CrapSelf answers it.
struct entityMsgCrapQuery_s {
  obj::objMsg_s header;
  float time;        // +0x04
  uint32_t answer;   // +0x08
};

// objMsg_e 624 as CrapSelf answers it.
struct entityMsgCrapCancel_s {
  obj::objMsg_s header;
  uint32_t answer;   // +0x04
};

void SetCrapState(entityStrategyPinataAnimalInst_s* strategy, int32_t subState) {
  entityStrategyPinataAnimalIdCrapSelf_meSetSubState(strategy, static_cast<uint32_t>(subState));
}

entityBodyPinataHalo_s* Halo(actor::actorBodyInst_s* body) {
  return &EntityPinataBodyOf(body)->_halo;
}

}  // namespace

// entityStrategyPinataAnimalIdCoughUpSweetCanDo(strategy) (CrapSelf's too): 1 in the garden while the budget has room
// for the sweet, else 0.
float entityStrategyPinataAnimalIdCoughUpSweetCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (support::supportPinataAvatarGetGardenRegionAtPosition(Actor(strategy)) == kRegionGarden && garden::gardenBudgetGetIsTagAvailable(kTagSweet, kTagClassSweet) != 0) {
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82445EA8, entityStrategyPinataAnimalIdCoughUpSweetCanDo);

// entityStrategyPinataAnimalIdCoughUpSweetInit(strategy) (PestAttackHelper's too): a stand, the cough up transition and
// a wait until standing (sub state 34).
void entityStrategyPinataAnimalIdCoughUpSweetInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = ActorMind(Actor(strategy));
  strategy->subState = kSubStateCoughUp;
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionCoughUp);
}
DETIP_NATIVE(sub_82445F08, entityStrategyPinataAnimalIdCoughUpSweetInit);

// entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted(strategy) (PestCoughUpSmelly's too): a sour species (the
// original looks for "pest" in its name, tags::IsSour) blocks the cough up for its stats' harm delay (+2108); the
// strategy ends (sub state 48).
void entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t tag = actor->_pinata.tag;
  if (support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag)) {
    // Retail quirk: without a stats record the original reads guest address 2108; here the block is 0 seconds.
    stats::statsActorCommon_s* stats = ActorStats(actor);
    const float time = stats != nullptr ? *stats::statsActorAnimalGetPestHarmDelay(&stats->common) : 0.0f;
    entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyIdCoughUp, time);
  }
  strategy->subState = kSubStateEnded;
}
DETIP_NATIVE(sub_82446088, entityStrategyPinataAnimalIdCoughUpSweetExitInterrupted);

// entityStrategyPinataAnimalIdCrapSelfInit(strategy): the strategy starts in sub state 41.
void entityStrategyPinataAnimalIdCrapSelfInit(entityStrategyPinataAnimalInst_s* strategy) {
  SetCrapState(strategy, kCrapDizzy);
}
DETIP_NATIVE(sub_82446118, entityStrategyPinataAnimalIdCrapSelfInit);

// entityStrategyPinataAnimalIdCrapSelfMessage(strategy, msg): asked (444), the animal answers 1 and 5 seconds; 624
// gets 0.
void entityStrategyPinataAnimalIdCrapSelfMessage([[maybe_unused]] entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgCrapQuery) {
    auto* query = reinterpret_cast<entityMsgCrapQuery_s*>(msg);
    query->answer = 1;
    query->time = kDizzySeconds;
  } else if (id == kMsgCrapCancel) {
    reinterpret_cast<entityMsgCrapCancel_s*>(msg)->answer = 0;
  }
}
DETIP_NATIVE(sub_824462C0, entityStrategyPinataAnimalIdCrapSelfMessage);

// entityStrategyPinataAnimalIdCrapSelfTick(strategy): after the dizzy goals the halo goes; the stop leads to the end and
// the halo to the cough up; the walk to the spot ends in a halo again, or there too when it failed.
void entityStrategyPinataAnimalIdCrapSelfTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t result = 1;
  switch (strategy->subState) {
    case kCrapDizzy:
      if (GoalListEmpty(ActorMind(Actor(strategy)))) {
        SetCrapState(strategy, kCrapHalo);
      }
      return;
    case kCrapStop:
      SetCrapState(strategy, kCrapDone);
      return;
    case kCrapHalo:
      SetCrapState(strategy, kCrapCoughUp);
      return;
    case kCrapWalk:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) != 0 || result == 0) {
        SetCrapState(strategy, kCrapHalo);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82446120, entityStrategyPinataAnimalIdCrapSelfTick);

// entityStrategyPinataAnimalIdCrapSelf_meSetSubState(strategy, subState): the cough up drops one (and walks on) while
// the budget has room; dizzy plays the transition and a 5 second wait under the dizzy halo for 5 seconds (the feeling
// sent over the network); the halo goes and the crap callout plays while fewer than three were made; the walk goes to
// a spot in the animal's meander range (between its size and 128 away); done, it tries strategy 1140 or something
// else.
void entityStrategyPinataAnimalIdCrapSelf_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  app::appScene_s* scene = actor->scene;
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kCrapCoughUp:
      if (garden::gardenBudgetGetIsTagAvailable(kTagSweet, kTagClassSweet) == 0) {
        SetCrapState(strategy, kCrapDone);
        return;
      }
      meCreateDropping(actor);
      ++strategy->droppingsMade;
      SetCrapState(strategy, kCrapWalk);
      return;
    case kCrapDizzy: {
      char name[kHaloNameSize];
      CopyName(name, kHaloNameSize, entityBodyPinataAnimalFeelingRow(kFeelingDizzy)->haloAid);
      AddTransitionGoal(mind, kTransitionDizzied);
      AddWaitGoal(mind, kDizzySeconds, kDizzySeconds);
      entityBodyPinataHaloDestruct(Halo(body), scene);
      entityBodyPinataHaloShow(Halo(body), name, kDizzySeconds, scene);
      entityBodyPinataFeelingsNetSyncSendFeelingAndTime(actor, kFeelingDizzy, kDizzySeconds);
      strategy->droppingsMade = 0;
      return;
    }
    case kCrapStop:
      SetCrapState(strategy, kCrapDone);
      return;
    case kCrapHalo:
      if (strategy->droppingsMade >= kCrapMaxCount) {
        SetCrapState(strategy, kCrapDone);
        return;
      }
      entityBodyPinataHaloDestruct(Halo(body), scene);
      avatar::avatarCalloutExec(&actor->_callout, kCalloutCrap, nullptr, nullptr, actor, actor);
      support::supportPinataAvatarNetSyncCalloutExec(actor, kCalloutCrap);
      return;
    case kCrapWalk: {
      float nearest = 0.0f;
      float farthest = 0.0f;
      stats::statsActorMovementGetMeander(&ActorStats(actor)->movement, &nearest, &farthest);
      actor::actorBodyInst_s* sizeBody = ActorBody(actor);
      const float radiusMax = std::min(kFarthest, farthest);
      const float size = static_cast<avatar::avatarInst_s*>(sizeBody->actor)->scale.z * sizeBody->radius;
      const float fromSize = nearest - size * kSizeFactor;
      const float radiusMin = std::min(kFarthest, std::max(fromSize, kNearest));
      ml::mlVec spot;
      if (meFindCrapSpot(actor, &spot, radiusMin, radiusMax) == 0) {
        SetCrapState(strategy, kCrapStop);
        return;
      }
      entityStrategyPinataAnimalMoveContext_s context;
      DefaultMoveContext(&context, strategy);
      context.urgency = kUrgency;
      context.moveCloseWhenFail = 1;
      meMoveToPosition(&context, &spot);
      return;
    }
    case kCrapDone: {
      strategy->droppingsMade = 0;
      entityStrategyPinataAnimalInst_s* own = ActorStrategy(actor);
      if (entityStrategyPinataSelectorTryToDo(own, kStrategyAfterCrap, &own->_selector) == 0) {
        DoSomething(strategy);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824462F8, entityStrategyPinataAnimalIdCrapSelf_meSetSubState);

}  // namespace detip::native::entity
