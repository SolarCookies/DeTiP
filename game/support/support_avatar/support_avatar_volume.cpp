// support_avatar_volume, native: tests between the solid bounding spheres (volume mask 4) of two avatars: whether they
// intersect, whether they do on the ground plane, and whether one avatar's spheres are overshadowed by the other's.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kSolidMask = 4;
constexpr uint32_t kAnyId = 0xFFFFFFFFu;

constexpr float kShadowHeightScale = 2.0f;  // 0x820E6F80
constexpr float kShadowDrop = 2.5f;         // 0x820E75DC: radii the cylinder starts below the sphere's centre
constexpr float kShadowRadiusScale = 1.2f;  // 0x821611E8

// The avatar's first and next solid volume, any switch (the first's switch checked).
const db::dbModelVolume_s* FirstSolid(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const db::dbModelVolume_s*>(avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kSolidMask, 0, kAnyId, 1));
}

const db::dbModelVolume_s* NextSolid(avatar::avatarInst_s* avatar, const db::dbModelVolume_s* volume) {
  return db::avatarVolumeFindUnit(avatar, volume, kSolidMask, 0, kAnyId);
}

// A volume's sphere as the avatar is posed now: its centre stored at `centre`, its radius returned.
float Sphere(avatar::avatarInst_s* avatar, const db::dbModelVolume_s* volume, ml::mlVec* centre) {
  const anim::animPose_s* pose = avatar::avatarModelGetPose(avatar);
  return db::meSphereTransform(volume, &avatar->_mtx.basis, pose, centre);
}

}  // namespace

// supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar, other, margin): whether a solid sphere of the avatar
// reaches into the upright cylinder under one of the other's solid spheres (from 2.5 radii below its centre, 1.2 radii
// plus the margin wide, five radii high).
uint32_t supportAvatarVolumeAreSolidOvershadowingOtherAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, float margin) {
  for (const db::dbModelVolume_s* shadow = FirstSolid(other); shadow != nullptr; shadow = NextSolid(other, shadow)) {
    ml::mlVec otherCentre;
    const float shadowRadius = Sphere(other, shadow, &otherCentre);
    const float drop = shadowRadius * kShadowDrop;
    const float cylinderRadius = margin + shadowRadius * kShadowRadiusScale;
    ml::mlVec cylinderBase{otherCentre.x, otherCentre.y - drop, otherCentre.z};
    const db::dbModelVolume_s* volume = FirstSolid(avatar);
    if (volume == nullptr) {
      continue;
    }
    const float height = drop * kShadowHeightScale;
    for (; volume != nullptr; volume = NextSolid(avatar, volume)) {
      ml::mlVec centre;
      const float radius = Sphere(avatar, volume, &centre);
      if (ml::mlIntersectStaticSphereWithCylinder(&centre, radius, &cylinderBase, cylinderRadius, height) != 0) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8228A5A8, supportAvatarVolumeAreSolidOvershadowingOtherAvatar);

// supportAvatarVolumeAreSolidIntersectingOtherAvatar(avatar, other): whether a solid sphere of the avatar touches one of
// the other's.
uint32_t supportAvatarVolumeAreSolidIntersectingOtherAvatar(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other) {
  for (const db::dbModelVolume_s* volume = FirstSolid(avatar); volume != nullptr; volume = NextSolid(avatar, volume)) {
    ml::mlVec centre;
    const float radius = Sphere(avatar, volume, &centre);
    const db::dbModelVolume_s* touched = FirstSolid(other);
    if (touched == nullptr) {
      continue;
    }
    for (; touched != nullptr; touched = NextSolid(other, touched)) {
      ml::mlVec otherCentre;
      const float otherRadius = Sphere(other, touched, &otherCentre);
      const float reach = otherRadius + radius;
      if (!(DistanceSq(centre, otherCentre) > reach * reach)) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8228A730, supportAvatarVolumeAreSolidIntersectingOtherAvatar);

// supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(avatar, other): as supportAvatarVolumeAreSolidIntersectingOtherAvatar
// on the ground plane (the spheres' heights set to 0).
uint32_t supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other) {
  for (const db::dbModelVolume_s* volume = FirstSolid(avatar); volume != nullptr; volume = NextSolid(avatar, volume)) {
    ml::mlVec centre;
    const float radius = Sphere(avatar, volume, &centre);
    centre.y = 0.0f;
    const db::dbModelVolume_s* touched = FirstSolid(other);
    if (touched == nullptr) {
      continue;
    }
    const float x = centre.x;
    const float z = centre.z;
    for (; touched != nullptr; touched = NextSolid(other, touched)) {
      ml::mlVec otherCentre;
      const float otherRadius = Sphere(other, touched, &otherCentre);
      const float dx = x - otherCentre.x;
      const float dz = z - otherCentre.z;
      otherCentre.y = 0.0f;
      const float reach = otherRadius + radius;
      const float distanceSquared = dx * dx + dz * dz;
      if (!(distanceSquared > reach * reach)) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8228A890, supportAvatarVolumeAreSolidIntersectingOtherAvatarXZ);

}  // namespace detip::native::support
