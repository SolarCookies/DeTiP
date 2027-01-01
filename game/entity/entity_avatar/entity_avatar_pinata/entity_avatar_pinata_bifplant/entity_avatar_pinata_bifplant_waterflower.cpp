// entity_avatar_pinata_bifplant_waterflower, native: the water flower, a plant that stands on a joint of its base,
// and the weed's tick by its special ability.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

// The eight directions meSetRequiredRotation tries, in its order: each the step from the plant's spot (+1 or -1 on x
// and z) and the yaw that faces it.
struct RequiredDirection {
  int32_t x;  // -1, 0 or 1
  int32_t z;
  float yaw;
};

constexpr float kRequiredRotationStep = std::bit_cast<float>(0x3BCD17B6u);  // 0x82008440, about 0.00626

constexpr RequiredDirection kRequiredDirections[8] = {
    {0, 1, 0.0f},                                // 0
    {1, 1, std::bit_cast<float>(0x3F490FDBu)},    // pi / 4 (0x821613E4)
    {1, 0, std::bit_cast<float>(0x3FC90FDBu)},    // pi / 2 (0x82161234)
    {1, -1, std::bit_cast<float>(0x4016CBE4u)},   // 3 pi / 4 (0x821613E8)
    {0, -1, std::bit_cast<float>(0x40490FDBu)},   // pi (0x8216123C)
    {-1, -1, std::bit_cast<float>(0xC016CBE4u)},  // -3 pi / 4 (0x8216150C)
    {-1, 0, std::bit_cast<float>(0xBFC90FDBu)},   // -pi / 2 (0x82161230)
    {-1, 1, std::bit_cast<float>(0xBF490FDBu)},   // -pi / 4 (0x82161510)
};

// The vertex types of the garden's diggable surface a water flower wants under it, and the half size in vertices of
// the square counted around each spot.
constexpr uint32_t kRequiredVertexTypeA = 674;
constexpr uint32_t kRequiredVertexTypeB = 675;
constexpr int32_t kRequiredHalfSize = 8;

constexpr uint32_t kMostBurningAnimals = 5;
constexpr float kPoisonCalloutScale = 0.1f;  // 0x8215C720
constexpr float kIdleDrain = 0.01f;          // 0x820E62A4
constexpr int32_t kFullyGrown = 8;
constexpr int32_t kDrainMode = 4;
constexpr uint32_t kFoodWater = 11;

// The weed special abilities entityAvatarPinataBifPlantWeedTick runs.
constexpr int32_t kWeedEater = 2;     // eats what touches it
constexpr int32_t kWeedCallout = 4;
constexpr int32_t kWeedPoisoner = 8;  // poisons the plants around it
constexpr int32_t kWeedFlytrap = 16;  // the venus flytrap: turns to and eats pinatas
constexpr int32_t kWeedBiter = 32;
constexpr int32_t kWeedBurner = 64;   // attacks while few animals burn

constexpr uint32_t kCalloutWater = 148;
constexpr uint32_t kCalloutWeed = 148;
constexpr uint32_t kCalloutPoison = 84;

// The weed's timer less its step, not below 0 (fsel; a NaN stays). A timer whose bits are 0 is left alone. True when
// the timer was running and is 0 now.
bool TickWeedTimer(avatar::avatarInst_s* weed) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(weed);
  if (std::bit_cast<uint32_t>(plant->timer) == 0) {
    return false;
  }
  const float left = plant->timer - weed->_timer.secs;
  plant->timer = std::max(left, 0.0f);
  return plant->timer == 0.0f;
}

void RestartWeedTimer(avatar::avatarInst_s* weed, const StatsPlant* stats) {
  BifPlantOf(weed)->timer = stats->weed.venusflytrap.delayTime;
}

}  // namespace

// _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint(inst): the flower moved down by the height of its base
// joint, so that the joint sits where the flower stood.
void _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint(avatar::avatarInst_s* inst) {
  ml::mlVec joint{};
  avatar::avatarAnimJointGetPositionFromRef(inst, 0u, &joint, 1u);
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  pos.y -= joint.y;
  avatar::avatarPosSet(inst, &pos);
  avatar::avatarMtxBuild(inst);
}
DETIP_NATIVE(sub_823115B8, _entityAvatarPinataBifPlantWaterFlowerRePosForBaseJoint);

// entityAvatarPinataBifPlantWaterFlower_meTickDrain(plant) (name proposed): a water flower of special ability 4 (not on
// a client outside a scene) is a water source (kind 11) of its scene, may run callout 148 when the camera is near, and
// drains at its stats' rate; any other drains at 0.01.
void entityAvatarPinataBifPlantWaterFlower_meTickDrain(avatar::avatarInst_s* plant) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  if (IsClient() && plant->scene.get() == nullptr) {
    return;
  }
  if (part->specialAbility != kDrainMode) {
    part->timer = kIdleDrain;
    return;
  }
  const StatsPlant* stats = Stats(plant);
  app::appScene_s* scene = plant->scene;
  if (scene == nullptr) {
    scene = appSceneGetSceneInState(1);
  }
  if (part->foodSource.get() == nullptr) {
    part->foodSource = scene::scenePinataFoodSourceInsert(&scene->game->foodSource, plant, plant, nullptr, kFoodWater, 1u);
  }
  if (entityAvatarPinataBifPlantWeed_meRollCalloutChance(plant) != 0) {
    entityAvatarPinataBifPlantWeed_meCalloutAtHeight(plant, 1.0f, 1.0f, kCalloutWater);
  }
  part->timer = stats->weed.venusflytrap.delayTime;
}
DETIP_NATIVE(sub_82311850, entityAvatarPinataBifPlantWaterFlower_meTickDrain);

// meSetRequiredRotation(plant, scene): the plant turned to the yaw of the direction whose spot beside it covers the
// most vertices of the types it needs (674 and 675) on the garden's diggable surface. The directions are tried in
// order and the first to beat the best so far wins; the search stops early once a spot's count equals the total the
// surface reports. Returns 1 when any spot covered such a vertex, else 0 (the yaw is then 0).
int32_t meSetRequiredRotation(avatar::avatarInst_s* plant, app::appScene_s* scene) {
  uint32_t total = 0;
  ml::mlVec spot;
  ml::mlVec pos;
  float bestYaw = 0.0f;
  int32_t best = 0;
  avatar::avatarPosGet(plant, &pos);
  const diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(scene->game->garden);
  for (const RequiredDirection& direction : kRequiredDirections) {
    spot = pos;
    if (direction.z != 0) {
      spot.z += direction.z > 0 ? kRequiredRotationStep : -kRequiredRotationStep;
    }
    if (direction.x != 0) {
      spot.x += direction.x > 0 ? kRequiredRotationStep : -kRequiredRotationStep;
    }
    const int32_t count = diggablesurface::diggablesurfaceInstGetNumVerticesInRectangleOfTypes(surface, &spot, kRequiredHalfSize, kRequiredHalfSize, kRequiredVertexTypeA, kRequiredVertexTypeB, &total);
    if (count > best) {
      bestYaw = direction.yaw;
      best = count;
      if (count == static_cast<int32_t>(total)) {
        break;
      }
    }
  }
  ml::mlRot_s rot{0.0f, bestYaw, 0.0f};
  avatar::avatarRotSetPYR(plant, &rot);
  avatar::avatarMtxBuild(plant);
  return best > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82311638, meSetRequiredRotation);

// entityAvatarPinataBifPlantWeedTick(weed, touched): a weed's behaviour by its special ability. With an avatar that
// touched it (from the message handler), an eating weed whose timer ran out eats a pinata of kind 0 or 2 it may
// target. Otherwise its timer runs down by the step, and when it runs out the weed acts: a callout, poisoning the
// plants around it, the venus flytrap picking and eating a target, biting, or the burning weed's attack, each one
// restarting the timer from the stats. A fully grown weed (maturity 8) uses the stats' second turn rate.
void entityAvatarPinataBifPlantWeedTick(avatar::avatarInst_s* weed, avatar::avatarInst_s* touched) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(weed);
  const StatsPlant* stats = Stats(weed);
  const float turnSpeed = plant->maturity == kFullyGrown ? stats->weed.oldAgeRadius : stats->weed.matureRadius;
  const int32_t ability = plant->specialAbility;

  if (touched != nullptr) {
    if (ability != kWeedEater) {
      return;
    }
    // bgt: a NaN timer goes on.
    if (plant->timer > 0.0f) {
      return;
    }
    const uint32_t kind = touched->_pinata.tagClass;
    int32_t targetKind = 0;
    if (kind == 0) {
      targetKind = 2;
    } else if (kind == 2) {
      targetKind = 1;
    } else {
      return;
    }
    if (entityAvatarPinataBifPlantWeed_meCanTarget(targetKind, touched) == 0) {
      return;
    }
    entityAvatarPinataBifPlantWeed_meEat(weed, stats, touched);
    entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(weed, touched, 2u);
    RestartWeedTimer(weed, stats);
    return;
  }

  switch (ability) {
    case kWeedEater:
      if (IsClient()) {
        return;
      }
      TickWeedTimer(weed);
      return;
    case kWeedCallout:
      if (!TickWeedTimer(weed)) {
        return;
      }
      if (entityAvatarPinataBifPlantWeed_meRollCalloutChance(weed) != 0) {
        entityAvatarPinataBifPlantWeed_meCalloutAtHeight(weed, 1.0f, 1.0f, kCalloutWeed);
      }
      RestartWeedTimer(weed, stats);
      return;
    case kWeedPoisoner:
      if (!TickWeedTimer(weed)) {
        return;
      }
      if (entityAvatarPinataBifPlantWeed_meRollCalloutChance(weed) != 0) {
        if (!IsClient()) {
          entityAvatarPinataBifPlantWeedInformPlantsOfPoison(weed, turnSpeed);
        }
        entityAvatarPinataBifPlantWeed_meCalloutAtHeight(weed, turnSpeed, kPoisonCalloutScale, kCalloutPoison);
      }
      RestartWeedTimer(weed, stats);
      return;
    case kWeedFlytrap: {
      if (plant->attackTarget.get() != nullptr) {
        entityAvatarPinataBifPlantWeed_meTurnToTarget(weed, turnSpeed);
        return;
      }
      if (IsClient() || !TickWeedTimer(weed)) {
        return;
      }
      entityAvatarPinataBifPlantWeedSearchForAttackTarget(weed, turnSpeed);
      entityAvatarPinataBifPlantWeedSetTarget(weed);
      avatar::avatarInst_s* target = plant->attackTarget;
      RestartWeedTimer(weed, stats);
      if (target != nullptr) {
        entityAvatarPinataBifPlantNetSyncSendVenusFlytrapEat(weed, target);
      } else {
        entityAvatarPinataBifPlantNetSyncSendVenusFlytrapClearTarget(weed);
      }
      return;
    }
    case kWeedBiter:
      if (IsClient() || !TickWeedTimer(weed)) {
        return;
      }
      entityAvatarPinataBifPlantWeedSearchForAttackTarget(weed, turnSpeed);
      entityAvatarPinataBifPlantWeed_meBite(weed, 0u, stats->biteStrength);
      RestartWeedTimer(weed, stats);
      return;
    case kWeedBurner:
      if (IsClient() || !TickWeedTimer(weed)) {
        return;
      }
      if (entityStrategyPinataAnimalGetBurningCount() <= kMostBurningAnimals) {
        entityAvatarPinataBifPlantWeedSearchForAttackTarget(weed, turnSpeed);
        entityAvatarPinataBifPlantWeed_meStartAttack(weed, 0u);
        avatar::avatarInst_s* target = plant->attackTarget;
        if (target != nullptr) {
          entityAvatarPinataBifPlantNetSyncSendVenusFlytrapAttack(weed, target, 64u);
        }
      }
      RestartWeedTimer(weed, stats);
      return;
    default:
      TickWeedTimer(weed);
      return;
  }
}
DETIP_NATIVE(sub_82311970, entityAvatarPinataBifPlantWeedTick);

}  // namespace detip::native::entity
