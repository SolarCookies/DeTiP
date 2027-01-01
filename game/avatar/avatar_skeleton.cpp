// avatar_skeleton, native: an avatar's skeleton: opened from its asset when the avatar enters a scene, its body turn
// target and the look at joints' view of their targets.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_types.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

using namespace serialise;

// avatarSkeletonLookAt_s.priority: from this one on the avatar need not see the target.
constexpr int32_t kPrioritySeen = 5;

// The pinata tag whose effects blend back in half a second; every other blends back in two.
constexpr int32_t kQuickBlendTag = 160;
constexpr float kQuickBlendSecs = 0.5f;  // 0x820CC70C
constexpr float kBlendSecs = 2.0f;       // 0x820E6F80

}  // namespace

// avatarSkeletonSceneInsert(inst): for an avatar entering a scene without a skeleton: its skeleton opened from its aid
// (none without one), its skeleton build constructed and its look at heads and effect masks reset. The original also
// gives skeletonManagerOpenSkeleton the avatar, which it does not read.
void avatarSkeletonSceneInsert(avatarInst_s* inst) {
  const uint8_t* aid = inst->_skeleton.skeletonAid;
  app::appScene_s* scene = inst->scene;
  if (scene == nullptr || inst->_skeleton.skeleton != nullptr) {
    return;
  }
  if (aid != nullptr && asset::LoadAid(aid) != 0) {
    inst->_skeleton.skeleton = skeleton::skeletonManagerOpenSkeleton(app::appSceneGetSkeletonManager(scene), aid);
  } else {
    inst->_skeleton.skeleton = nullptr;
  }
  skeleton::skeletonBuildConstruct(&inst->_skeleton.build, inst->_skeleton.skeleton, inst);
  for (uint32_t i = 0; i < kSkeletonLookAts; ++i) {
    avatarSkeletonLookAt_s& head = inst->_skeleton.head[i];
    head.lookAt = nullptr;
    head.priority = 0;
  }
  inst->_skeleton.wantedEffectsMask = 0;
  inst->_skeleton.animValidEffects = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_821ECA60, avatarSkeletonSceneInsert);

// avatarSkeletonBodyTurnSetPosition(inst, pos): the body turn's target, the world position pos in the avatar's own
// space (through the inverse basis). Nothing without a skeleton.
void avatarSkeletonBodyTurnSetPosition(avatarInst_s* inst, const mlVec* pos) {
  if (inst->_skeleton.skeleton == nullptr) {
    return;
  }
  inst->_skeleton.build.bodyTurn.position = TransformPoint(*pos, inst->_mtx.invBasis);
}
DETIP_NATIVE(sub_821ECB18, avatarSkeletonBodyTurnSetPosition);

// avatarSkeletonLookAtCanSee(inst, index, target, notify): whether look at joint index exists and has target in range
// from the avatar's position and yaw; with notify, the game's callback (when set) decides instead.
int32_t avatarSkeletonLookAtCanSee(avatarInst_s* inst, uint32_t index, const mlVec* target, int32_t notify) {
  const skeleton::skeletonInst_s* skel = inst->_skeleton.skeleton;
  if (skel == nullptr || skel->lookAt[index].exists == 0) {
    return 0;
  }
  mlRot_s pyr;
  mlVec pos;
  avatarRotGetPYR(inst, &pyr);
  avatarPosGet(inst, &pos);
  const float yaw = pyr.y;
  if (skeleton::skeletonLookAtIsInRange(inst->_skeleton.skeleton, index, &pos, yaw, target) == 0) {
    return 0;
  }
  if (notify != 0) {
    app::appScene_s* scene = inst->scene;
    // The scene's visibility test (the first of the table at 0x82C4FD68, which sceneMainPinataInit fills).
    const scene::sceneVisibilityCheckFunc callback = scene::sceneVisibilityGetStaticWorkspace()->checkFn;
    if (callback != nullptr) {
      return callback(scene, target, &pos, 0, 0);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_821ECBA0, avatarSkeletonLookAtCanSee);

// avatarSkeletonTick(inst): the look at heads' targets copied into the skeleton build (a head the avatar cannot see,
// or without a target, marked not valid), then the skeleton's effects: those wanted, valid and allowed, minus the
// look ats that failed. Effects the joint map has that are switched off start a blend (half a second for tag 160,
// else two), effects switched on are enabled at once, and when a running blend runs out the build takes the effects
// alone. The wanted mask is kept only while objIdIsLocal answers -1 for the avatar's object id.
void avatarSkeletonTick(avatarInst_s* inst) {
  if (inst->_skeleton.skeleton == nullptr) {
    return;
  }
  avatarSkeleton_s& skel = inst->_skeleton;
  skeleton::skeletonBuild_s* build = &skel.build;
  uint32_t allowed = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < kSkeletonLookAts; ++i) {
    const uint32_t bit = 1u << i;
    if (skel.skeleton->lookAt[i].exists == 0) {
      continue;
    }
    const avatarSkeletonLookAt_s& head = skel.head[i];
    skeleton::skeletonLookAtBuild_s& lookAt = build->lookAt[i];
    const scene::sceneLookAt_s* target = head.lookAt;
    bool seen = false;
    if (target != nullptr) {
      const mlVec* from = scene::sceneLookAtGetPosition(target);
      mlVec position = *from;
      seen = static_cast<int32_t>(head.priority) >= kPrioritySeen || avatarSkeletonLookAtCanSee(inst, i, &position, head.doHitTest) != 0;
      if (seen) {
        lookAt.lookAtPos = position;
        lookAt.isValid = 1;
      }
    }
    if (!seen) {
      lookAt.isValid = 0;
      allowed &= ~bit;
    }
  }
  const skeleton::skeletonJointMap_s* jointMap = build->activeJointMap;
  const uint32_t available = jointMap != nullptr ? jointMap->effectsMask : 0;
  const uint32_t enabled = build->blendToAnim;
  const uint32_t wanted = skel.animValidEffects & skel.skeleton->validEffects & skel.wantedEffectsMask & allowed;
  const uint32_t switchedOff = ~enabled & ~wanted & available;
  const uint32_t switchedOn = wanted & ~(~enabled & available);
  if (switchedOff != 0) {
    skel.effectsMaskTimer = inst->_pinata.tag == kQuickBlendTag ? kQuickBlendSecs : kBlendSecs;
    build->blendToAnim |= switchedOff;
  }
  if (switchedOn != 0) {
    skeleton::skeletonBuildSetEnabledEffects(build, available | switchedOn);
    build->blendToAnim &= ~switchedOn;
  }
  // The original tests the timer's word, so a negative zero runs the blend too.
  if (std::bit_cast<uint32_t>(skel.effectsMaskTimer) != 0) {
    const float left = skel.effectsMaskTimer - inst->_timer.secs;
    const float clamped = std::max(left, 0.0f);
    skel.effectsMaskTimer = clamped;
    if (clamped == 0.0f) {
      build->blendToAnim = 0;
      skeleton::skeletonBuildSetEnabledEffects(build, wanted);
    }
  }
  skel.wantedEffectsMask = wanted;
  const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
  const int8_t local = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
  if (local != -1) {
    skel.wantedEffectsMask = 0;
  }
}
DETIP_NATIVE(sub_821ECC70, avatarSkeletonTick);

// avatarSkeletonLookAtPriorityEnumHostStruct_Serialise(stream, priority): a look at priority, an int (its result not
// kept).
int32_t avatarSkeletonLookAtPriorityEnumHostStruct_Serialise(serialiseStream_s* stream, uint32_t* priority) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(uint32_t));
  RWIntLeaveSuccess(stream, priority, "priority");
  return 1;
}
DETIP_NATIVE(sub_821ECE80, avatarSkeletonLookAtPriorityEnumHostStruct_Serialise);

}  // namespace detip::native::avatar
