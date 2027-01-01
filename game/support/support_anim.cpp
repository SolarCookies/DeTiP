// support_anim, native: what an animation does to an avatar, measured on a controller of its own: how fast it moves the
// avatar forward, the whole of its root motion, and the box the avatar's bounding spheres cover.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"

namespace detip::native::support {

namespace {

constexpr float kOwnDuration = -1.0f;  // 0x820F5ABC: play the animation over its own length
constexpr float kSampleShare = 0.004f;  // 0x8216190C: the share of the animation between two samples (250 of them)

constexpr uint32_t kPlayModeOnce = 1;
constexpr uint32_t kPlayForward = 0;

// The first volume record after a volume list's header, and a sphere's type.
constexpr uint8_t kVolumeSphere = 0;

// A controller of its own playing the animation of `tag` once from its start, as these measures set one up. Returns
// meSetAnimation's result.
uint32_t PlayTagOnce(anim::animCtrl_s* ctrl, const char* tag) {
  uint8_t aid[obj::kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  return anim::meSetAnimation(ctrl, 0, 0.0f, kOwnDuration, kPlayModeOnce, kPlayForward, aid);
}

}  // namespace

// supportAnimCalculateForwardMoveSpeed(tag): how far the animation of `tag` moves forward (its root motion's z) for each
// second of its length.
float supportAnimCalculateForwardMoveSpeed(const char* tag) {
  anim::animCtrl_s* ctrl = anim::animCtrlAlloc();
  PlayTagOnce(ctrl, tag);
  const float duration = anim::animGetSpeedAsDuration(&ctrl->state.header);
  const float forward = ctrl->state.header.moveRange.z;
  anim::animCtrlFree(ctrl);
  return forward / duration;
}
DETIP_NATIVE(sub_82286688, supportAnimCalculateForwardMoveSpeed);

// supportAnimGetTotalMoveData(out, tag): out set to the whole root motion of the animation of `tag` (x, y and z).
// Returns 1, or 0 with out cleared when the animation could not be set. Retail quirk: the controller is never freed on
// that path.
int32_t supportAnimGetTotalMoveData(ml::mlVec4* out, const char* tag) {
  anim::animCtrl_s* ctrl = anim::animCtrlAlloc();
  if (PlayTagOnce(ctrl, tag) == 0) {
    out->z = 0.0f;
    out->y = 0.0f;
    out->x = 0.0f;
    return 0;
  }
  out->x = ctrl->state.header.moveRange.x;
  out->y = ctrl->state.header.moveRange.y;
  out->z = ctrl->state.header.moveRange.z;
  anim::animCtrlFree(ctrl);
  return 1;
}
DETIP_NATIVE(sub_82286728, supportAnimGetTotalMoveData);

// supportAnimGetMinMaxExtentsFromBoundingVolumes(avatar, min, max): min and max grown to the box around every bounding
// sphere of the avatar as it is posed now; the first sphere sets both. Retail quirk: a volume that is not a sphere is
// never stepped past, so the original spins on it for good; natively it is reported and the walk ends.
void supportAnimGetMinMaxExtentsFromBoundingVolumes(avatar::avatarInst_s* avatar, ml::mlVec* min, ml::mlVec* max) {
  const db::dbModelVolumeList_s* list = avatar->_model.model->runtime->unit4;
  if (list == nullptr) {
    return;
  }
  const uint8_t* volume = reinterpret_cast<const uint8_t*>(db::dbModelVolumeListGetFirst(list));
  bool first = true;
  while (volume != nullptr) {
    const auto* record = reinterpret_cast<const db::dbModelVolume_s*>(volume);
    if (record->type != kVolumeSphere) {
      platform::ReportAssert("a bounding volume that is not a sphere, which the original spins on for good", __FILE__, __LINE__);
      return;
    }
    ml::mlVec centre{};
    const float radius = db::meSphereTransform(record, &avatar->_mtx.basis, avatar::avatarModelGetPose(avatar), &centre);
    if (first) {
      first = false;
      *max = centre;
      *min = centre;
    }
    const uint8_t length = record->size;
    volume = length != 0 ? volume + length : nullptr;
    const ml::mlVec reach{radius, radius, radius};
    *max = Max(*max, centre + reach);
    *min = Min(*min, centre - reach);
  }
}
DETIP_NATIVE(sub_82286BF0, supportAnimGetMinMaxExtentsFromBoundingVolumes);

// supportAnimGetMinMaxExtents(avatar, aid, min, max, unused, scale): min and max set to the box the avatar's bounding
// spheres sweep while the animation of aid plays once, relative to the avatar's position. The animation is sampled 250
// times over its length on a controller of its own; at each sample the spheres' box is moved by the root motion's
// translation (times scale) and its centre turned by the root motion's rotation, and the boxes are merged.
void supportAnimGetMinMaxExtents(avatar::avatarInst_s* avatar, const uint8_t* aid, ml::mlVec* min, ml::mlVec* max, float unused, float scale) {
  static_cast<void>(unused);
  *max = {0.0f, 0.0f, 0.0f};
  *min = {0.0f, 0.0f, 0.0f};
  ml::mlVec position{};
  avatar::avatarPosGet(avatar, &position);
  model::modelInst_s* build = avatar->_model.draw;
  anim::animCtrl_s* ctrl = anim::animCtrlAlloc();
  anim::meSetAnimation(ctrl, 0, 0.0f, 0.0f, kPlayModeOnce, kPlayForward, aid);
  anim::animCtrlUpdate(ctrl, 0, 0.0f, 0);
  anim::animCtrlBuild(ctrl, build);
  anim::animState* state = &ctrl->state.header;
  const float length = anim::animGetLength(state);
  float time = 0.0f;
  bool first = true;
  if (!(length < 0.0f)) {
    const float step = length * kSampleShare;
    do {
      ml::mlVec sampleMin{};
      ml::mlVec sampleMax{};
      anim::animCtrlUpdate(ctrl, 0, time, 0);
      anim::animCtrlBuild(ctrl, avatar->_model.draw);
      skeleton::skeletonMoveData* move = nullptr;
      anim::animGetMoveDataAbsoluteBuffer(state, &move);
      supportAnimGetMinMaxExtentsFromBoundingVolumes(avatar, &sampleMin, &sampleMax);
      // The sample's box moved by the root motion's translation.
      const ml::mlVec moved = ml::mlVec{move->x, move->y, move->z} * scale;
      const ml::mlVec high = moved + sampleMax;
      const ml::mlVec low = moved + sampleMin;
      const ml::mlRot_s rotation{move->rx, move->ry, move->rz};
      // Its centre turned by the root motion's rotation, the corners kept about it.
      ml::mlVec centre = (high - low) * 0.5f + low;
      const ml::mlVec lowFromCentre = low - centre;
      const ml::mlVec highFromCentre = high - centre;
      ml::mlVecRotateByRotMtx(&centre, &rotation, &centre);
      const ml::mlVec newLow = lowFromCentre + centre;
      const ml::mlVec newHigh = highFromCentre + centre;
      if (first) {
        first = false;
        *max = newHigh;
        *min = newLow;
      }
      *min = Min(*min, newLow);
      *max = Max(*max, newHigh);
      time += step;
    } while (!(time > length));
  }
  // Both corners made relative to the avatar's position.
  *max -= position;
  *min -= position;
  anim::animCtrlStateFree(&ctrl->state);
  anim::animCtrlStateFree(&ctrl->tweenState);
  if (ctrl->cacheWorkspace != nullptr) {
    gl::glMemFree(ctrl->cacheWorkspace);
    ctrl->cacheWorkspace = nullptr;
  }
  gl::glMemFree(ctrl);
}
DETIP_NATIVE(sub_822867D8, supportAnimGetMinMaxExtents);

}  // namespace detip::native::support
