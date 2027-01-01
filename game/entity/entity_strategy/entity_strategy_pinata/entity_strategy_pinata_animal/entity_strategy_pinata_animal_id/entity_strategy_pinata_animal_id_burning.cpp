// entity_strategy_pinata_animal_id_burning, native: the Burning strategy: an animal on fire runs about until it is put
// out.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/astar/astar_types.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The animals burning now (the strategies' file static at 0x83DBE1B8).
uint32_t burningCount = 0;

// The emitter runtime the fire effect is inserted with (the guest's shared runTime at 0x83EA04C0, written just before
// each use).
avatar::dbOpCodeRunTime_s fireRunTime{};

constexpr uint32_t kRunTimeHasScale = 64;

constexpr int32_t kStrategyBurning = 1060;
constexpr int32_t kStrategyPutOut = 1147;      // tried once the fire is out when the body's +1045 is set
constexpr uint32_t kBodyBurning = 1042;        // body flag
constexpr uint32_t kBodyPutOutByPlayer = 1045; // body flag
constexpr uint32_t kJuiceFlies = 2;            // the juice's hasFlagsTo bit: it flies
constexpr uint32_t kAbilityA = 3;
constexpr uint32_t kAbilityB = 17;
constexpr uint32_t kEmotionScared = 36;
constexpr uint32_t kMsgCanBeHeartbroken = 568;  // +4 the answer
constexpr uint32_t kMsgPutOut = 264;

constexpr uint32_t kStateGiveUp = 40;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateFly = 57;
constexpr uint32_t kStateRun = 125;

constexpr float kBurnRange = 5.0f;
constexpr float kBurnLeast = 15.0f;
constexpr float kHeartbreakSeconds = 25.0f;
constexpr float kLandWithin = 60.0f;
constexpr float kFireScale = 6.0f;
constexpr float kPathFailBlock = 10.0f;
constexpr int32_t kLandFlyRegion = 3;

constexpr float kSizeFactor = 2.0f;
constexpr float kNearest = 16.0f;
constexpr float kFarthest = 128.0f;
constexpr float kMargin = 64.0f;
constexpr float kFullTurn = std::bit_cast<float>(0x40C90FDBu);  // 2 pi
constexpr float kSector = std::bit_cast<float>(0x3EC90FDBu);    // pi / 8
constexpr int32_t kSectorSteps = 8;
constexpr uint32_t kRegionPerimeter = 3;

// objMsg_e 568: whether the avatar can be heartbroken (+4 answered).
struct entityMsgCanBeHeartbroken_s {
  obj::objMsg_s header;
  int32_t answer;
};

// The surfaces fire does not burn on (water and the like).
bool IsFireproofSurface(uint32_t surface) {
  return surface == 13 || surface == 16 || surface == 23 || surface == 24;
}

// The low end of the meander range less twice the animal's size, kept between 16 and 128.
float MeanderLeast(avatar::avatarInst_s* actor, float meanderMin) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float size = body->actor->scale.z * body->radius;
  const float fromSize = meanderMin - size * kSizeFactor;
  const float low = std::max(fromSize, kNearest);
  return std::min(std::max(0.0f, low), kFarthest);
}

}  // namespace

// entityStrategyPinataAnimalIdBurningCanDo(strategy): 0 on the surfaces fire cannot spread on (13, 16, 23, 24) or for
// an animal whose paths keep failing, else 1.
float entityStrategyPinataAnimalIdBurningCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const uint32_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStarWorkspace(actor->scene), &pos);
  if (IsFireproofSurface(surface)) {
    return 0.0f;
  }
  const uint32_t failed = support::supportPinataAStarHasPathingFailedLots(Actor(strategy));
  return failed != 0 ? 0.0f : 1.0f;
}
DETIP_NATIVE(sub_824433C8, entityStrategyPinataAnimalIdBurningCanDo);

// entityStrategyPinataAnimalIdBurningRelease(strategy): the abilities fire took (3 and 17) given back, the body's
// +1042 flag cleared, the fire's emitter released, the other boxes told and the count of burning animals lowered.
void entityStrategyPinataAnimalIdBurningRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityA, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityB, 1);
  BodyFlag(actor, kBodyBurning) = 0;
  const uint32_t emitter = strategy->_burning.unknown_00;
  if (emitter != 0) {
    avatar::avatarEmitterReleaseFromRef(actor, emitter);
    strategy->_burning.unknown_00 = 0;
  }
  pinataactor::pinataactorNetSyncSendBurning(actor, 0);
  const uint32_t count = burningCount;
  burningCount = count - (count != 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_82443670, entityStrategyPinataAnimalIdBurningRelease);

// entityStrategyPinataAnimalIdBurningMessage(strategy, msg): put out (264), the animal recovers (sub state 43).
void entityStrategyPinataAnimalIdBurningMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (static_cast<int32_t>(msg->id) != static_cast<int32_t>(kMsgPutOut)) {
    return;
  }
  entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateDone);
}
DETIP_NATIVE(sub_82443AC8, entityStrategyPinataAnimalIdBurningMessage);

// entityStrategyPinataAnimalIdBurning_mePathIgnoreAddAllCanBreakThrough(actor): a burning animal's path ignores what it
// can break through within a radius from its meander range: the range's low end less twice its size, kept between 16
// and 128, plus 64, at most 128.
void entityStrategyPinataAnimalIdBurning_mePathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor) {
  float meanderMin = 0.0f;
  float meanderMax = 0.0f;
  stats::statsActorMovementGetMeander(&ActorStats(actor)->movement, &meanderMin, &meanderMax);
  const float clamped = MeanderLeast(actor, meanderMin);
  const float padded = clamped + kMargin;
  const float radius = std::min(padded, kFarthest);
  support::supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, radius, 0);
}
DETIP_NATIVE(sub_82444130, entityStrategyPinataAnimalIdBurning_mePathIgnoreAddAllCanBreakThrough);

// entityStrategyPinataAnimalIdBurningInit(strategy): the animal catches fire: no reluctant surfaces crossed, burning
// for 15 to 20 seconds, running (flying when it flies), two abilities switched off, scared (fully for the tags 32, 39
// and 40, less for the rest), the other players told, heartbroken for 25 seconds when it can be, and counted among the
// burning animals.
void entityStrategyPinataAnimalIdBurningInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  pinataactor::PinataActorOf(actor)->rampageHits = 0;
  if (reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  }
  strategy->idTimer = RandomUnit() * kBurnRange + kBurnLeast;
  const uint32_t flies = JuiceOf(actor)->runtime.hasFlagsTo & kJuiceFlies;
  entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, flies != 0 ? kStateFly : kStateRun);
  BodyFlag(body, kBodyBurning) = 1;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityA, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityB, 0);
  const int32_t tag = actor->_pinata.tag;
  entityMsgSetEmotion_s scared;
  obj::objMsgInit(&scared.header, kMsgSetEmotion);
  if (tag == 39 || tag == 40 || tag == 32) {
    scared.amount = 1;
    scared.emotion = kEmotionScared;
  } else {
    scared.emotion = kEmotionScared;
    scared.amount = -1;
  }
  SendToAvatar(actor, &scared.header);
  pinataactor::pinataactorNetSyncSendBurning(actor, 1);
  entityMsgCanBeHeartbroken_s query;
  obj::objMsgInit(&query.header, kMsgCanBeHeartbroken);
  SendToAvatar(actor, &query.header);
  if (query.answer != 0) {
    support::supportPinataMsg_Send_SetHeartbroken(actor, kHeartbreakSeconds);
  }
  ++burningCount;
}
DETIP_NATIVE(sub_824434A0, entityStrategyPinataAnimalIdBurningInit);

// meSelectAndGoToDestination(strategy, mind, actor): the burning animal runs off in a random direction: a free place
// in a sector of pi / 8 around a random angle, from its meander range's low end less twice its size (kept between 16
// and 128) out to 64 more (at most 128, at least twice its stand space and one more), tried again out to the garden's
// own reach (+32). Its stand space is its scale times its radius plus the length of its hit sphere's offset through
// its basis. It ignores what it can break through and runs there without slowing, moving close when it fails. 1 when
// it found a place, else 0.
uint32_t meSelectAndGoToDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor) {
  stats::statsActorCommon_s* owner = ActorStats(actor);
  app::appScene_s* scene = actor->scene;
  const astar::aStarSurfaceTable_s* source = &scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject)->surfaces;
  garden::gardenMain_s* garden = scene::scenePinataGetGarden(scene);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float space = pinataactor::StandSpace(body);
  float meanderMin = 0.0f;
  float meanderMax = 0.0f;
  stats::statsActorMovementGetMeander(&owner->movement, &meanderMin, &meanderMax);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  actor::actorBodyInst_s* own = ActorBody(actor);
  const float size = own->actor->scale.z * own->radius;
  const float least = MeanderLeast(actor, meanderMin);
  const float padded = least + kMargin;
  const float spaced = space * kSizeFactor + least;
  const float roomy = spaced + 1.0f;
  const float most = std::max(roomy, std::min(padded, kFarthest));
  const float angle = ml::mlRndAngle(0.0f, kFullTurn);
  app::appScene_s* holder = garden::gardenMainGetScene(JuiceOf(actor)->garden);
  scene::sceneRegion_s* perimeter = scene::sceneRegionWorkspaceFindFirstOfKind(scene::appSceneGetRegionWorkspace(holder), kRegionPerimeter);
  bool found = false;
  for (uint32_t pass = 0; pass < 2 && !found; ++pass) {
    const float farthest = pass == 0 ? most : static_cast<float>(garden::gardenMainGetReach(garden));
    found = support::supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, &pos, angle, kSector, kSectorSteps, least, farthest, size, space, perimeter, nullptr, &pos, 0, pass, 0, source, 0) != 0;
  }
  if (!found) {
    return 0;
  }
  entityStrategyPinataAnimalIdBurning_mePathIgnoreAddAllCanBreakThrough(actor);
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.decel = 0;
  context.finishWhenStationary = 0;
  context.makeDestinationSafe = 0;
  context.moveCloseWhenFail = 1;
  context.ignoreCloseEnoughCheck = 1;
  meMoveToPosition(&context, &pos);
  return 1;
}
DETIP_NATIVE(sub_82443E20, meSelectAndGoToDestination);

// entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, state): giving up (40) stands and looks disappointed,
// done (43) clears the goals; flying (57) takes off, flies about for 15 to 20 seconds and lands within 60; running
// (125) gets standing quickly and runs to a random place, or gives up when there is none.
void entityStrategyPinataAnimalIdBurning_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = MindThroughBody(actor);
  strategy->subState = static_cast<int32_t>(state);
  for (;;) {
    switch (state) {
      case kStateGiveUp:
        actor::actorMindGoalListClear(mind);
        AddGoal(mind, actor::actorMindGoalId_GetStanding);
        AddTransitionThenStand(mind, kTransitionDisappoint);
        return;
      case kStateDone:
        actor::actorMindGoalListClear(mind);
        return;
      case kStateFly: {
        actor::actorMindGoalListClear(mind);
        GoalAs<actor::actorMindGoal_GetFlying_s>(AddGoal(mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
        support::supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind);
        support::supportPinataActorMindGoalAdd_FlyAroundX(mind, RandomUnit() * kBurnRange + kBurnLeast);
        auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
        land->extra.runOnlyIfLastGoalFailed = 0;
        land->extra.canLandOnReluctantSurface = 1;
        land->extra._common.flyRegion = kLandFlyRegion;
        land->extra.timeOutTimer = kLandWithin;
        return;
      }
      case kStateRun:
        actor::actorMindGoalListClear(mind);
        AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
        if (meSelectAndGoToDestination(strategy, mind, actor) != 0) {
          return;
        }
        actor = Actor(strategy);
        mind = MindThroughBody(actor);
        strategy->subState = kStateGiveUp;
        state = kStateGiveUp;
        continue;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82443AE0, entityStrategyPinataAnimalIdBurning_meSetSubState);

// entityStrategyPinataAnimalIdBurningTick(strategy): the fire effect started once (scaled by the animal's model scale
// times its scale, times 6), the burn timer counted down (while its bits are not 0); running, the animal stops in water
// (surfaces 13, 16, 23 and 24), gives up when the fire is out or its paths keep failing (the strategy blocked for 10
// seconds), and runs on to a new place when it arrives. Once its goals finish it moves on, and when done it is put out
// (strategy 1147, when the player did it) or picks something else.
void entityStrategyPinataAnimalIdBurningTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->_burning.unknown_00 == 0) {
    const auto* params = static_cast<const entityStrategyPinataAnimalIdBurningParams_s*>(static_cast<const void*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyBurning)));
    fireRunTime.flags = 0;
    fireRunTime.scale = (actor->_model.scale.x * actor->scale.x) * kFireScale;
    fireRunTime.flags = kRunTimeHasScale;
    uint8_t aid[stats::kAidSize];
    asset::statsCommonGetStatsAidFromTag(params->fireTag, aid);
    strategy->_burning.unknown_00 = avatar::avatarEmitterInsertFromAidVolumes(actor, aid, 0xFFFFFFFFu, 0, &fireRunTime);
  }
  float& burnTimer = strategy->idTimer;
  if (std::bit_cast<uint32_t>(burnTimer) != 0) {
    const float left = burnTimer - actor->_timer.secs;
    burnTimer = std::max(left, 0.0f);
  }
  uint32_t result = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateRun: {
      if (!(burnTimer > 0.0f)) {
        entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      const uint32_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStarWorkspace(actor->scene), &pos);
      if (IsFireproofSurface(surface)) {
        entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateDone);
        return;
      }
      entityStrategyPinataAnimalIdBurning_mePathIgnoreAddAllCanBreakThrough(actor);
      if (entityStrategyPinataAnimalMoveTickX(strategy, &result) == 0) {
        return;
      }
      if (result == 0 && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) != 0) {
        entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyBurning, kPathFailBlock);
        entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateGiveUp);
        return;
      }
      entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateRun);
      return;
    }
    case kStateFly:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateGiveUp);
      }
      return;
    case kStateGiveUp:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdBurning_meSetSubState(strategy, kStateDone);
      }
      return;
    case kStateDone:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(actor, kBodyPutOutByPlayer) != 0 && TryToDo(strategy, kStrategyPutOut) != 0) {
        return;
      }
      DoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824436F8, entityStrategyPinataAnimalIdBurningTick);

// The animals burning now, as the water flower reads it inline (native only).
uint32_t entityStrategyPinataAnimalGetBurningCount() {
  return burningCount;
}

}  // namespace detip::native::entity
