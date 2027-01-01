// support_pinata_flighttarget, native: the flight targets a flying pinata aims for: the nearest one ahead of it (over the
// garden's target groups or within one group), how a target lies from it, and the effect that marks where it is
// heading.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scene/scene_pinata_target.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// The effect a flight target start places: placed at a position of its own.
constexpr uint32_t kEmitterPlaced = 8;

// A flight target's type that is reached ahead of the pinata, and the position type of a taken target.
constexpr int32_t kTargetTypePerch = 1;
constexpr int32_t kTargetStateTaken = 4;

// A multiplayer host only lets these strategies fly to targets of avatars without lamps whose class is a crate or of
// an object type other than 1.
constexpr uint32_t kStrategyLimitedA = 1129;
constexpr uint32_t kStrategyLimitedB = 1140;
constexpr uint32_t kStrategyLimitedC = 1212;
constexpr uint32_t kTagClassCrate = 46;
constexpr int32_t kObjTypeSkipped = 1;

constexpr float kFloatMax = std::bit_cast<float>(0x7F7FFFFFu);        // 0x82161304: no target found yet
constexpr float kWidthFactor = std::bit_cast<float>(0x3F8CCCCDu);     // 0x8212E10C, 1.1
constexpr float kTiny = std::bit_cast<float>(0x3A83126Fu);            // 0x8204A4A0, 0.001: the offset of a target exactly here
constexpr float kTightTurn = std::bit_cast<float>(0x3E19999Au);       // 0x82161138, 0.15: the in range share of a target inside the turning circle

// The target a handle holds (null for a null handle; the original then reads its fields at guest address 0 on).
scene::scenePinataTargetUnion_s* HandleTarget(ds::dsHandleUnit_s* unit) {
  return unit != nullptr ? static_cast<scene::scenePinataTargetUnion_s*>(unit->object.get()) : nullptr;
}

// The stats of an avatar's juice, null without a unit.
const stats::statsCommon_s* OwnerStats(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(avatar);
  return juice != nullptr ? JuiceStats(juice) : nullptr;
}

// The pinata's position and the unit vector of its yaw.
void PositionAndForward(avatar::avatarInst_s* actor, ml::mlVec* forward, ml::mlVec* pos) {
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(actor, &rot);
  const float yaw = rot.y;
  *forward = {};
  ml::mlVecMeAddYawDist(forward, yaw, 1.0f);
  avatar::avatarPosGet(actor, pos);
}

// What a search keeps of the targets seen: the first one GetTargetInfo accepted until a better one turns up, and
// whether any lay ahead within the height asked.
struct NearestSearch {
  ds::dsHandleUnit_s* best = nullptr;
  float bestDistance = 0.0f;
  uint32_t anyAhead = 0;
};

// One target of a group weighed: its distance and how far ahead it lies (GetTargetInfo), against the dot product and
// height limits. maxHeight 0 means no height limit.
void WeighTarget(NearestSearch& search, avatar::avatarInst_s* actor, ds::dsHandleUnit_s* unit, const ml::mlVec* pos, const ml::mlVec* forward, float minDot, float maxHeight) {
  scene::scenePinataTargetHandle_s handle = unit;
  ml::mlVec dir;
  float dot = 0.0f;
  float distance = 0.0f;
  float inRange = 0.0f;
  if (supportPinataFlightTargetGetTargetInfo(actor, &handle, pos, forward, &dir, &dot, &distance, &inRange) == 0) {
    return;
  }
  const float found = distance;
  if (search.best == nullptr) {
    search.bestDistance = found;
    search.best = unit;
  }
  if (dot < minDot || found < 0.0f) {
    return;
  }
  const scene::scenePinataTargetUnion_s* const target = HandleTarget(unit);
  if (maxHeight != 0.0f && !(target->target.pos.y < maxHeight)) {
    return;
  }
  search.anyAhead = 1;
  if (!(found < search.bestDistance)) {
    return;
  }
  search.bestDistance = found;
  search.best = unit;
}

// A group's target handles.
ds::dsHandleUnit_s* const* GroupBegin(const scene::scenePinataTargetGroupUnit_s* group) {
  return reinterpret_cast<ds::dsHandleUnit_s* const*>(group->targetList.base.get());
}

}  // namespace

// supportPinataFlightTargetStartEffect(actor, pos) (name proposed, 82578988 has none in IDA): the flight target effect
// of the avatar's stats started in its scene for its run time and, when it started, placed at pos. The effect's handle
// (its group in the high byte, its slot in the low one), -1 when none started.
int32_t supportPinataFlightTargetStartEffect(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  const stats::statsCommon_s* const owner = OwnerStats(actor);
  fx::fxNextGenSceneWorkspace_s* const fxScene = &actor->scene->fxNextGen;
  avatar::dbOpCodeRunTime_s* const runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->scale = stats::statsCommonGetProjectileHitFxScale(owner);
  runTime->flags = avatar::kRunTimeHasScale;
  uint8_t aid[obj::kAidSize];
  const uint8_t* const effect = stats::statsCommonGetProjectileHitFxAid(owner);
  for (uint32_t i = 0; i < obj::kAidSize; ++i) {
    aid[i] = effect[i];
  }
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
  if (handle == -1) {
    return handle;
  }
  const fx::fxNextGenEmitterGroup_s* const group = fxScene->lists[(static_cast<uint32_t>(handle >> 8)) & 0xFF];
  fx::fxNextGenEmitter_s* const emitter = group->slots[static_cast<uint32_t>(handle) & 0xFF];
  emitter->flags |= kEmitterPlaced;
  emitter->basePos = *pos;
  return handle;
}
DETIP_NATIVE(sub_82578988, supportPinataFlightTargetStartEffect);

// supportPinataFlightTargetFindNearestForward(out, actor, filter, minDot, maxHeight, region, foundAhead): the nearest
// available flight target of the filter's types over the garden's target groups (those of avatars inside region when
// one is given; a limited strategy in a hosted multiplayer game skips lit avatars and those of object type 1). The
// nearest that lies at least minDot ahead and below maxHeight (none for 0) wins, else the first one weighed. Stores the
// handle at out and whether any target lay ahead at foundAhead. Returns out.
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForward(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, int32_t filter, float minDot, float maxHeight, uint32_t region, uint32_t* foundAhead) {
  scene::scenePinataTargetWorkspace_s* const targets = &actor->scene->game->targets;
  const int32_t targetSize = stats::statsCommonGetFlightTargetSize(OwnerStats(actor));
  NearestSearch search;
  search.bestDistance = kFloatMax;
  ml::mlVec forward;
  ml::mlVec pos;
  PositionAndForward(actor, &forward, &pos);
  bool limited = false;
  if (live::liveSessionInstIsMultiplayerGame(0) != 0 && live::liveSessionInstIsClient(0) == 0) {
    const uint32_t strategy = ActorOf(actor)->strategy->strategyId;
    limited = strategy == kStrategyLimitedA || strategy == kStrategyLimitedB || strategy == kStrategyLimitedC;
  }
  ds::dsPageListIter_s iterator{};
  scene::scenePinataTargetGroupUnit_s* group = scene::scenePinataTargetGroupGetFirst(&targets->groupList, &iterator);
  while (group != nullptr) {
    avatar::avatarInst_s* const avatar = group->owner;
    bool skip = false;
    if (region != 0) {
      ml::mlVec avatarPos;
      avatar::avatarPosGet(avatar, &avatarPos);
      app::appScene_s* const gardenScene = garden::gardenMainGetScene(actor->scene->game->garden);
      skip = garden::gardenRegionContainsPosition(&gardenScene->region, &avatarPos, region) == 0;
    }
    if (!skip && limited) {
      if (supportPinataTagGetNumberOfLamps(avatar->_pinata.tag) != 0) {
        skip = true;
      } else {
        const uint32_t tagClass = avatar->_pinata.tagClass;
        skip = tagClass != kTagClassCrate && supportPinataTagClassObjType(tagClass) == kObjTypeSkipped;
      }
    }
    if (!skip) {
      ds::dsHandleUnit_s* const* const end = reinterpret_cast<ds::dsHandleUnit_s* const*>(group->targetList.top.get());
      for (ds::dsHandleUnit_s* const* at = GroupBegin(group); at < end; ++at) {
        ds::dsHandleUnit_s* const unit = *at;
        if (scene::scenePinataTargetTypeFilter(static_cast<uint32_t>(HandleTarget(unit)->target.type), static_cast<uint32_t>(filter)) == 0 || unit == nullptr) {
          continue;
        }
        const scene::scenePinataTargetUnion_s* const target = HandleTarget(unit);
        if (target == nullptr || scene::scenePinataTargetIsAvailableEx(target, targetSize) == 0) {
          continue;
        }
        WeighTarget(search, actor, unit, &pos, &forward, minDot, maxHeight);
      }
    }
    // The next group of the page list, past empty entries.
    scene::scenePinataTargetGroupUnit_s* next;
    do {
      next = reinterpret_cast<scene::scenePinataTargetGroupUnit_s*>(ds::dsPageListGetFirst(&targets->groupList, &iterator));
    } while (next != nullptr && next->owner == nullptr && next->groupType == 0);
    group = next;
  }
  *foundAhead = search.anyAhead;
  *out = search.best;
  return out;
}
DETIP_NATIVE(sub_82578A88, supportPinataFlightTargetFindNearestForward);

// supportPinataFlightTargetFindNearestForwardInGroup(out, actor, groupHandle, filter, minDot, maxHeight, kind,
// foundAhead): as FindNearestForward within the one target group the handle names, skipping taken targets; kind is not
// used. Without a group it stores a null handle and leaves foundAhead alone. Returns out.
scene::scenePinataTargetHandle_s* supportPinataFlightTargetFindNearestForwardInGroup(scene::scenePinataTargetHandle_s* out, avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* groupHandle, int32_t filter, float minDot, float maxHeight, [[maybe_unused]] uint32_t kind, uint32_t* foundAhead) {
  const int32_t targetSize = stats::statsCommonGetFlightTargetSize(OwnerStats(actor));
  ds::dsHandleUnit_s* const groupUnit = *groupHandle;
  const scene::scenePinataTargetGroupUnit_s* const group = groupUnit != nullptr ? static_cast<const scene::scenePinataTargetGroupUnit_s*>(groupUnit->object.get()) : nullptr;
  NearestSearch search;
  search.bestDistance = kFloatMax;
  ml::mlVec forward;
  ml::mlVec pos;
  PositionAndForward(actor, &forward, &pos);
  if (group == nullptr) {
    *out = nullptr;
    return out;
  }
  ds::dsHandleUnit_s* const* const end = reinterpret_cast<ds::dsHandleUnit_s* const*>(group->targetList.top.get());
  for (ds::dsHandleUnit_s* const* at = GroupBegin(group); at < end; ++at) {
    ds::dsHandleUnit_s* const unit = *at;
    const scene::scenePinataTargetUnion_s* const held = HandleTarget(unit);
    const int32_t state = held != nullptr ? held->target.positionType : 0;
    if (scene::scenePinataTargetTypeFilter(static_cast<uint32_t>(HandleTarget(unit)->target.type), static_cast<uint32_t>(filter)) == 0 || state == kTargetStateTaken || unit == nullptr) {
      continue;
    }
    const scene::scenePinataTargetUnion_s* const target = HandleTarget(unit);
    if (target == nullptr || scene::scenePinataTargetIsAvailableEx(target, targetSize) == 0) {
      continue;
    }
    WeighTarget(search, actor, unit, &pos, &forward, minDot, maxHeight);
  }
  *foundAhead = search.anyAhead;
  *out = search.best;
  return out;
}
DETIP_NATIVE(sub_82578D50, supportPinataFlightTargetFindNearestForwardInGroup);

// supportPinataFlightTargetGetTargetInfo(actor, handle, pos, forward, dir, dot, distance, inRange): how the handle's
// target lies from the pinata at pos facing forward: the unit direction to it (to a point ahead of the pinata for a
// perch), the dot product of that with forward, and the flat distance to it less the flight's radius (less the perch's
// reach too, never below 0). inRange is 1, or 0.15 when the target lies inside the turning circle the pinata needs.
// Returns 0 for a target inside the tighter turn width, else 1.
int32_t supportPinataFlightTargetGetTargetInfo(avatar::avatarInst_s* actor, const scene::scenePinataTargetHandle_s* handle, const ml::mlVec* pos, const ml::mlVec* forward, ml::mlVec* dir, float* dot, float* distance, float* inRange) {
  entity::entityBodyPinataInst_s* const body = PinataBodyOf(BodyOf(actor));
  ds::dsHandleUnit_s* const unit = *handle;
  const avatar::avatarInst_s* const bodyActor = body->pinataBody.actorBody.actor;
  const float widthA = 2.0f + body->_turningCircle.currentRadius * kWidthFactor;
  const float widthB = 2.0f + body->_turningCircle.smallestRadius * kWidthFactor;
  const float scale = bodyActor->scale.z;
  float radius = scale * body->pinataBody.actorBody.radius;
  ml::mlVec offset = HandleTarget(unit)->target.pos - *pos;
  if (HandleTarget(unit)->target.type == kTargetTypePerch) {
    offset -= *forward * stats::statsCommonGetFlightPerchAhead(OwnerStats(actor));
  }
  if (offset.x == 0.0f && offset.y == 0.0f && offset.z == 0.0f) {
    offset = {kTiny, kTiny, kTiny};
  }
  const int32_t type = HandleTarget(unit)->target.type;
  const ml::mlVec* const targetPos = &HandleTarget(unit)->target.pos;
  *inRange = 1.0f;
  float gap = LengthXZ(offset) - radius;
  if (gap == 0.0f) {
    *distance = 0.0f;
    *dot = 1.0f;
    return 1;
  }
  *dir = offset * ml::mlFastInvSqrt(LengthSq(offset));
  *dot = Dot(*dir, *forward);
  if (type == kTargetTypePerch) {
    radius = HandleTarget(unit)->radius;
    gap -= radius;
  }
  const float clamped = std::max(gap, 0.0f);
  *distance = clamped;
  if (clamped == 0.0f) {
    return 1;
  }
  const float turning = supportActorMoveCalculateRequiredTurningCircle(actor, targetPos, radius, 1);
  const float scaledB = widthB * scale;
  const float limitB = std::max(2.0f, scaledB);
  if (turning < limitB) {
    *inRange = kTightTurn;
    return 0;
  }
  const float scaledA = widthA * scale;
  const float limitA = std::max(2.0f, scaledA);
  if (turning < limitA) {
    *inRange = kTightTurn;
  }
  return 1;
}
DETIP_NATIVE(sub_82578F50, supportPinataFlightTargetGetTargetInfo);

}  // namespace detip::native::support
