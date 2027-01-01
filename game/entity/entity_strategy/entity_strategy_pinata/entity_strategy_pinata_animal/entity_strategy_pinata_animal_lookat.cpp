// entity_strategy_pinata_animal_lookat, native: what a pinata animal looks at (entityStrategyPinataAnimalLookAt_s, the
// strategy instance's _lookAt): a look at point picked on an avatar or placed at a position for the tick to take up,
// the player ignored meanwhile for 5 to 15 seconds, watching the player in turns, the tick that points the actor's
// look at joints, and its save (stage 1
// game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_lookat.cpp).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_move.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_control_types.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton_types.h"
#include "game/table/table.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::move;

namespace {

// The look at joints the tick asks for, and their states (avatarSkeletonLookAt_s.priority): 4 follows the point.
constexpr uint32_t kWantedLookAtEffects = 15;
constexpr uint32_t kLookAtPriorityFollow = 4;

constexpr float kHoldMin = 5.0f;             // 0x820E6E90
constexpr float kHoldRange = 10.0f;          // 0x8210A9F4
constexpr float kWatchFirstRange = 12.0f;    // 0x821613F4
constexpr float kWatchFirstLeast = 3.0f;     // 0x8212B3DC
constexpr float kWatchRange = 10.0f;         // 0x8210A9F4 (also the least)
constexpr float kIgnoreRange = 70.0f;        // 0x821617F8
constexpr float kIgnoreLeast = 20.0f;        // 0x8215C718

// The player ignored for 5 to 15 seconds (the inlined random float).
void HoldLookAt(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_lookAt.ignorePlayerTimer = actor::RandomUnit() * kHoldRange + kHoldMin;
}

// A countdown stepped by the actor's step when its bits are nonzero, held at 0 as the original's fsel does. Whether it
// reached 0.
bool CountDownToZero(float& timer, const avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(timer) == 0) {
    return false;
  }
  const float left = timer - actor->_timer.secs;
  timer = std::max(left, 0.0f);
  return timer == 0.0f;
}

// A random time: least plus a random share of range.
float RandomTime(float range, float least) {
  return least + actor::RandomUnit() * range;
}

// The actor's four look at joints let go.
void ClearLookJoints(avatar::avatarInst_s* actor) {
  for (avatar::avatarSkeletonLookAt_s& joint : actor->_skeleton.head) {
    joint.lookAt = nullptr;
    joint.priority = 0;
  }
}

}  // namespace

// entityStrategyPinataAnimalLookAtClosestPointOnAvatar(strategy, avatar): the avatar's look at point closest to the
// animal looked at next, when it has one.
void entityStrategyPinataAnimalLookAtClosestPointOnAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  mlVec pos;
  avatar::avatarPosGet(Actor(strategy), &pos);
  scene::sceneLookAt_s* lookAt = scene::sceneLookAtGetClosestLookAtOnAvatar(avatar, &pos);
  if (lookAt == nullptr) {
    return;
  }
  strategy->_lookAt.next = lookAt;
  HoldLookAt(strategy);
}
DETIP_NATIVE(sub_824A9430, entityStrategyPinataAnimalLookAtClosestPointOnAvatar);

// entityStrategyPinataAnimalLookAtPos(strategy, slot, pos): the look at point held in slot placed at pos (inserted into
// the scene's look at points the first time, on no avatar and no joint) and looked at next.
void entityStrategyPinataAnimalLookAtPos(entityStrategyPinataAnimalInst_s* strategy, Ptr<scene::sceneLookAt_s>* slot, const ml::mlVec* pos) {
  scene::sceneLookAt_s* lookAt = *slot;
  app::appScene_s* scene = Actor(strategy)->scene;
  if (lookAt == nullptr) {
    *slot = scene::sceneLookAtInsertOffset(app::appSceneGetLookAtWorkspace(scene), nullptr, -1, pos);
  } else {
    lookAt->unit.offset.localOffset = *pos;
    lookAt->unit.offset.jointId = -1;
    scene::sceneLookAtChangeOffset(lookAt, -1, pos);
  }
  strategy->_lookAt.next = *slot;
  HoldLookAt(strategy);
}
DETIP_NATIVE(sub_824A94F0, entityStrategyPinataAnimalLookAtPos);

// entityStrategyPinataAnimalLookAt_Serialise(stream, lookAt): tagIndex, isDisabled, ignorePlayerTimer,
// watchPlayerTimer, searchLoadBalanceTimer (28 bytes).
int32_t entityStrategyPinataAnimalLookAt_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalLookAt_s* lookAt) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, 28);
  RWInt(stream, &lookAt->tagIndex, "tagIndex");
  RWBool(stream, &lookAt->isDisabled, "isDisabled");
  RWFloat(stream, &lookAt->ignorePlayerTimer, "ignorePlayerTimer");
  RWFloat(stream, &lookAt->watchPlayerTimer, "watchPlayerTimer");
  RWFloat(stream, &lookAt->searchLoadBalanceTimer, "searchLoadBalanceTimer");
  return 1;
}
DETIP_NATIVE(sub_824A9818, entityStrategyPinataAnimalLookAt_Serialise);

// meGetLookAtForPlayer(strategy, actor): the player's look at point when the animal is due to watch the player and
// the player (the scene's local cursor) is within its eyesight, else null. Watching and ignoring the player
// alternate: a watch of 10 to 20 seconds (3 to 15 the first time), then 20 to 90 seconds of ignoring, while which the
// joints are let go.
scene::sceneLookAt_s* meGetLookAtForPlayer(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalLookAt_s& state = strategy->_lookAt;
  if (!(state.ignorePlayerTimer > 0.0f) && !(state.watchPlayerTimer > 0.0f)) {
    state.watchPlayerTimer = RandomTime(kWatchFirstRange, kWatchFirstLeast);
  } else if (CountDownToZero(state.ignorePlayerTimer, actor)) {
    state.watchPlayerTimer = RandomTime(kWatchRange, kWatchRange);
  }
  if (state.ignorePlayerTimer > 0.0f) {
    ClearLookJoints(actor);
    return nullptr;
  }
  if (CountDownToZero(state.watchPlayerTimer, actor)) {
    state.ignorePlayerTimer = RandomTime(kIgnoreRange, kIgnoreLeast);
  }
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  cursor::cursorInst_s* player = scene::scenePinataGetLocalCursor(app::appSceneGetPinata(scene));
  if (player == nullptr || support::supportPinataActorSensesIsPointInEyesightRange(actor, cursor::cursorInstGetPos(player)) == 0) {
    return nullptr;
  }
  return cursor::cursorInstGetLookAt(player);
}
DETIP_NATIVE(sub_824A95F0, meGetLookAtForPlayer);

// entityStrategyPinataAnimalLookAtTick(strategy): the animal's head and joints follow a point of interest. Unless its
// look at is disabled (no tag index, disabled, or the body's no look at flag) it asks for 15 joint effects, takes the
// enabled joint effects of its tag for the anim it plays, and with any looks at the point it was told to, else the
// player (when due), else every so often (one to three seconds) the closest look at point on the best target of
// interest. Each joint that can see the point follows it (state 4, unless it follows something more important), the
// others let go.
void entityStrategyPinataAnimalLookAtTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalLookAt_s& state = strategy->_lookAt;
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::sceneLookAt_s* point = state.next != nullptr ? static_cast<scene::sceneLookAt_s*>(state.next) : static_cast<scene::sceneLookAt_s*>(state.current);
  if (state.tagIndex <= -1 || state.isDisabled != 0 || ActorBodyFlags(actor)[kFlagNoLookAt] != 0) {
    state.current = nullptr;
    return;
  }
  ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  actor->_skeleton.wantedEffectsMask = kWantedLookAtEffects;
  avatar::avatarInst_s* owner = Actor(strategy);
  const table::tableJointEffects_s* table = scene::scenePinataGetJointEffects(app::appSceneGetPinata(owner->scene));
  const anim::animMixer_s* mixer = owner->_anim.mixer;
  uint32_t effects = 0;
  if (mixer != nullptr) {
    // The anim the mixer's first stream plays (its table entry, whose label leads it), none while it has no control.
    const anim::animMixerStreamUnit_s* first = mixer->streamUnits;
    const anim::animTableEntry_s* entry = first->anCtrl != nullptr ? first->dataPtr.get() : nullptr;
    if (entry != nullptr) {
      effects = table::tableJointEffectsGetEnabledEffects(table, state.tagIndex, entry->label);
    }
  }
  owner->_skeleton.animValidEffects = effects;
  if (effects == 0) {
    actor->_skeleton.wantedEffectsMask = 0;
    ClearLookJoints(actor);
    state.current = nullptr;
    state.next = nullptr;
    return;
  }
  if (point == nullptr) {
    point = meGetLookAtForPlayer(strategy, actor);
  }
  if (point == nullptr) {
    if (!CountDownToZero(state.searchLoadBalanceTimer, actor)) {
      state.current = point;
      state.next = nullptr;
      return;
    }
    avatar::avatarInst_s* best = nullptr;
    scene::sceneLookAt_s* found = nullptr;
    if (entityStrategyPinataAnimalInterestSelectBestTarget(strategy, &best, 0u, 1u, 1u, 1u) != 0) {
      mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      found = scene::sceneLookAtGetClosestLookAtOnAvatar(best, &pos);
    }
    point = found;
    state.searchLoadBalanceTimer = RandomTime(2.0f, 1.0f);
    if (found == nullptr) {
      state.current = point;
      state.next = nullptr;
      return;
    }
  }
  const mlVec target = point->position;
  for (uint32_t i = 0; i < avatar::kSkeletonLookAts; ++i) {
    avatar::avatarSkeletonLookAt_s& joint = actor->_skeleton.head[i];
    const skeleton::skeletonInst_s* skeleton = actor->_skeleton.skeleton;
    if (skeleton == nullptr || skeleton->lookAt[i].exists == 0) {
      continue;
    }
    if (avatar::avatarSkeletonLookAtCanSee(actor, i, &target, 1) != 0) {
      if (static_cast<int32_t>(joint.priority) > static_cast<int32_t>(kLookAtPriorityFollow)) {
        continue;
      }
      joint.lookAt = point;
      joint.priority = kLookAtPriorityFollow;
      joint.doHitTest = 1;
    } else {
      joint.lookAt = nullptr;
      joint.priority = 0;
    }
  }
  state.current = point;
  state.next = nullptr;
}
DETIP_NATIVE(sub_824A9158, entityStrategyPinataAnimalLookAtTick);

}  // namespace detip::native::entity
