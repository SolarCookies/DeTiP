// entity_scenecontrol_pinata_hunt_air, native: the hunt in the air: the flying hunter's approach, its chase of a flying
// prey and the end of the chase.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_support.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using namespace hunt;
using Inst = entitySceneControlPinataHuntInst_s;

constexpr int32_t kModeChaseHover = 5;

constexpr float kLandMax = 120.0f;                                 // 0x821613FC
constexpr float kFinalAngle = std::bit_cast<float>(0x3F490FDBu);   // 0x821613E4: pi / 4
constexpr float kSlowSpeed = std::bit_cast<float>(0x3F333333u);    // 0x8204E438: 0.7
constexpr float kPursueSeconds = 10.0f;                            // 0x8210A9F4
constexpr float kEvadeSeconds = 5.0f;                              // 0x820E6E90
constexpr float kFastSpeed = 2.0f;                                 // 0x820E6F80
constexpr float kHoverSeconds = 30.0f;                             // 0x820E74F4

// The hunter's spot at `pos` clear of the scene's A* for its body's radius (its actor's scale z, +184, times its
// radius, +1012), through the hunter's A* surfaces.
bool HunterSpotClear(Inst* inst, const ml::mlVec* pos) {
  avatar::avatarInst_s* const hunter = inst->hunter;
  actor::actorBodyInst_s* const body = Body(hunter);
  const float radius = body->actor->scale.z * body->radius;
  return scene::sceneAStarIsPositionRadiusAllClear(app::appSceneGetAStarWorkspace(inst->base.scene), pos, radius, SurfaceTable(hunter)) != 0;
}

// The hunter's speed scale mapped from the distance by its hunt settings.
float HunterSpeedForDistance(Inst* inst, float distance) {
  const entityScenePinataHuntHunterStats_s* const stats = inst->hunterStats;
  return ml::mlMap(distance, stats->chase.closeDistance, stats->chase.farDistance, stats->chase.closeUrgency, stats->chase.farUrgency);
}

// The body's urgency, the speed scale its moves take.
void SetSpeed(avatar::avatarInst_s* avatar, float speed) {
  EntityBody(avatar)->urgency = speed;
}

}  // namespace

// entityScenecontrolPinataHuntAirUpdateApproach(inst): the flying hunter closes in; returns the next mode. Within reach
// of the prey (its approach distance on the ground) on a clear spot, both minds drop their goals and the hunter lands
// there within 60 to 120 seconds (3); within reach on a blocked spot it gives up (14). A prey that was sick and no
// longer is gets away: 4 when it flies, else it is scared off (16). Else 16 once the hunter has no goal left, or the
// mode stays.
int32_t entityScenecontrolPinataHuntAirUpdateApproach(entitySceneControlPinataHuntInst_s* inst) {
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  ml::mlVec preyPos;
  ml::mlVec hunterPos;
  avatar::avatarPosGet(inst->prey, &preyPos);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  const float reach = inst->hunterStats->chase.tauntDistance;
  if (DistanceSqXZ(hunterPos, preyPos) < reach * reach) {
    actor::actorMindInst_s* const preyMind = Mind(inst->prey);
    if (!HunterSpotClear(inst, &hunterPos)) {
      return kHuntModeDone;
    }
    actor::actorMindGoalListClear(hunterMind);
    actor::actorMindGoalListClear(preyMind);
    support::supportPinataActorMindGoalAdd_LandAtPointX(hunterMind, &hunterPos, 0, 60.0f, kLandMax);  // no hover
    return kHuntModeBothFly;
  }
  float sickness = 0.0f;
  if (inst->preyWasSick != 0 && support::supportPinataMsg_Send_GetSick(inst->preyAvatar, &sickness) == 0) {
    if (inst->preyCanFly != 0) {
      return kHuntModeBothFlyRecovered;
    }
    entitySceneControlPinataHuntGroundScarePrey(inst);
    return kHuntModeOver;
  }
  if (!HasGoal(hunterMind)) {
    return kHuntModeOver;
  }
  return static_cast<int32_t>(inst->mode);
}
DETIP_NATIVE(sub_823DEE48, entityScenecontrolPinataHuntAirUpdateApproach);

// entityScenecontrolPinataHuntAirUpdateChaseFinal(inst): the last of the air chase; returns the next mode. The hunter
// slows to 0.7 when the prey is more than pi / 4 off its heading, else its speed follows the distance. The final chase
// timer runs down by the hunter's step (14 when it runs out). A pursuing hunter with no goal flies after the prey
// again for 10 seconds. A prey with no goal that is off the ground ends it (14); one within reach of the hunter on a
// clear spot is caught (6). Else 14 once the hunter has no goal left, or the mode stays.
int32_t entityScenecontrolPinataHuntAirUpdateChaseFinal(entitySceneControlPinataHuntInst_s* inst) {
  actor::actorMindInst_s* const preyMind = Mind(inst->prey);
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  avatar::avatarInst_s* const preyActor = inst->prey;
  float yaw = 0.0f;
  ml::mlVec hunterPos;
  ml::mlVec preyPos;
  ml::mlVec hunterAvatarPos;
  avatar::avatarInst_s* const hunterAvatar = inst->hunterAvatar;
  avatar::avatarPosGet(inst->preyAvatar, &preyPos);
  avatar::avatarPosGet(hunterAvatar, &hunterAvatarPos);
  ml::mlVecGetYawTo(&hunterAvatarPos, &preyPos, &yaw);
  avatar::avatarPosGet(inst->prey, &preyPos);
  avatar::avatarPosGet(inst->hunter, &hunterPos);
  SetSpeed(inst->hunter, yaw > kFinalAngle ? kSlowSpeed : HunterSpeedForDistance(inst, Distance(preyPos, hunterPos)));
  if (std::bit_cast<uint32_t>(inst->landTimer) != 0) {
    const float timer = CountDown(inst->landTimer, inst->hunterAvatar->_timer.secs);
    if (timer == 0.0f) {
      return kHuntModeDone;
    }
  }
  if (inst->chaseHunterChasing != 0 && !HasGoal(hunterMind)) {
    support::supportPinataActorMindGoalAdd_FlyAroundPursueX(hunterMind, inst->prey, kPursueSeconds);
  }
  if (!HasGoal(preyMind)) {
    if (BodyFlag(preyActor, kFlagAirborne) != 0) {
      return kHuntModeDone;
    }
    const float reach = inst->hunterStats->chase.tauntDistance;
    if (DistanceSqXZ(preyPos, hunterPos) < reach * reach && HunterSpotClear(inst, &hunterPos)) {
      return kHuntModeSick;
    }
  }
  if (!HasGoal(hunterMind)) {
    return kHuntModeDone;
  }
  return static_cast<int32_t>(inst->mode);
}
DETIP_NATIVE(sub_823DEFB8, entityScenecontrolPinataHuntAirUpdateChaseFinal);

// entityScenecontrolPinataHuntAirUpdateChase(inst): the air chase; returns the next mode. While it does not wait (the
// pursue delay): before the chase is on (the chase timer) a roll against the hunter's chance makes the prey evade for 5
// seconds with the hunter slowed to 0.7 and the prey at 2.0 (14), or the prey lands (a goal 43 of 60 seconds) for a
// final chase of 30 seconds (5). Once it is on, a hunter that flies starts pursuing (for the seconds the chase timer
// holds), and a pursuing hunter's and the prey's speeds follow their distance. Then a pursuing hunter and the prey
// with no goal fly after and away from each other for 10 seconds; the mode stays.
int32_t entityScenecontrolPinataHuntAirUpdateChase(entitySceneControlPinataHuntInst_s* inst) {
  actor::actorMindInst_s* const preyMind = Mind(inst->prey);
  actor::actorMindInst_s* const hunterMind = Mind(inst->hunter);
  if (!(inst->chasePursueDelayTimer > 0.0f)) {
    ml::mlVec preyPos;
    ml::mlVec hunterPos;
    avatar::avatarPosGet(inst->prey, &preyPos);
    avatar::avatarPosGet(inst->hunter, &hunterPos);
    const float delay = inst->chaseTimer;
    const float distance = Distance(preyPos, hunterPos);
    if (!(delay > 0.0f)) {
      const float roll = RandomUnit(NextRandomSeed());
      if (!(roll <= inst->hunterStats->successProbability)) {
        support::supportPinataActorMindGoalAdd_FlyAroundEvadeX(preyMind, inst->hunter, kEvadeSeconds);
        SetSpeed(inst->hunter, kSlowSpeed);
        SetSpeed(inst->prey, kFastSpeed);
        return kHuntModeDone;
      }
      auto* const hover = AsGoal<actor::actorMindGoal_LandAnywhere_s>(actor::actorMindGoalAdd(preyMind, kGoalLandAnywhere));
      hover->extra.runOnlyIfLastGoalFailed = 0;
      hover->extra.canLandOnReluctantSurface = 1;
      hover->extra.timeOutTimer = 60.0f;
      hover->extra._common.flyRegion = 3;
      inst->landTimer = kHoverSeconds;
      return kModeChaseHover;
    }
    if (inst->chaseHunterChasing == 0) {
      if (inst->hunterCanFly != 0) {
        // The original passes the chase timer it still holds in f1 as the pursuit's seconds.
        support::supportPinataActorMindGoalAdd_FlyAroundPursueX(hunterMind, inst->prey, delay);
        inst->chaseHunterChasing = 1;
      }
    } else {
      const float hunterSpeed = HunterSpeedForDistance(inst, distance);
      SetSpeed(inst->hunter, hunterSpeed);
      const entityScenePinataHuntPreyStats_s* const preyStats = inst->preyStats;
      const float preySpeed = ml::mlMap(distance, preyStats->chase.closeDistance, preyStats->chase.farDistance, preyStats->chase.closeUrgency, preyStats->chase.farUrgency);
      SetSpeed(inst->prey, preySpeed);
    }
  }
  if (inst->chaseHunterChasing != 0 && !HasGoal(hunterMind)) {
    support::supportPinataActorMindGoalAdd_FlyAroundPursueX(hunterMind, inst->prey, kPursueSeconds);
  }
  if (!HasGoal(preyMind)) {
    support::supportPinataActorMindGoalAdd_FlyAroundEvadeX(preyMind, inst->hunter, kPursueSeconds);
  }
  return static_cast<int32_t>(inst->mode);
}
DETIP_NATIVE(sub_823DF1E0, entityScenecontrolPinataHuntAirUpdateChase);

}  // namespace detip::native::entity::scenecontrol
