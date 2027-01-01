// scene_obj_hit_callbacks, native: what the volume hit tests do with each object the scene partition finds: skip the
// ones the hit workspace ignores, test the rest, and keep the hits.

#include <bit>

#include "game/ds/ds_list.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "math/math_vec.h"
#include "ml/ml_isect.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The most objects a test keeps.
constexpr int32_t kMaxHits = kSceneObjHitContacts;

// Pinata tags 733 and 734, the props the frustum test leaves out.
constexpr int32_t kFirstSkippedTag = 733;
constexpr int32_t kLastSkippedTag = 734;

// frustum3d as the near test reads it (ml::mlFrustum_s keeps its corners opaque): its sixth corner, the centre the
// distance is taken to, and the planes whose distances (w) a third of the difference of makes the radius.
constexpr int kFrustumCentreCorner = 5;
constexpr int kFrustumFarPlane = 4;
constexpr int kFrustumNearPlane = 5;
constexpr float kOneThird = std::bit_cast<float>(0x3EAAAAABu);  // 0x821612D0

// The object a partition entry stands for, an avatar.
avatar::avatarInst_s* ObjectOf(scenePartitionInst_s* partitionInstance) {
  return static_cast<avatar::avatarInst_s*>(partitionInstance->object.get());
}

// Whether the hit workspace's ignore list holds object.
bool Ignored(const sceneObjHitWorkspace_s* hitWorkspace, const avatar::avatarInst_s* object) {
  const ds::dsList_s* list = hitWorkspace->ignoreList;
  if (list == nullptr) {
    return false;
  }
  const uint8_t* end = list->top;
  for (const uint8_t* entry = list->base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry)->get() == object) {
      return true;
    }
  }
  return false;
}

// The object hit appended to the workspace's contacts.
void AddHit(sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* object) {
  hitWorkspace->contacts[hitWorkspace->numContacts].avatar = object;
  ++hitWorkspace->numContacts;
}

// A grab's object hit, and ignored for the rest of the grab.
void AddGrabbed(sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* object) {
  AddHit(hitWorkspace, object);
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hitWorkspace->ignoreList)) = object;
}

// A grab tests each object to the end of the move: its to is put back first.
void ResetGrabEnd(ml::mlVec* to, const ml::mlVec* end) {
  *to = *end;
}

// How the frustum test treats an avatar of each tag class (the original jumps through a table of classes 0 to 42).
enum class FrustumTest { kSkip, kUnlessSkippedTag, kWithinRadius };

FrustumTest FrustumTestOf(uint32_t type) {
  switch (type) {
    case 0: case 2: case 5: case 6: case 12: case 15: case 16: case 17: case 18: case 21: case 25: case 27: case 28: case 35: case 36: case 42:
      return FrustumTest::kUnlessSkippedTag;
    case 13: case 24:
      return FrustumTest::kWithinRadius;
    default:
      return FrustumTest::kSkip;
  }
}

// Whether the avatar is closer to the frustum's centre than a third of its depth.
bool WithinFrustumRadius(const ml::mlFrustum_s* frustum, const avatar::avatarInst_s* avatar) {
  const float radius = (frustum->planes[kFrustumFarPlane].w - frustum->planes[kFrustumNearPlane].w) * kOneThird;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const ml::mlVec* centre = reinterpret_cast<const ml::mlVec*>(frustum->unknown00) + kFrustumCentreCorner;
  const float distanceSq = math::mathVecDistSq(centre, &pos);
  return distanceSq < radius * radius;
}

}  // namespace

// sceneObjHitTestMovingPointVolCallback(partitionInstance, data): the object tested against the moving point; a hit
// becomes the test's hit and, once the point no longer moves (the hit cut it to nothing), stops the search (0).
int32_t sceneObjHitTestMovingPointVolCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitMovingPointVolData_s* test = static_cast<sceneObjHitMovingPointVolData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  if (Ignored(test->workspace, object)) {
    return 1;
  }
  if (avatar::_avatarHitTestMovingPointVol(object, test->from, test->to, test->mask, test->result) == 0) {
    return 1;
  }
  const ml::mlVec* to = test->to;
  const ml::mlVec* from = test->from;
  test->hit = object;
  if (!(from->x == to->x)) {
    return 1;
  }
  if (!(from->y == to->y)) {
    return 1;
  }
  return from->z == to->z ? 0 : 1;
}
DETIP_NATIVE(sub_82265740, sceneObjHitTestMovingPointVolCallback);

// sceneObjHitTestMovingPointVolGrabCallback(partitionInstance, data): the object tested against the whole move; a hit
// is kept and ignored for the rest of the grab. Retail quirk: it does not look for room as the still sphere's does, and
// writes past the contacts when more than 32 things are within the move; natively the ones past them are not kept.
int32_t sceneObjHitTestMovingPointVolGrabCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitMovingPointVolGrabData_s* test = static_cast<sceneObjHitMovingPointVolGrabData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  sceneObjHitWorkspace_s* hitWorkspace = test->workspace;
  if (Ignored(hitWorkspace, object) || hitWorkspace->numContacts >= kMaxHits) {
    return 1;
  }
  Ptr<ds::dsList_s>* results = sceneObjHitGetCurrentHitResultList(hitWorkspace);
  ResetGrabEnd(test->to, test->end);
  if (avatar::_avatarHitTestMovingPointVolGrab(object, test->from, test->to, test->mask, results) != 0) {
    AddGrabbed(test->workspace, object);
  }
  return 1;
}
DETIP_NATIVE(sub_82265810, sceneObjHitTestMovingPointVolGrabCallback);

// sceneObjHitTestMovingSphereVolCallback(partitionInstance, data): the object tested against the moving sphere; a hit
// becomes the test's hit.
int32_t sceneObjHitTestMovingSphereVolCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitMovingSphereVolData_s* test = static_cast<sceneObjHitMovingSphereVolData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  if (Ignored(test->workspace, object)) {
    return 1;
  }
  if (avatar::_avatarHitTestMovingSphereVol(object, test->from, test->to, test->radius, test->mask, test->result) != 0) {
    test->hit = object;
  }
  return 1;
}
DETIP_NATIVE(sub_822658F8, sceneObjHitTestMovingSphereVolCallback);

// sceneObjHitTestMovingSphereVolGrabCallback(partitionInstance, data): the moving sphere's grab, as the point's (name
// proposed).
int32_t sceneObjHitTestMovingSphereVolGrabCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitMovingSphereVolGrabData_s* test = static_cast<sceneObjHitMovingSphereVolGrabData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  sceneObjHitWorkspace_s* hitWorkspace = test->workspace;
  if (Ignored(hitWorkspace, object) || hitWorkspace->numContacts >= kMaxHits) {
    return 1;
  }
  Ptr<ds::dsList_s>* results = sceneObjHitGetCurrentHitResultList(hitWorkspace);
  ResetGrabEnd(test->to, test->end);
  if (avatar::avatarHitTestMovingSphereVolGrab(object, test->from, test->to, test->radius, test->mask, results) != 0) {
    AddGrabbed(test->workspace, object);
  }
  return 1;
}
DETIP_NATIVE(sub_82265990, sceneObjHitTestMovingSphereVolGrabCallback);

// sceneObjHitTestStaticSphereVolCallback(partitionInstance, data): the object tested against the still sphere while the
// workspace has room (32 contacts); a hit is kept.
int32_t sceneObjHitTestStaticSphereVolCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitStaticSphereVolData_s* test = static_cast<sceneObjHitStaticSphereVolData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  sceneObjHitWorkspace_s* hitWorkspace = test->workspace;
  if (Ignored(hitWorkspace, object)) {
    return 1;
  }
  if (hitWorkspace->numContacts >= kMaxHits) {
    return 1;
  }
  Ptr<ds::dsList_s>* results = sceneObjHitGetCurrentHitResultList(hitWorkspace);
  if (avatar::_avatarHitTestStaticSphereVol(object, test->centre, test->radius, test->mask, results) != 0) {
    AddHit(test->workspace, object);
  }
  return 1;
}
DETIP_NATIVE(sub_82265A78, sceneObjHitTestStaticSphereVolCallback);

// sceneObjHitTestFrustumVolCallback(partitionInstance, data): the avatar tested against the frustum while the
// workspace has room (32 contacts), if its tag class is one the frustum finds (some only near the frustum's centre,
// some unless they are the props of tags 733 and 734); a hit is kept.
int32_t sceneObjHitTestFrustumVolCallback(scenePartitionInst_s* partitionInstance, void* data) {
  sceneObjHitFrustumVolData_s* test = static_cast<sceneObjHitFrustumVolData_s*>(data);
  avatar::avatarInst_s* object = ObjectOf(partitionInstance);
  sceneObjHitWorkspace_s* hitWorkspace = test->workspace;
  if (Ignored(hitWorkspace, object)) {
    return 1;
  }
  if (hitWorkspace->numContacts >= kMaxHits) {
    return 1;
  }
  const uint32_t type = avatar::avatarInstGetType(object);
  const int32_t tag = avatar::avatarInstGetTag(object);
  switch (FrustumTestOf(type)) {
    case FrustumTest::kSkip:
      return 1;
    case FrustumTest::kUnlessSkippedTag:
      if (tag >= kFirstSkippedTag && tag <= kLastSkippedTag) {
        return 1;
      }
      break;
    case FrustumTest::kWithinRadius:
      if (!WithinFrustumRadius(test->frustum, object)) {
        return 1;
      }
      break;
  }
  Ptr<ds::dsList_s>* results = sceneObjHitGetCurrentHitResultList(test->workspace);
  if (avatar::avatarHitTestFrustumVol(object, test->frustum, test->mask, test->excludeMask, results) != 0) {
    AddHit(test->workspace, object);
  }
  return 1;
}
DETIP_NATIVE(sub_82265B38, sceneObjHitTestFrustumVolCallback);

}  // namespace detip::native::scene
