// entity_strategy_pinata_animal_id_approachgarden, native: the ApproachGarden strategy: a wild animal walks up to the
// garden along the garden's way points.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/tags/tags.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr uint32_t kNoAlert = 0xFFFFFFFFu;

constexpr int32_t kSubStateStamp = 43;
constexpr int32_t kSubStateLand = 57;
constexpr int32_t kSubStateAppear = 135;
constexpr int32_t kSubStateTravel = 146;
constexpr int32_t kSubStateWaitAtBoundary = 151;
constexpr int32_t kSubStateWaitForAlert = 157;
constexpr int32_t kSubStateSightedAlert = 158;
constexpr int32_t kSubStateRecordSighting = 159;

constexpr uint32_t kStrategyApproachGarden = 1052;
constexpr int32_t kStrategyIdAfterApproach = 1099;
constexpr int32_t kStrategyIdAfterApproachToo = 1235;
constexpr uint32_t kRequirementsApproach = 25;
constexpr uint32_t kInterruptApproach = 0x10000080;
constexpr uint32_t kCharacter = 383;
constexpr uint32_t kMsgSighted = 403;
constexpr uint32_t kMsgIsSpeciesNew = 659;   // the ui's answer whether the species is still to be shown (+8)
constexpr uint32_t kStatSpeciesSighted = 29;
constexpr uint32_t kRegionGarden = 2;
constexpr uint32_t kBoundaryType = 3;
constexpr int32_t kLandFlyRegion = 2;
constexpr uint32_t kLiveChannel = 6;

// The body flags of this file, by their guest offset.
constexpr uint32_t kBodyApproaching = 1046;
constexpr uint32_t kBodyBlocked = 1062;  // the body cannot move on
constexpr uint32_t kBodyInWater = 1139;
constexpr uint32_t kBodyInAir = 1140;
constexpr uint32_t kBodyTired = 1120;

constexpr float kStuckSeconds = 20.0f;
constexpr float kLandSeconds = 60.0f;
constexpr float kFadeInSeconds = 2.0f;
constexpr float kLookSeconds = 30.0f;
constexpr float kStuckCheckSeconds = 8.0f;
constexpr float kStuckDistance = 10.0f;

// objMsg_e 659: whether a species is still to be shown by the ui ({tag, answer}).
struct entityMsgIsSpeciesNew_s {
  obj::objMsg_s header;
  int32_t tag;      // +0x04
  int32_t answer;   // +0x08 nonzero: still to be shown
};

// The generator's record of the actor's species when it is a plain species (class 0) and usable, else null.
generator2::generator2ActivationData_s* SpeciesRecord(avatar::avatarInst_s* actor) {
  const int32_t tag = actor->_pinata.tag;
  generator2::generator2ActiveList_s* species = scene::scenePinataGetGenerator(actor->scene)->activeList;
  if (support::supportPinataTagClassify(tag) != 0) {
    return nullptr;
  }
  generator2::generator2ActivationData_s* record = &species->activeData[tags::SpeciesOf(tag)];
  return record->isUsable != 0 ? record : nullptr;
}

bool IsRuffian(avatar::avatarInst_s* actor) {
  const int32_t tag = actor->_pinata.tag;
  return (tag >= 390 && tag <= 393) || tag == 403;
}

// The approach's way point sub state by its mode: 145 for modes 0 and 2, 144 for mode 3, else 147.
uint32_t ApproachSubState(const entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t mode = strategy->_approachGarden.approachMode;
  if (mode == 0 || mode == 2) {
    return 145;
  }
  if (mode == 3) {
    return 144;
  }
  return 147;
}

// The stuck check of the approach: every 8 seconds the animal's position is compared with the last one; one that moved
// less than 10 is warped to its path point and lands (146). The timer runs only while its bits are not 0.
void TickStuckCheck(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, ml::mlVec* pos) {
  entityStrategyPinataAnimalApproachGarden_s& approach = strategy->_approachGarden;
  if (std::bit_cast<uint32_t>(approach.pathTimer) == 0) {
    return;
  }
  const float left = approach.pathTimer - actor->_timer.secs;
  approach.pathTimer = std::max(left, 0.0f);
  if (!(approach.pathTimer == 0.0f)) {
    return;
  }
  avatar::avatarPosGet(actor, pos);
  const ml::mlVec& last = approach.lastPos;
  const float distance = Distance(last, *pos);
  if (distance < kStuckDistance) {
    support::supportPinataActorPosWarp(actor, &approach.finalDestination);
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStandingQuick);
    strategy->subState = kSubStateTravel;
  }
  approach.lastPos = *pos;
  approach.pathTimer = kStuckCheckSeconds;
}

}  // namespace

// entityStrategyPinataAnimalIdApproachGardenRelease(strategy): the way point hub let go, the body's +1046 flag
// cleared, the strategy's hub handle compared against the targets' handle workspace (its answer dropped).
void entityStrategyPinataAnimalIdApproachGardenRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  app::appScene_s* scene = actor->scene;
  strategy->subState = 0;
  garden::gardenWayPointsFinishedWithHub(JuiceOf(actor)->garden, actor->objectInstance._id.complete.id);
  BodyFlag(body, kBodyApproaching) = 0;
  ds::dsHandleUnit_s* handle = strategy->_approachGarden.handle;
  ds::dsHandleCompare(scene::scenePinataGetTargetGroups(app::appSceneGetPinata(scene))->handleWorkspace, &handle);
  strategy->_approachGarden.handle = handle;
}
DETIP_NATIVE(sub_8243E150, entityStrategyPinataAnimalIdApproachGardenRelease);

// entityStrategyPinataAnimalIdApproachGarden_meTickApproach(actor, strategy) (name proposed): a plain species (class 0)
// with approach requirements (25) has its species record marked as past its obstacle; then the approach ticks on its
// way points, in sub state 145 (modes 0 and 2), 144 (mode 3) or 147.
static void entityStrategyPinataAnimalIdApproachGarden_meTickApproach(avatar::avatarInst_s* actor, entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t tag = actor->_pinata.tag;
  generator2::generator2ActiveList_s* species = scene::scenePinataGetGenerator(actor->scene)->activeList;
  if (support::supportPinataTagClassify(tag) == 0) {
    generator2::generator2ActivationData_s* record = &species->activeData[tags::SpeciesOf(tag)];
    if (record->isUsable != 0 && requirements::requirementsExist(tag, kRequirementsApproach) != 0) {
      record->hasPassedObstacle = 1;
    }
  }
  entityStrategyPinataAnimalVertexPathsTickApproach(strategy, ApproachSubState(strategy));
}
DETIP_NATIVE(sub_8243E9B0, entityStrategyPinataAnimalIdApproachGarden_meTickApproach);

// entityStrategyPinataAnimalIdApproachGardenInit(strategy): the animal starts hidden and gets on its vertex path. When
// it can, it has appeared (its start point recorded), crosses boundaries as its mind allows, leaves the draw lists
// until it is seen, and starts the 20 second stuck timer from where it is. Without a path its species is no longer
// appearing and the animal leaves the scene (unless it waits in the delete list).
void entityStrategyPinataAnimalIdApproachGardenInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalApproachGarden_s& approach = strategy->_approachGarden;
  AddTransitionGoal(mind, kTransitionHidden);
  ds::dsHandleUnit_s* handle = approach.handle;
  if (entityStrategyPinataAnimalVertexPathsGetOnSpecific(strategy, &handle, static_cast<uint32_t>(approach.approachMode), 1, &approach.finalDestination) != 0) {
    generator2::generator2GeneratorSetAnimalAppearedSuccessfully(actor, 1);
    ml::mlVec& start = approach.startPoint;
    avatar::avatarPosGet(actor, &start);
    if (entityMindPinataAnimalInstGetWillCrossBoundarySurface(EntityAnimalMindOf(mind)) != 0) {
      avatar::avatarInst_s* mindActor = mind->actor;
      const uint32_t type = mindActor->_pinata.tagClass;
      uint32_t tired = 1;
      if ((type == 0 || type == 2) && ActorBody(mindActor) != nullptr) {
        tired = BodyFlag(mindActor, kBodyTired);
      }
      entityMindPinataAnimal_meAdjustSurfaceCosts(reinterpret_cast<entityMindPinataAnimalInst_s*>(mind), reinterpret_cast<entityMindPinataAnimalInst_s*>(mind)->willCrossReluctantSurfaces, 0, tired == 0 ? 1u : 0u);
    }
    strategy->subState = kSubStateAppear;
    avatar::avatarDrawRemoveFromLists(actor, 0);
    BodyFlag(Actor(strategy), kBodyApproaching) = 1;
    approach.pathTimer = kStuckSeconds;
    approach.lastPos = start;
    approach.unblockAlert = kNoAlert;
    return;
  }
  generator2::generator2ActivationData_s* record = SpeciesRecord(actor);
  if (record != nullptr) {
    record->isAppearancePending = 0;
  }
  if (actor->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(actor->tickTreeNode.childPtr, actor);
    scene::meRemoveInst(actor);
  }
}
DETIP_NATIVE(sub_8243DFA0, entityStrategyPinataAnimalIdApproachGardenInit);

// entityStrategyPinataAnimalIdApproachGardenTick(strategy): the approach's sub states. Appearing (135) waits for the ui
// to have shown a new species, then fades the animal in and goes to the sighting (159) or on along its way points. The
// sighting raises the alert of a new species (158), counts it and clears its garden obstacle once the alert opened, and
// goes on once it was viewed (157). Travelling (146) ends at the path point (the animal leaves when it is nearer where
// it appeared); landing (57) finds a safe place in the garden; the wait at the boundary (151) puts it on safe ground
// and leaves once the mind is done or an interrupt came; then the animal picks what to do (43). Any other sub state
// follows the vertex paths, with the stuck check. Every tick sets the exit's non resident timer to 30 seconds.
void entityStrategyPinataAnimalIdApproachGardenTick(entityStrategyPinataAnimalInst_s* strategy) {
  ml::mlVec pos;
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalApproachGarden_s& approach = strategy->_approachGarden;
  const int32_t interrupted = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptApproach);
  const int32_t subState = strategy->subState;
  strategy->_exit.nonResidentTimer = kLookSeconds;
  switch (subState) {
    case 0:
      return;
    case kSubStateAppear: {
      entityMsgIsSpeciesNew_s msg;
      obj::objMsgInit(&msg.header, kMsgIsSpeciesNew);
      msg.tag = actor->_pinata.tag;
      msg.answer = 0;
      ui::uiSystemMessageHandler(&msg);
      if (msg.answer != 0) {
        return;
      }
      AnimalBody(actor)->pinataBody.urgency = kFadeInSeconds;
      avatar::avatarDrawAddToLists(actor, actor->scene);
      if (requirements::requirementsExist(actor->_pinata.tag, kRequirementsApproach) != 0) {
        entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateRecordSighting);
        return;
      }
      entityStrategyPinataAnimalVertexPathsTickApproach(strategy, ApproachSubState(strategy));
      return;
    }
    case kSubStateRecordSighting: {
      if (support::supportPinataPermissions_meIsInstClassUnlocked(actor) != 0) {
        entityStrategyPinataAnimalIdApproachGarden_meTickApproach(actor, strategy);
        return;
      }
      generator2::generator2ActivationData_s* record = SpeciesRecord(actor);
      if (record != nullptr && record->isBlocked != 0) {
        return;
      }
      entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateSightedAlert);
      return;
    }
    case kSubStateSightedAlert: {
      if (support::supportPinataPermissions_meIsInstClassUnlocked(actor) != 0) {
        entityStrategyPinataAnimalIdApproachGarden_meTickApproach(actor, strategy);
        return;
      }
      const uint32_t alert = approach.unblockAlert;
      if (alert == kNoAlert) {
        entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateRecordSighting);
        return;
      }
      if (ui::uiGameAlertCheckOpened(alert) == 0) {
        return;
      }
      // The lookup caches the tag over the name's first word, as the original does, so it takes the stats' name writable.
      const int32_t ownerTag = support::supportPinataTagGetFromName(const_cast<char*>(stats::statsActorCommonGetTagName(ActorStats(actor))));
      support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatSpeciesSighted, ownerTag, 1);
      garden::gardenObstacleRemoveForAvatar(scene::scenePinataGetGarden(actor->scene), actor);
      entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateWaitForAlert);
      return;
    }
    case kSubStateWaitForAlert:
      if (ui::uiGameAlertCheckViewed(approach.unblockAlert) == 0) {
        return;
      }
      approach.unblockAlert = kNoAlert;
      entityStrategyPinataAnimalIdApproachGarden_meTickApproach(actor, strategy);
      return;
    case kSubStateTravel:
      avatar::avatarPosGet(actor, &pos);
      if (DistanceSq(pos, approach.startPoint) < DistanceSq(pos, approach.finalDestination)) {
        scene::sceneAvatarRemoveInstX(actor);
        return;
      }
      if (BodyFlag(actor, kBodyBlocked) != 0) {
        entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateLand);
        return;
      }
      if (scene::sceneAStarGetNodeFromPosition(app::appSceneGetAStarWorkspace(actor->scene), &pos) == -1) {
        support::supportPinataActorPosWarp(actor, &approach.finalDestination);
      }
      entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateWaitAtBoundary);
      return;
    case kSubStateLand:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (BodyFlag(actor, kBodyBlocked) != 0) {
        entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateLand);
        return;
      }
      avatar::avatarPosGet(actor, &pos);
      if (scene::sceneAStarGetNodeFromPosition(app::appSceneGetAStarWorkspace(actor->scene), &pos) == -1) {
        if (support::supportPinataActorGetNearestSafeInRegion(Actor(strategy), &pos, kRegionGarden, 0, 0) != 0) {
          support::supportPinataActorPosWarp(actor, &pos);
          entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateWaitAtBoundary);
          return;
        }
        scene::sceneAvatarRemoveInstX(actor);
      }
      entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateWaitAtBoundary);
      return;
    case kSubStateWaitAtBoundary: {
      actor::actorBodyInst_s* body = ActorBody(actor);
      if (BodyFlag(body, kBodyInWater) == 0 && BodyFlag(body, kBodyInAir) == 0) {
        support::supportPinataActorGetNearestSafeInRegion(actor, &pos, kRegionGarden, 0, 1);
        support::supportPinataActorPosWarp(actor, &pos);
      }
      if (interrupted == 0 && !GoalListEmpty(mind)) {
        return;
      }
      entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, kSubStateStamp);
      return;
    }
    case kSubStateStamp:
      strategy->_visit.tutorialWaitTimer = 0.0f;
      if (TryToDo(strategy, kStrategyIdAfterApproach) != 0) {
        return;
      }
      if (IsRuffian(actor)) {
        scenecontrol::entitySceneControlPinataRuffiansDoSomething(strategy);
        return;
      }
      if (TryToDo(strategy, kStrategyIdAfterApproachToo) != 0) {
        return;
      }
      DoSomething(strategy);
      return;
    default:
      entityStrategyPinataAnimalVertexPathsInitApproach(strategy);
      TickStuckCheck(strategy, actor, mind, &pos);
      return;
  }
}
DETIP_NATIVE(sub_8243E1A0, entityStrategyPinataAnimalIdApproachGardenTick);

// entityStrategyPinataAnimalIdApproachGarden_meSendSightedAlert(actor, strategy) (name proposed): for a species not
// sighted before, the host's character announces it (its answer kept in the approach's alert) and the sighting is sent
// to the session; a known species has no alert. Whether an alert waits for its answer.
uint32_t entityStrategyPinataAnimalIdApproachGarden_meSendSightedAlert(avatar::avatarInst_s* actor, entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t& answer = strategy->_approachGarden.unblockAlert;
  if (support::supportPinataPermissions_meIsInstClassUnlocked(actor) != 0) {
    answer = kNoAlert;
    return answer != kNoAlert ? 1u : 0u;
  }
  stats::statsActorCommon_s* owner = ActorStats(actor);
  game::gameEventCharacterParams_s params{};
  params.automatic = 1;
  params.timed = 1;
  params.dismissable = 1;
  params.answer = &answer;
  game::gameEventSendCharacter(kCharacter, stats::statsActorCommonGetAid(owner), actor, &params, 0, 0, 0, -1, 0, -1, 0);
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &actor->objectInstance._id.complete, 0, 1);
  const uint32_t bits = net::netPackPinataCompressXUIDTo(buffer, stats::statsActorCommonGetAidAsXuid(owner), pinataactor::kGameIdBits);
  live::liveSessionGroupSendMessage(live::liveSessionsGetCurrent(), 2, 0xFFFFFFFFu, 1, kMsgSighted, kLiveChannel, 0, buffer, bits + pinataactor::kGameIdBits, 0);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return answer != kNoAlert ? 1u : 0u;
}
DETIP_NATIVE(sub_8243EA80, entityStrategyPinataAnimalIdApproachGarden_meSendSightedAlert);

// entityStrategyPinataAnimalIdApproachGarden_meSetSubState(strategy, subState): the visit slot stamp (43, the
// generator's current visit slot), a landing (57), the wait at the garden's boundary facing it (151; a ruffian takes
// the stamp instead), the sighting alert (158) and the sighting recorded in the species record (159).
void entityStrategyPinataAnimalIdApproachGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  generator2::generator2Generator_s* table = scene::scenePinataGetGenerator(actor->scene);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateWaitAtBoundary:
      if (!IsRuffian(actor)) {
        const auto* params = static_cast<const entityStrategyPinataAnimalIdApproachGardenParams_s*>(static_cast<const void*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyApproachGarden)));
        ml::mlVec pos;
        ml::mlVec boundary;
        avatar::avatarPosGet(actor, &pos);
        garden::gardenRegionGetClosestBoundaryPoint(app::appSceneGetRegionWorkspace(actor->scene), kBoundaryType, &pos, &boundary, 1);
        AddGoal(ActorMind(actor), actor::actorMindGoalId_GetStanding);
        support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &boundary, 0);
        AddWaitGoal(mind, params->waitMin, params->waitMax);
        return;
      }
      actor = Actor(strategy);
      table = scene::scenePinataGetGenerator(actor->scene);
      strategy->subState = kSubStateStamp;
      [[fallthrough]];
    case kSubStateStamp:
      strategy->_approachGarden.lastVisitSlot = table != nullptr && table->visitMan != nullptr ? table->visitMan->runtime.currVisitSlot : 0;
      return;
    case kSubStateLand: {
      auto* land = GoalAs<actor::actorMindGoal_LandAnywhere_s>(AddGoal(mind, actor::actorMindGoalId_LandAnywhere));
      land->extra.runOnlyIfLastGoalFailed = 0;
      land->extra.canLandOnReluctantSurface = 0;
      land->extra._common.flyRegion = kLandFlyRegion;
      land->extra.timeOutTimer = kLandSeconds;
      return;
    }
    case kSubStateSightedAlert:
      entityStrategyPinataAnimalIdApproachGarden_meSendSightedAlert(actor, strategy);
      return;
    case kSubStateRecordSighting: {
      generator2::generator2ActivationData_s* record = SpeciesRecord(actor);
      if (record != nullptr && requirements::requirementsExist(actor->_pinata.tag, kRequirementsApproach) != 0) {
        record->isBlocked = 1;
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8243EC18, entityStrategyPinataAnimalIdApproachGarden_meSetSubState);

}  // namespace detip::native::entity
