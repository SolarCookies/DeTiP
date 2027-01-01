// scene_obj_hit, native: hit tests against the scene: the background with a moving point or sphere or a still sphere,
// and the avatars' volumes through the scene partition; the hit workspaces they run in and their result lists.

#include <bit>
#include <cstring>

#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/hit/hit_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kMinMoveSquared = std::bit_cast<float>(0x3456BF95u);  // 0x82161288: a shorter move hits nothing

// A result list's growth, in results.
constexpr int32_t kResultsGrowBy = 10;

// The partition lists the volume tests search (scenePartition_ListType_Avatar), and the surfaces a grab takes.
constexpr uint32_t kListTypeAvatar = 1;
constexpr uint32_t kGrabMask = 6;

// Whether the move from from to to is long enough to test; a short one leaves to at from.
bool LongEnough(const ml::mlVec* from, ml::mlVec* to) {
  if (DistanceSq(*from, *to) > kMinMoveSquared) {
    return true;
  }
  *to = *from;
  return false;
}

// The object hit appended to the workspace's contacts.
void AddHit(sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* object) {
  hitWorkspace->contacts[hitWorkspace->numContacts].avatar = object;
  ++hitWorkspace->numContacts;
}

// A new result, marked not valid, in the workspace's current list.
hit::HitResult_s* NewResult(sceneObjHitWorkspace_s* hitWorkspace) {
  Ptr<ds::dsList_s>* list = sceneObjHitGetCurrentHitResultList(hitWorkspace);
  hit::HitResult_s* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(list));
  result->isValid = 0;
  return result;
}

// The partition cubes the box between a and b grown by radius covers, searched for avatars with callback and data in
// the workspace's own iteration slot.
void SearchPartition(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* a, const ml::mlVec* b, float radius, scenePartitionIteratorCallback callback, void* data) {
  const uint32_t index = static_cast<uint32_t>(hitWorkspace->index);
  scenePartitionCubeWorkspace_s* partition = &hitWorkspace->scene->partition;
  ml::mlIntVec_s cubeMin;
  ml::mlIntVec_s cubeMax;
  scenePartition_meCalculateCubeMinMax(partition, a, b, radius, &cubeMin, &cubeMax);
  scenePartition_meCommonIterator(partition, &cubeMin, &cubeMax, kListTypeAvatar, callback, index, data);
}

}  // namespace

// sceneObjHitLock(objHitWorkspaceMain): the first of the scene's three hit workspaces whose partition lock slot is
// free, its slot now taken; the first when all are taken (without taking it).
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* objHitWorkspaceMain) {
  int32_t* taken = objHitWorkspaceMain->scene->partition._common.isLocked;
  for (int i = 0; i < kSceneObjHitWorkspaces; ++i) {
    if (taken[i] == 0) {
      taken[i] = 1;
      return &objHitWorkspaceMain->workspaces[i];
    }
  }
  return &objHitWorkspaceMain->workspaces[0];
}
DETIP_NATIVE(sub_82265D30, sceneObjHitLock);

// sceneObjHitAllocMergedHitResultLists(hitWorkspace): a new list with the results of every object hit, in order.
ds::dsList_s* sceneObjHitAllocMergedHitResultLists(sceneObjHitWorkspace_s* hitWorkspace) {
  const int32_t count = hitWorkspace->numContacts;
  uint32_t total = 0;
  for (int32_t i = 0; i < count; ++i) {
    total += hitWorkspace->contacts[i].hitResultList->listSize;
  }
  Ptr<ds::dsList_s> merged = ds::dsListAllocX(static_cast<int32_t>(sizeof(hit::HitResult_s)), static_cast<int32_t>(total));
  for (int32_t i = 0; i < hitWorkspace->numContacts; ++i) {
    const ds::dsList_s* list = hitWorkspace->contacts[i].hitResultList;
    const uint8_t* end = list->top;
    for (const uint8_t* result = list->base; result < end; result += sizeof(hit::HitResult_s)) {
      void* block = ds::dsListInsert(&merged);
      if (block != result) {
        std::memcpy(block, result, sizeof(hit::HitResult_s));
      }
    }
  }
  return merged;
}
DETIP_NATIVE(sub_82265D90, sceneObjHitAllocMergedHitResultLists);

// sceneObjHitTestMovingPoint(hitWorkspace, wpFrom, wpTo, mask, ignoreMask): the point moved from wpFrom to wpTo tested
// against the background (wpTo cut short where it hits), its result in a new result; whether it hit. A move too short
// to test leaves wpTo at wpFrom. The retail build passes 0 for ignoreMask.
int32_t sceneObjHitTestMovingPoint(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask, [[maybe_unused]] uint32_t ignoreMask) {
  hitWorkspace->numContacts = 0;
  if (!LongEnough(wpFrom, wpTo)) {
    return 0;
  }
  hit::HitResult_s* result = NewResult(hitWorkspace);
  avatar::avatarInst_s* hit = nullptr;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(hitWorkspace->scene);
  if (background != nullptr && pinatabg::pinatabgClassHitTestMovingPoint(background, wpFrom, wpTo, mask, 0, result) != 0) {
    hit = background;
    AddHit(hitWorkspace, background);
  }
  return hit != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82265ED0, sceneObjHitTestMovingPoint);

// sceneObjHitTestMovingSphere(hitWorkspace, wpFrom, wpTo, radius, mask, ignoreMask): the same with a sphere.
int32_t sceneObjHitTestMovingSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask, uint32_t ignoreMask) {
  hitWorkspace->numContacts = 0;
  if (!LongEnough(wpFrom, wpTo)) {
    return 0;
  }
  hit::HitResult_s* result = NewResult(hitWorkspace);
  avatar::avatarInst_s* hit = nullptr;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(hitWorkspace->scene);
  if (background != nullptr && pinatabg::pinatabgClassHitTestMovingSphere(background, wpFrom, wpTo, radius, mask, ignoreMask, result) != 0) {
    hit = background;
    AddHit(hitWorkspace, background);
  }
  return hit != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82265FD8, sceneObjHitTestMovingSphere);

// sceneObjHitTestStaticSphere(hitWorkspace, wp, radius, mask, ignoreMask): the sphere at wp tested against the
// background's models and its diggable ground, the results in the current list. The number of objects hit, which this
// test never adds to, so 0.
int32_t sceneObjHitTestStaticSphere(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask, uint32_t ignoreMask) {
  hitWorkspace->numContacts = 0;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(hitWorkspace->scene);
  if (background != nullptr) {
    Ptr<ds::dsList_s>* results = sceneObjHitGetCurrentHitResultList(hitWorkspace);
    avatar::_avatarHitTestStaticSphere(background, wp, radius, mask, ignoreMask, results);
    const diggablesurface::diggablesurfaceInst_s* diggables = avatar::avatarInstGetDiggableSurface(background);
    if (diggables != nullptr) {
      diggablesurface::diggablesurfaceHitsTestStaticSphere(diggables, wp, radius, mask, ignoreMask, results);
    }
  }
  return hitWorkspace->numContacts;
}
DETIP_NATIVE(sub_822660F8, sceneObjHitTestStaticSphere);

// sceneObjHitTestMovingPointVol(hitWorkspace, wpFrom, wpTo, mask): the moving point tested against the volumes of the
// avatars in the partition cubes it crosses, each hit cutting it short; whether one was hit (the last, the nearest, is
// added to the contacts with its result).
int32_t sceneObjHitTestMovingPointVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask) {
  hitWorkspace->numContacts = 0;
  if (!LongEnough(wpFrom, wpTo)) {
    return 0;
  }
  sceneObjHitMovingPointVolData_s data;
  data.from = wpFrom;
  data.to = wpTo;
  data.mask = mask;
  data.result = NewResult(hitWorkspace);
  data.hit = nullptr;
  data.workspace = hitWorkspace;
  SearchPartition(hitWorkspace, wpFrom, wpTo, 0.0f, sceneObjHitTestMovingPointVolCallback, &data);
  if (data.hit == nullptr) {
    return 0;
  }
  AddHit(hitWorkspace, data.hit);
  return 1;
}
DETIP_NATIVE(sub_82266198, sceneObjHitTestMovingPointVol);

// sceneObjHitTestMovingPointVolGrab(hitWorkspace, wpFrom, wpTo, mask): every avatar volume of surface mask 6 in the
// partition cubes the moving point crosses, each tested over the whole move (mask is not read). The number of objects
// hit; -1 for a move too short, which leaves the contacts as they were.
int32_t sceneObjHitTestMovingPointVolGrab(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, [[maybe_unused]] uint32_t mask) {
  if (!LongEnough(wpFrom, wpTo)) {
    return -1;
  }
  const ml::mlVec end = *wpTo;
  hitWorkspace->numContacts = 0;
  sceneObjHitMovingPointVolGrabData_s data;
  data.from = wpFrom;
  data.to = wpTo;
  data.end = &end;
  data.mask = kGrabMask;
  data.workspace = hitWorkspace;
  SearchPartition(hitWorkspace, wpFrom, wpTo, 0.0f, sceneObjHitTestMovingPointVolGrabCallback, &data);
  return hitWorkspace->numContacts;
}
DETIP_NATIVE(sub_822662C0, sceneObjHitTestMovingPointVolGrab);

// sceneObjHitTestMovingSphereVol(hitWorkspace, wpFrom, wpTo, radius, mask): sceneObjHitTestMovingPointVol with a
// sphere.
int32_t sceneObjHitTestMovingSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius, uint32_t mask) {
  hitWorkspace->numContacts = 0;
  if (!LongEnough(wpFrom, wpTo)) {
    return 0;
  }
  sceneObjHitMovingSphereVolData_s data;
  data.radius = radius;
  data.from = wpFrom;
  data.to = wpTo;
  data.mask = mask;
  data.result = NewResult(hitWorkspace);
  data.hit = nullptr;
  data.workspace = hitWorkspace;
  SearchPartition(hitWorkspace, wpFrom, wpTo, radius, sceneObjHitTestMovingSphereVolCallback, &data);
  if (data.hit == nullptr) {
    return 0;
  }
  AddHit(hitWorkspace, data.hit);
  return 1;
}
DETIP_NATIVE(sub_822663C0, sceneObjHitTestMovingSphereVol);

// sceneObjHitTestMovingSphereVolGrab(hitWorkspace, wpFrom, wpTo, radius): sceneObjHitTestMovingPointVolGrab with a
// sphere; 0 for a move too short (name proposed).
int32_t sceneObjHitTestMovingSphereVolGrab(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wpFrom, ml::mlVec* wpTo, float radius) {
  if (!LongEnough(wpFrom, wpTo)) {
    return 0;
  }
  const ml::mlVec end = *wpTo;
  hitWorkspace->numContacts = 0;
  sceneObjHitMovingSphereVolGrabData_s data;
  data.radius = radius;
  data.from = wpFrom;
  data.to = wpTo;
  data.end = &end;
  data.mask = kGrabMask;
  data.workspace = hitWorkspace;
  SearchPartition(hitWorkspace, wpFrom, wpTo, radius, sceneObjHitTestMovingSphereVolGrabCallback, &data);
  return hitWorkspace->numContacts;
}
DETIP_NATIVE(sub_822664F8, sceneObjHitTestMovingSphereVolGrab);

// sceneObjHitTestStaticSphereVol(hitWorkspace, wp, radius, mask): the sphere at wp tested against the avatar volumes
// of the partition cubes it touches. The number of objects hit.
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask) {
  sceneObjHitStaticSphereVolData_s data;
  data.radius = radius;
  data.centre = wp;
  data.mask = mask;
  data.workspace = hitWorkspace;
  hitWorkspace->numContacts = 0;
  SearchPartition(hitWorkspace, wp, wp, radius, sceneObjHitTestStaticSphereVolCallback, &data);
  return hitWorkspace->numContacts;
}
DETIP_NATIVE(sub_822665F8, sceneObjHitTestStaticSphereVol);

// sceneObjHitGetCurrentHitResultList(hitWorkspace): where the results of the next object hit go (the list of the
// contact after the last), its list made or emptied.
Ptr<ds::dsList_s>* sceneObjHitGetCurrentHitResultList(sceneObjHitWorkspace_s* hitWorkspace) {
  Ptr<ds::dsList_s>* slot = &hitWorkspace->contacts[hitWorkspace->numContacts].hitResultList;
  ds::dsList_s* list = *slot;
  if (list == nullptr) {
    *slot = ds::dsListAllocX(static_cast<int32_t>(sizeof(hit::HitResult_s)), kResultsGrowBy);
  } else {
    uint8_t* const base = list->base;
    list->listSize = 0;
    list->top = base;
  }
  return slot;
}
DETIP_NATIVE(sub_82266680, sceneObjHitGetCurrentHitResultList);

// sceneObjMsgSendToAllInScene(scene, msg): msg sent to each avatar of the scene not being removed (IDA has it with the
// rex_ prefix).
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg) {
  const auto live = [](ds::dsLinkedListNode_s* node) {
    while (node != nullptr && avatar::avatarInstGetIsRemoved(avatar::avatarInstFromAvatarListNode(node)) != 0) {
      node = node->nextPtr;
    }
    return node;
  };
  ds::dsLinkedListNode_s* node = live(scene->obj.avatarListSentinel.nextPtr);
  while (node != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromAvatarListNode(node);
    node = live(node->nextPtr);
    obj::objInstSendMsg(avatar::avatarInstAsObj(avatar), msg);
  }
}
DETIP_NATIVE(sub_822666E8, sceneObjMsgSendToAllInScene);

}  // namespace detip::native::scene
