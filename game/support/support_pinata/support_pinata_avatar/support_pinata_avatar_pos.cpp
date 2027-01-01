// support_pinata_avatar_pos, native: avatar positions on the garden's ground: standing an avatar on a diggable surface
// by its solid hit volumes, the moves that scale an avatar as it travels to a target, and the wobble that shakes one
// about its position.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kRotStep = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1

constexpr uint32_t kVolumeMaskSolid = 4;

// The wobble spline is not looped.
constexpr int32_t kSplineOpen = 0;

const avatar::avatarVolumeUnit_s* FirstSolidVolume(avatar::avatarInst_s* avatar) {
  return avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumeMaskSolid, 0, 0xFFFFFFFFu, 1);
}

// The garden of the pinata avatar's own juice (+0x97C), which the diggable surface is found through.
garden::gardenMain_s* AvatarGarden(avatar::avatarInst_s* avatar) {
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.garden;
}

}  // namespace

// supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, pos, rot): the avatar placed at pos (when given) with its
// lowest solid hit volume resting on the ground under it, and turned to rot (when given). An avatar without solid
// volumes is just placed at pos.
void supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  if (avatar::avatarVolumeGetNumberOfVolumesWithMask(avatar, kVolumeMaskSolid) == 0) {
    // Retail sets the position from pos even when it is null (reading guest address 0); natively nothing moves.
    if (pos != nullptr) {
      avatar::avatarPosSet(avatar, pos);
    }
  } else {
    ml::mlVec wp{};
    avatar::avatarMtxBuild(avatar);
    float radius = 0.0f;
    if (supportPinataAvatarPos_meGetSolidHitVolWPandRadius(avatar, &wp, &radius) != 0) {
      float ground = 0.0f;
      supportPinataAvatarPos_meGetGroundHeight(avatar, &wp, &ground);
      const float volumeY = wp.y;
      const float bottom = volumeY - radius;
      ml::mlVec current;
      avatar::avatarPosGet(avatar, &current);
      const float height = ground;
      float y = 0.0f;
      if (bottom < height || bottom > height) {
        const float above = current.y - volumeY;
        const float lift = height - bottom;
        y = (above + lift) + volumeY;
      } else {
        y = (current.y - volumeY) + volumeY;
      }
      wp.y = y;
      if (pos != nullptr) {
        const float offset = pos->y - height;
        wp = {pos->x, offset + y, pos->z};
      }
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      if (juice != nullptr && juice->pickup.pickedUpBy.id.id != 0) {
        supportPinataAvatarApplyInteractOffsetToPos(avatar, &wp);
      }
      avatar::avatarPosSet(avatar, &wp);
    }
  }
  if (rot != nullptr) {
    avatar::avatarRotSetPYR(avatar, rot);
  }
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_82566280, supportPinataAvatarPosRePosOnDiggSurfByVolume);

// supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(avatar, scaleY): the avatar raised or lowered so its lowest solid
// hit volume, its radius scaled by scaleY, rests on the ground under it.
void supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(avatar::avatarInst_s* avatar, float scaleY) {
  ml::mlVec wp{};
  float radius = 0.0f;
  if (supportPinataAvatarPos_meGetSolidHitVolWPandRadius(avatar, &wp, &radius) == 0) {
    return;
  }
  const float scaled = radius * scaleY;
  // The ground height goes where the radius was, as in the original.
  supportPinataAvatarPos_meGetGroundHeight(avatar, &wp, &radius);
  const float bottom = wp.y - scaled;
  ml::mlVec current;
  avatar::avatarPosGet(avatar, &current);
  const float height = radius;
  wp = current;
  if (bottom < height || bottom > height) {
    wp.y = (height - bottom) + current.y;
    avatar::avatarPosSet(avatar, &wp);
  }
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_825663E0, supportPinataAvatarPosRePosOnDiggSurfByScaledVolume);

// supportPinataAvatarPosIsMoving(avatar, move): one step of a move to its target: the avatar scaled between a quarter of
// its original scale and the original by the distance left, moved by its direction times the tick, its rotation turned
// by 0.1 on each axis. 0 (and nothing moved) once the step would reach the target.
uint32_t supportPinataAvatarPosIsMoving(avatar::avatarInst_s* avatar, const supportPinataAvatarPosMove_s* move) {
  const float step = avatar->_timer.secs;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float originalDist = move->originalDist;
  const float original = move->originalScale;
  const float smallest = original * 0.25f;
  const ml::mlVec place = pos;
  const float distance = Distance(move->targetWp, place);
  float scale = original;
  if (!(originalDist == 0.0f)) {
    scale = smallest + distance / originalDist * (original - smallest);
    if (original > smallest) {
      if (scale > original) {
        scale = original;
      } else if (scale < smallest) {
        scale = smallest;
      }
    } else {
      if (scale < original) {
        scale = original;
      } else if (scale > smallest) {
        scale = smallest;
      }
    }
  }
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  const ml::mlVec scaledStep = move->dir * step;
  rot = {rot.p + kRotStep, rot.y + kRotStep, rot.r + kRotStep};
  const float length = Length(scaledStep);
  if (distance < length) {
    return 0;
  }
  pos = scaledStep + place;
  avatar::avatarPosSet(avatar, &pos);
  // avatarScaleSet, inlined: a new uniform scale marks the scale dirty and the matrix invalid.
  ml::mlVec& current = avatar->scale;
  if (!(current.x == scale) || !(current.y == scale) || !(current.z == scale)) {
    const uint32_t flags = avatar->objectInstance._netsync.actualDirtyFlags;
    current = {scale, scale, scale};
    avatar->_mtx.isValid = 0;
    avatar->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  avatar::avatarRotSetPYR(avatar, &rot);
  return 1;
}
DETIP_NATIVE(sub_825664B8, supportPinataAvatarPosIsMoving);

// supportPinataAvatarPos_meGetSolidHitVolWPandRadius(avatar, wp, radius): the centre and radius of the avatar's lowest
// solid hit volume; 0 when it has none.
uint32_t supportPinataAvatarPos_meGetSolidHitVolWPandRadius(avatar::avatarInst_s* avatar, ml::mlVec* wp, float* radius) {
  ml::mlVec centre{};
  const avatar::avatarVolumeUnit_s* unit = FirstSolidVolume(avatar);
  if (unit == nullptr) {
    return 0;
  }
  const ml::mlMtx44* mtx = &avatar->_mtx.basis;
  float r = SphereTransform(unit, mtx, ModelPose(avatar), wp);
  *radius = r;
  unit = NextVolumeMatching(avatar, unit, kVolumeMaskSolid);
  while (unit != nullptr) {
    r = SphereTransform(unit, mtx, avatar::avatarModelGetPose(avatar), &centre);
    const float lowest = wp->y;
    const float y = centre.y;
    if (y < lowest) {
      *wp = {centre.x, y, centre.z};
      *radius = r;
    }
    unit = NextVolumeMatching(avatar, unit, kVolumeMaskSolid);
  }
  return 1;
}
DETIP_NATIVE(sub_82566690, supportPinataAvatarPos_meGetSolidHitVolWPandRadius);

// supportPinataAvatarPos_meGetGroundHeight(avatar, wp, height): the height of the diggable surface of the avatar's
// garden under wp, 0 when it has none (or the surface control has no surface).
void supportPinataAvatarPos_meGetGroundHeight(avatar::avatarInst_s* avatar, const ml::mlVec* wp, float* height) {
  garden::gardenMain_s* garden = AvatarGarden(avatar);
  if (garden != nullptr && DiggableSurfaceOfGarden(garden) != nullptr) {
    *height = supportPinataDiggableSurfaceGetSurfaceHeightAtWp(wp, garden);
    return;
  }
  *height = 0.0f;
}
DETIP_NATIVE(sub_825667C0, supportPinataAvatarPos_meGetGroundHeight);

// meShakeThatAss(avatar, wobble): the wobble at the time passed (0 to 1, 1 for no duration): the avatar moved from its
// original position by the wobble spline (times its scale, less one) on x and z, and risen by the time passed on y.
void meShakeThatAss(avatar::avatarInst_s* avatar, const supportPinataAvatarPosWobble_s* wobble) {
  const float duration = wobble->duration;
  float t = 1.0f;
  if (!(duration == 0.0f)) {
    const float passed = (wobble->wobbleTimer - duration) / -duration;
    t = passed > 1.0f ? 1.0f : std::max(0.0f, passed);
  }
  const float spline = ml::mlSplineCatmullRom(kWobblePointCount, t, wobble->points, kSplineOpen);
  const float shake = spline * wobble->scale - 1.0f;
  ml::mlVec pos{wobble->originalWp.x + shake, wobble->originalWp.y + wobble->rise * t, wobble->originalWp.z + shake};
  avatar::avatarPosSet(avatar, &pos);
}
DETIP_NATIVE(sub_82566878, meShakeThatAss);

// supportPinataAvatarPosMove_Serialise(stream, move): targetWp, dir, originalDist, originalScale.
int32_t supportPinataAvatarPosMove_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarPosMove_s* move) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarPosMove_s));
  serialise::RWStructure(stream, &move->targetWp, "targetWp", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWStructure(stream, &move->dir, "dir", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWFloat(stream, &move->originalDist, "originalDist");
  serialise::RWFloat(stream, &move->originalScale, "originalScale");
  return 1;
}
DETIP_NATIVE(sub_82566950, supportPinataAvatarPosMove_Serialise);

// supportPinataAvatarPosWobble_Serialise(stream, wobble): wobbleTimer, originalWp (the spline comes from the asset).
int32_t supportPinataAvatarPosWobble_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarPosWobble_s* wobble) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarPosWobble_s));
  serialise::RWFloat(stream, &wobble->wobbleTimer, "wobbleTimer");
  serialise::RWStructure(stream, &wobble->originalWp, "originalWp", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82566B18, supportPinataAvatarPosWobble_Serialise);

}  // namespace detip::native::support
