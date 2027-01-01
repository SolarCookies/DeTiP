#pragma once

// entity strategy, native: helpers the id04 part's strategy files (findplaymate to gomining) share besides
// entity_strategy_support.h (gathered into it when the module is done): the pinata body's flag bytes by their guest
// offset, the selector calls, the timers the strategies run down, and the scout set up the home trips share.

#include <cstdint>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_handle.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id04.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"

namespace detip::native::entity::strategy {

// The pinata body's flag bytes start at body +1040 (pinataactorBodyInst_s flags); stage 1 names each by its offset.
inline constexpr uint32_t kBodyFlagBase = 1040;

inline pinataactor::pinataactorBodyInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

inline uint8_t& BodyFlagAt(actor::actorBodyInst_s* body, uint32_t offset) {
  return PinataBody(body)->flags[offset - kBodyFlagBase];
}

inline entityBodyPinataInst_s* EntityBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entityBodyPinataInst_s*>(body);
}

// The pinata actor's juice (actor +0xAA0 on, the avatar's team data).
inline pinatajuice::pinatajuiceInst_s* Juice(avatar::avatarInst_s* actor) {
  return &pinataactor::PinataActorOf(actor)->juice;
}

using entity::DoSomething;
using entity::TryToDo;

inline void BlockForTime(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, float time) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, strategyId, time);
}

// A timer run down by a step, not below 0 (the fsel of the original: -left at or above 0 gives 0).
inline float RunDown(float timer, float step) {
  const float left = timer - step;
  return -left >= 0.0f ? 0.0f : left;
}

// An avatar's reach: its body actor's scale z times the body's radius (+184 and +1012), as the strategies inline it.
inline float BodyReach(actor::actorBodyInst_s* body) {
  return static_cast<avatar::avatarInst_s*>(body->actor)->scale.z * body->radius;
}

// A message to an avatar through its class.
inline uint32_t SendToAvatar(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  return actor::SendMsg(avatar, msg);
}

// The animal's mind stops crossing reluctant surfaces when it does (mind +424).
inline void StopCrossingReluctantSurfaces(entityMindPinataAnimalInst_s* mind) {
  if (mind->willCrossReluctantSurfaces != 0) {
    entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 0);
  }
}

// The scout set up the home trips inline before entityStrategyPinataAnimalScout_meSetMode(strategy, 1): mode 0, the
// aggression level's scout range, urgency 1 and the destination.
inline void SetUpScout(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* destination, uint32_t range) {
  entityPinataStrategyAnimalScout_s& scout = strategy->_scout;
  scout.urgency = 1.0f;
  scout.blockageCriteria = 0;
  scout.mode = 0;
  scout.attemptsRemaining = static_cast<int32_t>(range);
  scout.destinationWp = *destination;
}

// The scout range of the actor's aggression level (the strategy's aggression table, +1768).
inline uint32_t AggressionScoutRange(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t level = pinataactor::pinataactorStatsGetAggressionLevel(Actor(strategy));
  return strategy->_table.aggressionScouts[level];
}

using pinatajuice::JuiceOf;

// The messages naming an avatar at +4 (an avatar going away, 160, 316, 317, and the queries answered with one there,
// 536, the home or booty the strategy is about) are entityMsgAvatar_s (entity_types.h).

inline constexpr uint32_t kMsgAvatarRemoved = 160;
inline constexpr uint32_t kMsgAvatarGone = 316;
inline constexpr uint32_t kMsgAvatarGoneB = 317;
inline constexpr uint32_t kMsgQueryTarget = 536;

inline bool IsAvatarGoingAway(uint32_t id) {
  return id == kMsgAvatarRemoved || id == kMsgAvatarGone || id == kMsgAvatarGoneB;
}

// objMsg_e 586: the play leader's message ({sender, event, value}).
struct entityMsgPlay_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> sender;  // +0x04
  int32_t event;                     // +0x08
  uint32_t value;                    // +0x0C
};

inline constexpr uint32_t kMsgPlay = 586;

// The scene's target handle pool (its pinata workspace's targets' handle workspace).
inline ds::dsHandleWorkspace_s* TargetHandlePool(avatar::avatarInst_s* actor) {
  return app::appSceneGetPinataTargets(actor->scene)->handleWorkspace;
}

// A handle field let go (dsHandleCompare: released and cleared).
inline void ReleaseHandle(ds::dsHandleWorkspace_s* pool, Ptr<ds::dsHandleUnit_s>* field) {
  ds::dsHandleUnit_s* held = *field;
  ds::dsHandleCompare(pool, &held);
  *field = held;
}

// A handle field given another handle, as the original inlines it: the held one let go when it differs, the new one
// counted and kept (a null handle leaves the field as the release left it).
inline void AssignHandle(ds::dsHandleWorkspace_s* pool, Ptr<ds::dsHandleUnit_s>* field, ds::dsHandleUnit_s* handle) {
  if (handle == *field) {
    return;
  }
  if (*field != nullptr) {
    ReleaseHandle(pool, field);
  }
  if (handle != nullptr) {
    ++handle->refCount;
    *field = handle;
  }
}

// A land anywhere goal (43) added: in the fly region, giving up after timeOut seconds, run only when the last goal
// failed as asked, onto reluctant surfaces when asked.
inline actor::actorMindGoal_s* AddLandAnywhere(actor::actorMindInst_s* mind, int32_t region, float timeOut, uint32_t runOnlyIfLastGoalFailed, uint32_t canLandOnReluctantSurface) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_LandAnywhere);
  actor::actorMindGoal_LandAnywhere_Extra_s& extra = GoalAs<actor::actorMindGoal_LandAnywhere_s>(goal)->extra;
  extra.timeOutTimer = timeOut;
  extra.runOnlyIfLastGoalFailed = runOnlyIfLastGoalFailed;
  extra.canLandOnReluctantSurface = canLandOnReluctantSurface;
  extra._common.flyRegion = region;
  return goal;
}

}  // namespace detip::native::entity::strategy
