// support_pinata_hit, native: hit tests of an avatar's volume: against the ground and diggable surfaces, against the
// other avatars of the scene, the response to what a moving avatar hits, and its height over the diggable surface.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

constexpr uint32_t kVolumeHit = 4;
constexpr uint32_t kGroundHitFlags = 0x10008;  // the ground and water
constexpr int32_t kTagIgnoredHit = 1096;

// The avatar's hit volume, its first volume unit of type 4.
const db::dbModelVolume_s* HitVolume(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const db::dbModelVolume_s*>(avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumeHit, 0, 0xFFFFFFFFu, 1));
}

// The volume's sphere moved by the avatar's matrix and its model's pose into centre; the radius.
float TransformVolume(avatar::avatarInst_s* avatar, const db::dbModelVolume_s* volume, ml::mlVec* centre) {
  model::modelInst_s* const model = avatar->_model.draw;
  const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  return db::meSphereTransform(volume, &avatar->_mtx.basis, pose, centre);
}

// The avatar's sphere in centre: its hit volume's, else its extent's bounding sphere (the radius left at *radius).
float AvatarSphere(avatar::avatarInst_s* avatar, ml::mlVec* centre, float* radius) {
  const db::dbModelVolume_s* const volume = HitVolume(avatar);
  if (volume == nullptr) {
    avatar::avatarExtentGetBoundingSphereTransformed(avatar, centre, radius);
    return *radius;
  }
  return TransformVolume(avatar, volume, centre);
}

// The garden a pinata avatar stands in (its juice's), and that garden scene's diggable surface; null when it is none.
// (The original reads a missing garden's scene from guest address 0.)
garden::gardenMain_s* AvatarGarden(avatar::avatarInst_s* avatar) {
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.garden;
}

diggablesurface::diggablesurfaceInst_s* GardenDiggableSurface(garden::gardenMain_s* garden) {
  return garden != nullptr ? SceneDiggableSurface(garden::gardenMainGetScene(garden)) : nullptr;
}

// Message 548: an avatar hit after a fall, told the class of what it is and where it is.
constexpr uint32_t kMsgHitAvatar = 548;

struct MsgHitAvatar_s {
  obj::objMsg_s head;
  int32_t tagClass;
  ml::mlVec pos;
};

// The callback's flags: 1 bounce off the ground, 2 respond to other avatars.
constexpr uint32_t kTestBounceGround = 1;
constexpr uint32_t kTestAvatars = 2;

// The impact types it returns.
constexpr int32_t kImpactNone = 0;
constexpr int32_t kImpactAvatar = 1;
constexpr int32_t kImpactGround = 2;

constexpr uint32_t kSurfaceWater = 0x10000;   // a hit record's surface mask on water
constexpr uint32_t kHitMaskAvatars = 4;       // _hit.hitMask: it hits other avatars
constexpr int32_t kCalloutWaterSplash = 169;
constexpr uint32_t kKindHopper = 21;          // the two tag classes that hop over fences
constexpr uint32_t kKindHopperB = 35;
constexpr int32_t kTagFenceFirst = 986;       // the fence tags they hop over
constexpr int32_t kTagFenceLast = 987;

constexpr float kFenceHopHeight = 15.0f;      // 0x82109684: no hop over a fence from this high or more
constexpr float kLeastSideSpeed = 5.0f;       // 0x820E6E90, also the least height of a hop
constexpr float kSlowestSquared = 135.0f;     // 0x821616F0
constexpr float kHopSpeed = 50.0f;            // 0x820E74EC
constexpr float kMinusLeastSideSpeed = -5.0f;  // 0x821611B4

// The sign of x as fsel gives it with 1 and -1 loaded: 1 for zero and up, else -1 (a NaN gives -1).
float Sign(float x) {
  return x >= 0.0f ? 1.0f : -1.0f;
}

// Whether the contact's object is a fence a hopper hops over.
bool IsFence(const scene::sceneObjHitWorkspace_s* hits, int32_t index) {
  const avatar::avatarInst_s* const object = hits->contacts[index].avatar;
  if (object == nullptr) {
    return false;
  }
  const int32_t tag = object->_pinata.tag;
  return tag >= kTagFenceFirst && tag <= kTagFenceLast;
}

// The walk over the avatars hit for a hopper: whether it stops (the avatar bounces off what it hit) at an object that
// is no fence, or at a fence when the avatar is not above the hop height. sawFence tells whether the first object was
// a fence. The compiler unrolled the walk by four and tests the height once a group with ble there, with bgt in the
// rest: the two differ only for a NaN height, which the unrolled part lets pass.
bool HopperStops(const scene::sceneObjHitWorkspace_s* hits, float height, bool& sawFence) {
  const int32_t count = hits->numContacts;
  int32_t i = 0;
  if (count >= 4) {
    for (; i < count - 3; i += 4) {
      if (!IsFence(hits, i)) {
        return true;
      }
      sawFence = true;
      if (height <= kFenceHopHeight) {
        return true;
      }
      if (!IsFence(hits, i + 1) || !IsFence(hits, i + 2) || !IsFence(hits, i + 3)) {
        return true;
      }
    }
  }
  for (; i < count; ++i) {
    if (!IsFence(hits, i)) {
      return true;
    }
    sawFence = true;
    if (!(height > kFenceHopHeight)) {
      return true;
    }
  }
  return false;
}

// A hopper that came down onto a fence from above the hop height keeps its sideways direction (the bounce may have
// turned either axis around), loses its vertical speed for the moment, and speeds up to 50 when slower than the
// square root of 135.
void KeepHopDirection(ml::mlVec* velocity, float oldX, float oldZ) {
  float x = velocity->x;
  if (Sign(x) != Sign(oldX)) {
    x = -x;
  }
  float z = velocity->z;
  const float oldZSign = Sign(oldZ);
  const float zSign = Sign(z);
  velocity->x = x;
  if (zSign != oldZSign) {
    z = -z;
  }
  const float xx = x * x;
  const float y = velocity->y;
  velocity->y = 0.0f;
  velocity->z = z;
  if (!(xx + z * z >= kSlowestSquared)) {
    ml::mlVecMeSetLength(velocity, kHopSpeed);
  }
  velocity->y = y;
}

}  // namespace

// supportPinataHitAvatarTestGroundHits(surface, avatar, velocity, a, b, hit, depth): the avatar's sphere moved by the
// velocity tested against the diggable surface (or, without one, the ground plane at 0). On a hit *depth, when asked
// for, takes how far the sphere goes in. Returns the hit result.
int32_t supportPinataHitAvatarTestGroundHits(const diggablesurface::diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, const ml::mlVec* velocity, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, hit::HitResult_s* hit, float* depth) {
  float radiusLocal = 0.0f;
  ml::mlVec centre;
  const float radius = AvatarSphere(avatar, &centre, &radiusLocal);
  const float centreY = centre.y;
  const float endY = velocity->y + centreY;
  ml::mlVec end{velocity->x + centre.x, endY, velocity->z + centre.z};
  if (surface != nullptr) {
    const int32_t result = diggablesurface::diggablesurfaceHitsTestMovingSphere(surface, &centre, &end, radius, kGroundHitFlags, 0, hit);
    if (result != 0 && depth != nullptr) {
      *depth = hit->point.y - (centre.y - radius);
    }
    return result;
  }
  if (!(endY - radius >= 0.0f)) {
    if (depth != nullptr) {
      *depth = radius - centreY;
    }
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_8257CDC8, supportPinataHitAvatarTestGroundHits);

// supportPinataHitAvatarTestAvatarHits(hits, record, avatar, velocity, a, b, depth, ignore): the avatar's sphere moved
// by the velocity tested against the scene's objects (the avatar and the ignore list left out). On a hit with depth
// asked for, the first hit record is copied out and *depth takes how far in it is; a hit on tag 1096 then counts as
// none.
uint32_t supportPinataHitAvatarTestAvatarHits(scene::sceneObjHitWorkspace_s* hits, hit::HitResult_s* record, avatar::avatarInst_s* avatar, const ml::mlVec* velocity, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, float* depth, const ds::dsList2_s* ignore) {
  float radiusLocal = 0.0f;
  ml::mlVec centre;
  const float radius = AvatarSphere(avatar, &centre, &radiusLocal);
  if (ignore != nullptr) {
    const uint8_t* const last = ignore->top;
    for (const uint8_t* entry = ignore->base; entry < last; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      avatar::avatarInst_s* const other = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
      *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList)) = other;
    }
  }
  Ptr<avatar::avatarInst_s>* const self = static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hits->ignoreList));
  *self = avatar;
  ml::mlVec end = *velocity + centre;
  const uint32_t hitSomething = scene::sceneObjHitTestMovingSphereVol(hits, &centre, &end, radius, 4) != 0 ? 1u : 0u;
  if (hitSomething == 0 || depth == nullptr) {
    return hitSomething;
  }
  const hit::HitResult_s* const first = reinterpret_cast<const hit::HitResult_s*>(hits->contacts[0].hitResultList->base.get());
  if (hits->contacts[0].avatar->_pinata.tag == kTagIgnoredHit) {
    return 0;
  }
  const float hitY = first->point.y;
  if (record != first) {
    *record = *first;
  }
  *depth = hitY - (centre.y - radius);
  return hitSomething;
}
DETIP_NATIVE(sub_8257CF40, supportPinataHitAvatarTestAvatarHits);

// meGetAvatarVolHeightAboveDiggableSurface(avatar, a, b, pos) (name proposed): the height over the diggable surface the
// avatar stands on (over 0 without one) of the bottom of its hit volume, the volume moved to pos.
float meGetAvatarVolHeightAboveDiggableSurface(avatar::avatarInst_s* avatar, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, const ml::mlVec* pos) {
  ml::mlVec centre;
  avatar::avatarPosGet(avatar, &centre);
  const ml::mlVec offset = *pos - centre;
  centre = *pos;
  const db::dbModelVolume_s* const volume = HitVolume(avatar);
  const float radius = TransformVolume(avatar, volume, &centre);
  garden::gardenMain_s* const garden = AvatarGarden(avatar);
  const diggablesurface::diggablesurfaceInst_s* const diggable = GardenDiggableSurface(garden);
  centre += offset;
  centre.y -= radius;
  return diggable == nullptr ? centre.y : centre.y - supportPinataDiggableSurfaceGetSurfaceHeightAtWp(&centre, garden);
}
DETIP_NATIVE(sub_8257D5D0, meGetAvatarVolHeightAboveDiggableSurface);

// supportPinataHitGetIsAvatarVolBelowDiggableSurface(avatar): nonzero when the centre of the avatar's hit volume is
// below the diggable surface it stands on (below 0 without one).
uint32_t supportPinataHitGetIsAvatarVolBelowDiggableSurface(avatar::avatarInst_s* avatar) {
  ml::mlVec centre;
  const db::dbModelVolume_s* const volume = HitVolume(avatar);
  TransformVolume(avatar, volume, &centre);
  garden::gardenMain_s* const garden = AvatarGarden(avatar);
  float ground = 0.0f;
  if (GardenDiggableSurface(garden) != nullptr) {
    ground = supportPinataDiggableSurfaceGetSurfaceHeightAtWp(&centre, garden);
  }
  return centre.y < ground ? 1u : 0u;
}
DETIP_NATIVE(sub_8257D720, supportPinataHitGetIsAvatarVolBelowDiggableSurface);

// meOpenAvatarHitGroup(avatar) (name proposed): the tag group the pinata avatar's stats name for its hits (the aid at
// +856 of the stats), opened; its tag list, or null when there is no such asset.
ds::dsList2_s* meOpenAvatarHitGroup(avatar::avatarInst_s* avatar) {
  stats::statsManagerUnit_s* const unit = entity::avatar_support::PinataAvatarOf(avatar)->juice.statsUnit;
  const stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
  const uint8_t* const aid = stats::statsCommonGetHitGroupAid(stats);
  if (*reinterpret_cast<const uint64_t*>(aid) == 0) {
    return nullptr;
  }
  if (asset::assetDbExists(aid) == 0) {
    return nullptr;
  }
  if (*reinterpret_cast<const uint64_t*>(aid) == 0) {
    return nullptr;
  }
  return &supportPinataTagGroupOpenAssetEx(aid, 1)->tagGroup;
}
DETIP_NATIVE(sub_8257D7F0, meOpenAvatarHitGroup);

// supportPinataHitTestForHitsCallback(avatar, velocity, depth, ignore, damping, flags): what the avatar moving at
// velocity over this tick hits. The ground or diggable surface: on water at or under the surface a splash and its
// callout; else with flag 1 a damped bounce (ground impact). Other avatars (when it hits avatars, skipping the ignore
// list), with flag 2: a damped bounce off them unless the ground bounced it, where a hopper keeps its sideways way over
// a fence it came down on and is pushed sideways at 5 at the least (avatar impact); a hopper above 15 over nothing but
// fences passes over them. After an avatar hit the avatar gets message 548 with its class and position. Returns the
// impact type.
int32_t supportPinataHitTestForHitsCallback(avatar::avatarInst_s* avatar, ml::mlVec* velocity, float* depth, const ds::dsList2_s* ignore, float damping, uint32_t flags) {
  int32_t impact = kImpactNone;
  garden::gardenMain_s* const garden = AvatarGarden(avatar);
  const diggablesurface::diggablesurfaceInst_s* const surface = GardenDiggableSurface(garden);
  scene::sceneObjHitWorkspace_s* const hits = scene::sceneObjHitLock(&avatar->scene->objhit);
  const float step = avatar->_timer.secs;
  ml::mlVec moved = *velocity * step;
  hit::HitResult_s record{};
  bool groundBounced = false;
  if (supportPinataHitAvatarTestGroundHits(surface, avatar, &moved, 4, 0xFFFFFFFFu, &record, depth) != 0) {
    if (record.surfaceMask == kSurfaceWater) {
      const float ground = supportPinataDiggableSurfaceGetSurfaceHeightAtWp(&record.point, garden);
      if (!(record.point.y < ground)) {
        scene::scenePinataEffectCreateWaterSplash(avatar->scene, &record.point, 1.0f);
        avatar::avatarCalloutExec(&avatar->_callout, kCalloutWaterSplash, nullptr, nullptr, avatar, avatar);
      }
    } else if ((flags & kTestBounceGround) != 0) {
      supportHitBounce(&record.normal, velocity, damping);
      impact = kImpactGround;
      groundBounced = true;
    }
  }
  if ((avatar->_hit.hitMask & kHitMaskAvatars) != 0 && supportPinataHitAvatarTestAvatarHits(hits, &record, avatar, &moved, 4, 0xFFFFFFFFu, depth, ignore) != 0) {
    if ((flags & kTestAvatars) != 0) {
      avatar::avatarPosGet(avatar, &moved);
      const uint32_t kind = avatar->_pinata.tagClass;
      const float height = moved.y;
      const bool hopper = kind == kKindHopper || kind == kKindHopperB;
      bool sawFence = false;
      if (!hopper || HopperStops(hits, height, sawFence)) {
        const ml::mlVec old = *velocity;
        supportHitBounce(&record.normal, velocity, damping);
        if (!groundBounced) {
          if (hopper && sawFence && !(height > kFenceHopHeight) && !(height <= kLeastSideSpeed)) {
            if (old.y < 0.0f && !(*depth <= 0.0f)) {
              KeepHopDirection(velocity, old.x, old.z);
            }
          }
          const float x = velocity->x;
          if (std::fabs(x) < kLeastSideSpeed) {
            const float z = velocity->z;
            if (std::fabs(z) < kLeastSideSpeed) {
              velocity->x = x >= 0.0f ? kLeastSideSpeed : kMinusLeastSideSpeed;
              velocity->z = z >= 0.0f ? kLeastSideSpeed : kMinusLeastSideSpeed;
            }
          }
          impact = kImpactAvatar;
        }
      }
    }
    avatar::avatarPosGet(avatar, &moved);
    const int32_t tagClass = supportPinataTagClassify(entity::avatar_support::PinataAvatarOf(avatar)->juice.tag);
    MsgHitAvatar_s msg = MakeMsg<MsgHitAvatar_s>(kMsgHitAvatar);
    msg.tagClass = tagClass;
    msg.pos = moved;
    SendMsg(avatar, &msg.head);
  }
  scene::sceneObjHitUnlock(hits);
  return impact;
}
DETIP_NATIVE(sub_8257D118, supportPinataHitTestForHitsCallback);

}  // namespace detip::native::support
