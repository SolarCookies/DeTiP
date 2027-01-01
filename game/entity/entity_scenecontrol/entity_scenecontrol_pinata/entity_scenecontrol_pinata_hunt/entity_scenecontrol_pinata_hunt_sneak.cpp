// entity_scenecontrol_pinata_hunt_sneak, native: the sneaking phase of the pinata hunt scene controller, where the
// hunter creeps up on its prey from cover, looks around, and pounces or is spotted.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity::scenecontrol {

namespace {

using namespace hunt;
using Inst = entitySceneControlPinataHuntInst_s;
using MoveContext = entityStrategyPinataAnimalMoveContext_s;

// The sneak's modes (sneakMode).
constexpr uint32_t kSneakApproach = 0;
constexpr uint32_t kSneakInvestigate = 2;
constexpr uint32_t kSneakScared = 3;
constexpr uint32_t kSneakSpotted = 4;
constexpr uint32_t kSneakScarePrey = 5;
constexpr uint32_t kSneakPounce = 6;

constexpr uint32_t kSwitchHunting = 38;
constexpr int32_t kTagFlyingHunter = 21;
constexpr uint8_t kSurfaceWater = 19;
constexpr uint8_t kSurfaceSkippedByFlag2 = 24;
constexpr uint32_t kRegionBoundary = 3;

constexpr float kMoveSeconds = 5.0f;                                 // 0x820E6E90
constexpr float kLookDistance = 20.0f;                               // 0x8215C718
constexpr float kPounceAngle = 45.0f;                                // 0x820E74E4
constexpr float kLookLeft = std::bit_cast<float>(0xBF490FDBu);       // 0x82161510: -pi / 4
constexpr float kLookRight = std::bit_cast<float>(0x3F490FDBu);      // 0x821613E4: pi / 4
constexpr float kKeepAway = 2.5f;                                    // 0x820E75DC
constexpr float kHiddenEnough = std::bit_cast<float>(0x3E4CCCCDu);   // 0x820C92DC: 0.2
constexpr float kHiddenScore = 0.0625f;                              // 0x821611C8
constexpr float kNodeSpacing = 16.0f;                                // 0x8200843C
constexpr float kScareSeconds = 3.0f;                                // 0x8212B3DC

constexpr const char* kTransitionInvestigate = "supportPinataActorStateTransition_Investigate";
constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";

void entityScenecontrolPinataHuntSneak_meTurnPreyAway(Inst* inst);
void entityScenecontrolPinataHuntSneak_meSetMode(Inst* inst, uint32_t mode);
int32_t entityScenecontrolPinataHuntSneak_meSetNewTargets(Inst* inst);
void entityScenecontrolPinataHuntSneak_meScareNearbyAnimals(Inst* inst);
void entityScenecontrolPinataHuntSneak_meSetPathCost(Inst* inst, uint32_t flags, uint32_t raise);

// A turn to face goal toward `pos` with no time limit.
void TurnToFace(actor::actorMindInst_s* mind, const ml::mlVec* pos) {
  auto* const goal = AsGoal<actor::actorMindGoal_TurnToFacePoint_s>(support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, 0));
  goal->extra.tolerance = 0.0f;
}

// The flying hunter's hunting switch set here and on the other boxes.
void SetHuntingSwitch(Inst* inst, uint32_t on) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  if (hunter->_pinata.tag != kTagFlyingHunter) {
    return;
  }
  avatar::avatarModelSetSwitchState(hunter, kSwitchHunting, on);
  support::meSendSwitchState(inst->hunter, kSwitchHunting, on);
}

// The hunter's view of the prey through the hunter's A* surfaces.
bool HunterSeesPrey(Inst* inst) {
  return scene::sceneVisibilityAStarCheckFromAvatarToAvatar(inst->hunterAvatar, inst->preyAvatar, 1, nullptr, SurfaceTable(inst->hunter)) != 0;
}

// The A* exclusion zone around the hunt's centre put up (flags 28) or taken down (29) at the hunter's radius.
void SetExclusionZone(Inst* inst, bool up) {
  const entityScenePinataHuntHunterStats_s* const stats = inst->hunterStats;
  if (stats == nullptr) {
    return;
  }
  // IDA (0x823DFD1C, 0x823E03E8, 0x823E07E0): solid 1 (r6), near up (r7) and the data 28 or 29 (r8); r5 is unread.
  support::supportPinataAStarDoExclusionZoneCircle(inst->base.scene, &inst->exclusionZoneCentrePos, 0, 1, up ? 1u : 0u, up ? 28u : 29u, stats->sneak.tiptoeDist);
  inst->addedExclusionZoneAroundPrey = up ? 1u : 0u;
}

void SetSneakMode(Inst* inst, uint32_t mode) {
  entityScenecontrolPinataHuntSneak_meSetMode(inst, mode);
}

// Whether a mind has a goal; a hunt without its prey has no prey mind, which reads as no goal.
bool MindHasGoal(const actor::actorMindInst_s* mind) {
  return mind != nullptr && HasGoal(mind);
}

// The node of an A* graph by its index.
astar::aStarNodeData_s* GraphNode(astar::aStarData_s* data, uint32_t node) {
  return reinterpret_cast<astar::aStarNodeData_s*>(data->nodes.get() + data->nodeStride * node);
}

// The surface of an A* node: its override when set.
uint8_t NodeSurface(const astar::aStarNodeData_s* node) {
  return node->overrideSurface != 0 ? node->overrideSurface : node->surface;
}

// Whether the strategy looks at nothing and has nothing to look at next (its look at's +8 and +12, the strategy's +2692
// and +2696), as the scared sneak tests it.
bool LookAtIsFree(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_lookAt.current == nullptr && strategy->_lookAt.next == nullptr;
}

// entityScenecontrolPinataHuntSneak_meTurnPreyAway(inst): the prey drops what it does and moves away from the hunter:
// it turns to the point mirrored from the hunter through the prey (5 seconds), then pops its state.
void entityScenecontrolPinataHuntSneak_meTurnPreyAway(Inst* inst) {
  ml::mlVec preyPos;
  ml::mlVec hunterPos;
  avatar::avatarInst_s* const prey = inst->prey;
  actor::actorMindInst_s* const mind = Mind(prey);
  avatar::avatarPosGet(prey, &preyPos);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  const ml::mlVec away = preyPos - (hunterPos - preyPos);
  actor::actorMindGoalListClear(mind);
  auto* const move = AsGoal<actor::actorMindGoal_TurnToFacePoint_s>(actor::actorMindGoalAdd(mind, kGoalTurnToFacePoint));
  AddTransition(mind, kTransitionPopState);
  move->extra.tolerance = kMoveSeconds;
  move->extra.targetPosition = away;
}
DETIP_NATIVE(sub_823E0B40, entityScenecontrolPinataHuntSneak_meTurnPreyAway);

// entityScenecontrolPinataHuntSneak_meSetMode(inst, mode): the sneak's mode begun: investigating (2), the prey and
// hunter face each other and the hunter looks around (its look timer from its settings, turning a random way); scared
// (3), the animals near the hunt are scared; spotted (4), the prey faces the hunter, who stands; the prey scared off
// (5); the pounce (6), the hunter taunts. The flying hunter's hunting switch is on while investigating or scared.
void entityScenecontrolPinataHuntSneak_meSetMode(Inst* inst, uint32_t mode) {
  ml::mlVec preyPos;
  ml::mlVec hunterPos;
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  actor::actorMindInst_s* const preyMind = Mind(inst->prey);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  avatar::avatarPosGet(inst->prey, &preyPos);
  switch (mode) {
    case kSneakInvestigate: {
      SetHuntingSwitch(inst, 1);
      actor::actorMindGoalListClear(preyMind);
      TurnToFace(preyMind, &hunterPos);
      AddTransitionThenStand(preyMind, kTransitionInvestigate);
      actor::actorMindGoalListClear(hunterMind);
      TurnToFace(hunterMind, &preyPos);
      inst->sneakHideTimer = inst->hunterStats->sneak.hideTime;
      const uint32_t seed = NextRandomSeed();
      inst->sneakMode = mode;
      inst->sneakHideFacingAngle = static_cast<int32_t>(seed) > 0 ? kLookLeft : kLookRight;
      return;
    }
    case kSneakScared:
      SetHuntingSwitch(inst, 1);
      entityScenecontrolPinataHuntSneak_meScareNearbyAnimals(inst);
      break;
    case kSneakSpotted:
      SetHuntingSwitch(inst, 0);
      actor::actorMindGoalListClear(preyMind);
      TurnToFace(preyMind, &hunterPos);
      actor::actorMindGoalListClear(hunterMind);
      actor::actorMindGoalAdd(hunterMind, kGoalGetStanding);
      break;
    case kSneakScarePrey:
      SetHuntingSwitch(inst, 0);
      entitySceneControlPinataHuntGroundScarePrey(inst);
      break;
    case kSneakPounce:
      SetHuntingSwitch(inst, 0);
      actor::actorMindGoalListClear(preyMind);
      actor::actorMindGoalListClear(hunterMind);
      actor::actorMindGoalAdd(hunterMind, kGoalGetStanding);
      TurnToFace(hunterMind, &preyPos);
      AddTransitionThenStand(hunterMind, kTransitionTaunt);
      break;
    default:
      SetHuntingSwitch(inst, 0);
      break;
  }
  inst->sneakMode = mode;
}
DETIP_NATIVE(sub_823DFEB8, entityScenecontrolPinataHuntSneak_meSetMode);

// entityScenecontrolPinataHuntSneak_meSetNewTargets(inst): the hunter's next move. Close to the prey and seeing it, it
// pounces (6). Otherwise, with the path costs raised by its settings, the path to the prey is searched for the best
// node out of the prey's radius: hidden from the prey by the scene's visibility test, or else far enough along the
// path (water nodes count double); the hunter then approaches there (0, investigating once the move ends), or, without
// a good node or when already near, walks straight at the prey (3). The prey turns away and the exclusion zone goes
// back up. 0 when there is no path or the move cannot start.
int32_t entityScenecontrolPinataHuntSneak_meSetNewTargets(Inst* inst) {
  ml::mlVec preyPos;
  ml::mlVec point;
  ml::mlVec hunterPos;
  ml::mlVec hidden;
  avatar::avatarInst_s* const hunter = inst->hunter;
  app::appScene_s* const scene = inst->base.scene;
  actor::actorBodyInst_s* const hunterBody = Body(hunter);
  const stats::statsCommon_s* const hunterStatsRecord = ActorStats(hunter);
  scene::scenePathObject_s* const cells = inst->hunterAvatar->_pathObject.pathObject;
  const float size = hunterBody->actor->scale.z * hunterBody->radius;
  astar::aStarInst_s* const aStar = scene::scenePathObjectGetAStarInstance(cells);
  const uint32_t zoneUp = inst->addedExclusionZoneAroundPrey;
  avatar::avatarPosGet(inst->prey, &preyPos);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  ml::mlVec target = preyPos;
  MoveContext move{};
  move.animalStrategy = AnimalStrategy(inst->hunter);
  move.moveMask = 3;
  move.decel = 1;
  move.isPlayerDirected = 0;
  move.allowClipping = 1;
  move.ignoreActorOccupancy = 0;
  move.isWillingToCrossBoundaries = 0;
  move.startMovingQuickly = 1;
  move.forceGardenRegion = 0;
  move.finishWhenStationary = 1;
  move.ignoreObstructions = 0;
  move.makeDestinationSafe = 1;
  move.useFrontPosition = 0;
  move.selectPointGrabFlags = 1;
  move.moveCloseWhenFail = 0;
  move.failIfCantMatchTargetMoveMode = 0;
  move.obeyNoFlyPeriod = 1;
  move.ignoreCloseEnoughCheck = 0;
  move.startFromRun = 1;
  move.urgency = 1.0f;
  move.radiusThreshold = -1.0f;
  const float preyDistance = Distance(preyPos, hunterPos);
  if (preyDistance < stats::statsCommonGetPounceRange(hunterStatsRecord) && HunterSeesPrey(inst)) {
    SetSneakMode(inst, kSneakPounce);
    return 1;
  }
  if (zoneUp != 0) {
    SetExclusionZone(inst, false);
  }
  entityScenecontrolPinataHuntSneak_meSetPathCost(inst, inst->hunterStats->sneak.surfaceMask, 1);
  ds::dsList_s* const path = support::supportPinataAStarBuildPathToActor(aStar, inst->hunter, inst->prey);
  const entityScenePinataHuntHunterStats_s* const stats = inst->hunterStats;
  if (path == nullptr) {
    entityScenecontrolPinataHuntSneak_meSetPathCost(inst, stats->sneak.surfaceMask, 0);
    return 0;
  }
  const float keepAway = size * kKeepAway;
  const float radius = stats->sneak.tiptoeDist;
  const float outside = std::max(keepAway, radius);
  uint32_t nextMode = kSneakApproach;
  if (preyDistance < outside || preyDistance < stats->sneak.minRunDist) {
    move.moveMask = 16;
    nextMode = kSneakScared;
  } else {
    move.moveMask = 1;
    int32_t bestIndex = -1;
    int32_t bestNode = -1;
    float bestScore = 0.0f;
    const int32_t count = static_cast<int32_t>(path->listSize);
    for (int32_t i = 0; i < count; ++i) {
      const auto* const entry = reinterpret_cast<const astar::aStarPathUnit_s*>(path->base.get() + static_cast<uint32_t>(path->blockSize) * static_cast<uint32_t>(i));
      ml::mlVec centre = entry->position;
      point = centre;
      const float range = inst->hunterStats->sneak.tiptoeDist;
      const int32_t node = entry->node;
      const float fromPrey = Distance(centre, preyPos);
      const float fromHunter = Distance(hunterPos, centre);
      if (!(fromPrey > range) || node == inst->lastNode) {
        continue;
      }
      // How hidden the point is from the prey: the share of the way from the point to the prey the scene's test got
      // before it was blocked (-1 when the test saw the prey or there is none).
      float visibility = -1.0f;
      const scene::sceneVisibilityCheckExFunc test = scene::sceneVisibilityGetStaticWorkspace()->checkExFn;
      if (test != nullptr) {
        const int32_t seen = test(scene, &point, &preyPos, 0, &hidden, nullptr);
        centre = point;
        if (seen == 0) {
          const float toPrey = Distance(centre, preyPos);
          float share = 1.0f;
          if (!(toPrey == 0.0f)) {
            const float blocked = Distance(centre, hidden) / toPrey;
            share = blocked > 1.0f ? 1.0f : std::max(0.0f, blocked);
          }
          visibility = share;
        }
      }
      bool scored = false;
      float score = 0.0f;
      bool byVisibility = !(visibility == -1.0f);
      if (!byVisibility) {
        const float index = static_cast<float>(i);
        if (!(index * kNodeSpacing > inst->hunterStats->sneak.maxRunDist)) {
          const astar::aStarNodeData_s* const gridNode = GraphNode(aStar->data, static_cast<uint32_t>(node));
          score = NodeSurface(gridNode) == kSurfaceWater ? static_cast<float>(i * 2) : index;
          scored = true;
        } else {
          byVisibility = true;
        }
      }
      if (byVisibility && visibility < kHiddenEnough) {
        score = inst->hunterStats->sneak.maxRunDist * kHiddenScore;
        scored = true;
      }
      bool take = bestIndex <= 1;
      if (!take) {
        const float near = inst->hunterStats->sneak.minRunDist;
        const float closest = std::max(near, keepAway);
        take = fromHunter < closest || (scored && score > bestScore);
      }
      if (take) {
        target = centre;
        bestIndex = i;
        bestNode = node;
        bestScore = score;
      }
    }
    if (bestIndex == -1 || bestIndex <= 1) {
      move.moveMask = 16;
      nextMode = kSneakScared;
    }
    inst->lastNode = bestNode;
  }
  entityScenecontrolPinataHuntSneak_meSetPathCost(inst, inst->hunterStats->sneak.surfaceMask, 0);
  move.allowClipping = 0;
  move.urgency = 2.0f;
  move.ignoreActorOccupancy = 0;
  move.selectPointGrabFlags = 0;
  if (nextMode == kSneakScared) {
    const int32_t moving = entityStrategyPinataAnimalMoveToActorX(&move, inst->prey);
    if (moving == 0) {
      return moving;
    }
  } else {
    move.makeDestinationSafe = 0;
    move.ignoreCloseEnoughCheck = 1;
    if (meMoveToPosition(&move, &target) == 0) {
      return 0;
    }
  }
  if (zoneUp != 0) {
    SetExclusionZone(inst, true);
  }
  entityScenecontrolPinataHuntSneak_meTurnPreyAway(inst);
  SetSneakMode(inst, nextMode);
  return 1;
}
DETIP_NATIVE(sub_823E0278, entityScenecontrolPinataHuntSneak_meSetNewTargets);

// entityScenecontrolPinataHuntSneak_meScareNearbyAnimals(inst): every animal near the middle of the hunt (within the
// hunter's radius) weaker in a fight than the hunter, other than the two, is scared from the hunter for 3 seconds.
void entityScenecontrolPinataHuntSneak_meScareNearbyAnimals(Inst* inst) {
  uint8_t ability = 0;
  float distance = 0.0f;
  ml::mlVec hunterPos;
  ml::mlVec middle;
  ds::dsList2_s list{};
  avatar::avatarPosGet(inst->hunterAvatar, &hunterPos);
  avatar::avatarPosGet(inst->preyAvatar, &middle);
  middle = (middle + hunterPos) * 0.5f;
  pinataactor::pinataactorStatsGetFightAbility(inst->hunter, &ability);
  uint32_t weaker = ability;
  if (weaker != 0) {
    weaker = (weaker + 255) & 0xFF;
  }
  // The original hands the search a type table (0x820DA08C) in an argument it does not read.
  if (scene::scenePinataSearchGroupFindActorsInRangeWithFightAbilityBetween(inst->base.scene, 0, &middle, 0, &distance, 0, 0, static_cast<int32_t>(weaker & 0xFF), inst->hunterStats->sneak.tiptoeDist, &list) != 0) {
    for (uint8_t* entry = list.base; entry < list.top.get(); entry += list.blockSize) {
      avatar::avatarInst_s* const avatar = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry)->get();
      if (avatar == inst->prey.get() || avatar == inst->hunter.get()) {
        continue;
      }
      avatar::avatarPosGet(avatar, &middle);
      support::supportPinataMsg_Send_SetScared(avatar, &middle, inst->hunterAvatar, 1, kScareSeconds);
    }
  }
  ds::dsList2Destruct(&list);
}
DETIP_NATIVE(sub_823E0838, entityScenecontrolPinataHuntSneak_meScareNearbyAnimals);

// entityScenecontrolPinataHuntSneak_meSetPathCost(inst, flags, raise): the A* extra cost of every free node in the
// garden's boundary region raised or lowered (never under 1) by the hunter's path cost; flag 1 leaves out water
// (surface 19) and flag 2 surface 24. Blocked nodes (flags 0x78, or any above 0x7FF) are left alone.
void entityScenecontrolPinataHuntSneak_meSetPathCost(Inst* inst, uint32_t flags, uint32_t raise) {
  ml::mlVec max;
  ml::mlVec min;
  pinatajuice::pinatajuiceInst_s* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(inst->hunter->_teamData.get());
  garden::gardenMain_s* const garden = juice != nullptr ? juice->garden.get() : nullptr;
  app::appScene_s* const gardenScene = garden::gardenMainGetScene(garden);
  scene::sceneRegionGetBoundingBoxXZ(app::appSceneGetRegionWorkspace(gardenScene), kRegionBoundary, &min, &max);
  astar::aStarNodeList_s* const nodes = scene::sceneAStarListGrabUnoccupiedNodesXZBox(app::appSceneGetAStarWorkspace(gardenScene), &min, &max, 0.0f, nullptr);
  if (nodes == nullptr) {
    return;
  }
  uint8_t* const top = nodes->nodeList.top;
  astar::aStarData_s* const data = nodes->data;
  for (uint8_t* entry = nodes->nodeList.base; entry < top; entry += 2) {
    uint16_t unit = 0;
    std::memcpy(&unit, entry, sizeof(unit));
    const uint32_t index = static_cast<uint32_t>(unit) >> astar::kNodeListUnitNodeShift;
    astar::aStarNodeData_s* const node = GraphNode(data, index);
    const uint8_t surface = NodeSurface(node);
    const bool leftOut = ((flags & 1) != 0 && surface == kSurfaceWater) || ((flags & 2) != 0 && surface == kSurfaceSkippedByFlag2);
    const uint32_t nodeFlags = node->flags;
    if ((nodeFlags & 0x78) != 0 || (nodeFlags & 0xF800) != 0 || leftOut) {
      continue;
    }
    const float step = inst->hunterStats->sneak.badNodeCost;
    const float cost = raise != 0 ? step + node->extraCostScale : node->extraCostScale - step;
    node->extraCostScale = cost;
    if (cost < 1.0f) {
      node->extraCostScale = 1.0f;
    }
  }
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
}
DETIP_NATIVE(sub_823E09A0, entityScenecontrolPinataHuntSneak_meSetPathCost);

}  // namespace

// entityScenecontrolPinataHuntUpdateSneak(inst): the sneak's step, the hunt mode that follows (its own while it goes
// on, 16 when it fails, 6 to pounce): approaching until the prey is in range (then spotted) or the move ends
// (investigating); investigating, the hunter looks around (turning back at half the look time) and moves to new
// targets when it runs out; a scared prey is watched until the move ends, then pounced on when seen close, else
// spotted; a spotted hunter scares the prey, the prey scared off ends the sneak, and a pounce waits for the hunter's
// goals to end.
int32_t entityScenecontrolPinataHuntUpdateSneak(entitySceneControlPinataHuntInst_s* inst) {
  uint32_t reached = 0;
  ml::mlVec hunterPos;
  ml::mlVec preyPos;
  avatar::avatarInst_s* const hunter = inst->hunter;
  const stats::statsCommon_s* const hunterStatsRecord = ActorStats(hunter);
  entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(hunter);
  actor::actorMindInst_s* const hunterMind = Mind(hunter);
  avatar::avatarPosGet(hunter, &hunterPos);
  actor::actorMindInst_s* preyMind = nullptr;
  if (inst->prey != nullptr) {
    avatar::avatarPosGet(inst->prey, &preyPos);
    preyMind = Mind(inst->prey);
  }
  const auto keep = [inst] { return static_cast<int32_t>(inst->mode); };
  switch (inst->sneakMode) {
    case kSneakApproach: {
      const ml::mlVec delta = hunterPos - preyPos;
      if (!(Length(delta) > inst->sneakFailureRange)) {
        SetSneakMode(inst, kSneakSpotted);
        return keep();
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return keep();
      }
      if (reached != 0) {
        SetSneakMode(inst, kSneakInvestigate);
        return keep();
      }
      return kHuntModeOver;
    }
    case kSneakInvestigate: {
      const float timer = inst->sneakHideTimer;
      if (std::bit_cast<uint32_t>(inst->sneakHideTimer) != 0) {
        CountDown(inst->sneakHideTimer, inst->hunterAvatar->_timer.secs);
      }
      const float half = inst->hunterStats->sneak.hideTime * 0.5f;
      if (timer > half && !(inst->sneakHideTimer > half)) {
        inst->sneakHideFacingAngle = -inst->sneakHideFacingAngle;
      }
      if (!(inst->sneakHideTimer > 0.0f) && !MindHasGoal(preyMind)) {
        scene::sceneLookAt_s* const lookAt = inst->lookat;
        if (lookAt != nullptr) {
          scene::sceneLookAtRemove(lookAt, inst->hunter->scene);
          inst->lookat = nullptr;
        }
        return entityScenecontrolPinataHuntSneak_meSetNewTargets(inst) != 0 ? keep() : kHuntModeOver;
      }
      ml::mlRot_s rotation;
      ml::mlVec lookPos;
      avatar::avatarRotGetPYR(inst->hunterAvatar, &rotation);
      avatar::avatarPosGet(inst->hunterAvatar, &lookPos);
      const float yaw = inst->sneakHideFacingAngle + rotation.y;
      ml::mlVecMeAddYawDist(&lookPos, yaw, kLookDistance);
      entityStrategyPinataAnimalLookAtPos(strategy, &inst->lookat, &lookPos);
      return keep();
    }
    case kSneakScared: {
      if (LookAtIsFree(strategy)) {
        entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, inst->preyAvatar);
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        if (inst->huntWillFail != 0) {
          SetSneakMode(inst, kSneakSpotted);
        } else {
          SetSneakMode(inst, HunterSeesPrey(inst) ? kSneakPounce : kSneakSpotted);
        }
        return keep();
      }
      if (!HunterSeesPrey(inst)) {
        return keep();
      }
      const ml::mlVec offset = preyPos - hunterPos;
      const float distance = Length(offset);
      if (distance < stats::statsCommonGetPounceRange(hunterStatsRecord)) {
        SetSneakMode(inst, kSneakPounce);
      } else if (distance < inst->sneakFailureRange) {
        SetSneakMode(inst, kSneakSpotted);
      }
      return keep();
    }
    case kSneakSpotted:
      if (!MindHasGoal(preyMind)) {
        SetSneakMode(inst, kSneakScarePrey);
      }
      return keep();
    case kSneakScarePrey:
      return !HasGoal(hunterMind) ? kHuntModeOver : keep();
    case kSneakPounce:
      return !HasGoal(hunterMind) ? kHuntModeSick : keep();
    default:
      return keep();
  }
}
DETIP_NATIVE(sub_823DF760, entityScenecontrolPinataHuntUpdateSneak);

// entityScenecontrolPinataHuntInitSneak(inst): the sneak begun: the hunter stands up, and a ground animal that may yet
// become a resident must be able to reach the prey on foot (the prey taken out of the A* for the test); close and
// within 45 (as the original scales it) of facing it, it pounces at once when it sees the prey. Otherwise an exclusion
// zone goes up around the prey, the first targets are set and, by the hunter's chance, a random sneak range (up to its
// most range) is drawn. 0 when the sneak cannot start.
int32_t entityScenecontrolPinataHuntInitSneak(entitySceneControlPinataHuntInst_s* inst) {
  ml::mlVec preyPos;
  ml::mlVec hunterPos;
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  avatar::avatarPosGet(inst->prey, &preyPos);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  actor::actorMindGoalListClear(hunterMind);
  if (BodyFlag(inst->hunter, kFlagAirborne) == 0) {
    AddTransition(hunterMind, "supportPinataActorStateTransition_StandQuick");
  }
  avatar::avatarInst_s* const hunterAvatar = inst->hunterAvatar;
  if (CanBecomeResident(hunterAvatar)) {
    avatar::avatarInst_s* const prey = inst->preyAvatar;
    avatar::avatarInst_s* const hunter = inst->hunter;
    const pinatajuice::pinatajuiceInst_s* const preyJuice = static_cast<const pinatajuice::pinatajuiceInst_s*>(prey->_teamData.get());
    const uint32_t affects = preyJuice != nullptr ? preyJuice->isAffectingAStar : 0u;
    ml::mlVec reachTo;
    ml::mlVec reachFrom;
    ds::dsList_s* reach = nullptr;
    // avatarPosGet hands back its avatar, which the original passes straight on.
    avatar::avatarPosGet(prey, &reachTo);
    pinataobj::pinataobjAffectAStar(prey, 0);
    avatar::avatarPosGet(hunter, &reachFrom);
    const int32_t canPath = support::supportPinataAStarReachCanPathFromActorToPosition(&reach, hunter, &reachFrom, &reachTo, 0);
    if (affects != 0) {
      pinataobj::pinataobjAffectAStar(prey, 1);
    }
    if (canPath == 0) {
      return 0;
    }
  }
  const float distance = Distance(preyPos, hunterPos);
  if (distance < inst->hunterStats->sneak.tiptoeDist) {
    const float yaw = avatar::avatarRotGetRelativeYawToAvatar(inst->preyAvatar, inst->hunterAvatar);
    if (yaw * ml::kDegreesToRadians < kPounceAngle) {
      if (HunterSeesPrey(inst)) {
        SetSneakMode(inst, kSneakPounce);
      }
      return 1;
    }
  }
  inst->exclusionZoneCentrePos = preyPos;
  SetExclusionZone(inst, true);
  if (entityScenecontrolPinataHuntSneak_meSetNewTargets(inst) == 0) {
    return 0;
  }
  const float chance = RandomUnit(NextRandomSeed());
  if (!(chance > inst->hunterStats->successProbability)) {
    inst->huntWillFail = 0;
    inst->sneakFailureRange = 0.0f;
    return 1;
  }
  const float pounceRange = stats::statsCommonGetPounceRange(ActorStats(inst->hunter));
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  avatar::avatarPosGet(inst->prey, &preyPos);
  const float mostRange = inst->hunterStats->sneak.maxFailRadius;
  const ml::mlVec delta = hunterPos - preyPos;
  const float between = Length(delta);
  const float unit = RandomUnit(NextRandomSeed());
  inst->huntWillFail = 1;
  const float range = std::min(mostRange, between);
  inst->sneakFailureRange = pounceRange + (range - pounceRange) * unit;
  return 1;
}
DETIP_NATIVE(sub_823DFB20, entityScenecontrolPinataHuntInitSneak);

}  // namespace detip::native::entity::scenecontrol
