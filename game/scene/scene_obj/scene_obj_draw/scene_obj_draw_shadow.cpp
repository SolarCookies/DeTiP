// scene_obj_draw_shadow, native: the scene's avatars handed to the shadow casters, and a draw list's avatars sorted by
// their distance to the camera. Both are game data for the light module and the draw lists; nothing here draws. The
// opaque passes of this file (rex_meOpaquePass 82264E38, meOpaqueModelsPass 822651E8) drove Direct3D themselves and
// become the renderer's (docs/native_renderer.md, 3.5).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <vector>

#include "game/app/app_access.h"
#include "game/app/app_ticker.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/debug/debug_algorithms.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/ds/ds_linkedlist.h"
#include "game/garden/garden_types.h"
#include "game/light/light.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_obj.h"
#include "game/thread/thread.h"
#include "game/thread/thread_types.h"
#include "game/scene/scene_obj_pending.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::scene {

namespace {

// The shadow types scenePinataLightingShadowTypeCallback picks.
constexpr uint32_t kShadowNone = 0;
constexpr uint32_t kShadowBuffer = 2;
constexpr uint32_t kShadowCube = 3;

// The radius and height the background casts with.
constexpr float kBackgroundShadowSize = 1000.0f;

// The sort as the original makes it, from `node` on (the nodes before it already in order): each node takes its
// distance, then moves back past every node farther away, one swap at a time (an insertion sort on the linked list; a
// first node linked back to the list's sentinel just takes its distance). Natively it may stop,
// between two nodes, once it has made more than maxSwaps swaps; it returns the first node not yet placed, null when it
// placed them all. anyNaN is set when a distance is NaN.
ds::dsLinkedListNode_s* InsertionSortFrom(ds::dsLinkedListNode_s* node, uint32_t listIndex, const ml::mlVec& camera, size_t maxSwaps, bool* anyNaN) {
  size_t swaps = 0;
  while (node != nullptr) {
    if (swaps > maxSwaps) {
      return node;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(avatar::avatarInstFromDrawCameraNode(node, listIndex), &pos);
    const float distanceSq = DistanceSq(camera, pos);
    *anyNaN = *anyNaN || std::isnan(distanceSq);
    ds::dsLinkedListNode_s* before = node->prevPtr;
    ds::dsLinkedListNode_s* next = node->nextPtr;
    *avatar::avatarDrawCameraNodeGetDistanceSqr(node) = distanceSq;
    while (before->prevPtr != nullptr) {
      if (!(*avatar::avatarDrawCameraNodeGetDistanceSqr(node) < *avatar::avatarDrawCameraNodeGetDistanceSqr(before))) {
        break;
      }
      ds::dsLinkedListNode_s* farther = before->prevPtr;
      ds::meSortAvatars(node, before);
      before = farther;
      ++swaps;
    }
    node = next;
  }
  return nullptr;
}

// The whole sort as the original makes it: the first node only takes its distance, then the insertion sort from the
// second on.
void InsertionSortList(ds::dsLinkedListNode_s* list, uint32_t listIndex, const ml::mlVec& camera, bool* anyNaN) {
  ds::dsLinkedListNode_s* const first = list->nextPtr;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar::avatarInstFromDrawCameraNode(first, listIndex), &pos);
  const float distanceSq = DistanceSq(camera, pos);
  *anyNaN = *anyNaN || std::isnan(distanceSq);
  *avatar::avatarDrawCameraNodeGetDistanceSqr(first) = distanceSq;
  InsertionSortFrom(first->nextPtr, listIndex, camera, SIZE_MAX, anyNaN);
}

// A node of the list being sorted and its distance.
struct SortEntry {
  ds::dsLinkedListNode_s* node;
  float distanceSq;
};

// The list's nodes in their order, with their distances: those from `unplaced` on taken now (and written into their
// nodes, as the original writes them), the others as their nodes hold them.
void TakeEntries(ds::dsLinkedListNode_s* list, ds::dsLinkedListNode_s* unplaced, uint32_t listIndex, const ml::mlVec& camera, std::vector<SortEntry>& entries, bool* anyNaN) {
  entries.clear();
  bool measure = false;
  for (ds::dsLinkedListNode_s* node = list->nextPtr; node != nullptr; node = node->nextPtr) {
    measure = measure || node == unplaced;
    if (measure) {
      ml::mlVec pos;
      avatar::avatarPosGet(avatar::avatarInstFromDrawCameraNode(node, listIndex), &pos);
      const float distanceSq = DistanceSq(camera, pos);
      *anyNaN = *anyNaN || std::isnan(distanceSq);
      *avatar::avatarDrawCameraNodeGetDistanceSqr(node) = distanceSq;
    }
    entries.push_back({node, *avatar::avatarDrawCameraNodeGetDistanceSqr(node)});
  }
}

// The list linked again in the entries' order.
void Relink(ds::dsLinkedListNode_s* list, const std::vector<SortEntry>& entries) {
  ds::dsLinkedListNode_s* previous = list;
  for (const SortEntry& entry : entries) {
    previous->nextPtr = entry.node;
    entry.node->prevPtr = previous;
    previous = entry.node;
  }
  previous->nextPtr = nullptr;
}

// Native only: the sort as the original makes it while the list is nearly in order, which costs next to nothing, and a
// merge sort of the list in an array once the insertion sort has swapped more than kSwapsBeforeMergeSort nodes (the
// camera turned, or many avatars moved), where the insertion sort costs the square of the list's length
// (docs/native_threading.md 9.4 and 16.2). The nodes the insertion sort placed are in order among themselves, with equal
// distances in list order; a stable sort of them and the rest is then the stable sort of the whole list, which is the
// order the original's insertion sort reaches, as long as no distance is NaN. With a NaN the original's sort goes on.
// A list whose first node does not link back to the list (never seen) is left to the original's sort (meSortAvatars):
// there the first node is never compared, so it stays first.
constexpr size_t kSwapsBeforeMergeSort = 256;

void SortHybrid(ds::dsLinkedListNode_s* list, uint32_t listIndex, const ml::mlVec& camera) {
  bool anyNaN = false;
  ds::dsLinkedListNode_s* const unplaced = InsertionSortFrom(list->nextPtr, listIndex, camera, kSwapsBeforeMergeSort, &anyNaN);
  if (unplaced == nullptr) {
    return;
  }
  thread_local std::vector<SortEntry> entries;
  TakeEntries(list, unplaced, listIndex, camera, entries, &anyNaN);
  if (anyNaN) {
    InsertionSortFrom(unplaced, listIndex, camera, SIZE_MAX, &anyNaN);
    return;
  }
  std::stable_sort(entries.begin(), entries.end(), [](const SortEntry& a, const SortEntry& b) { return a.distanceSq < b.distanceSq; });
  Relink(list, entries);
}

// Native only: a caster the original's list turned away this tick (lightShadowShadowBufferAddLeftOut).
struct LeftOutCaster {
  avatar::avatarInst_s* avatar;
  float radius;
  uint32_t kind;
};

// Those of the list being filled. Game thread only.
std::vector<LeftOutCaster> g_leftOutCasters;

}  // namespace

// meBuildShadowLists(scene, avatar, isInGarden): the avatar added to the shadow caster list being filled, as the
// scene's shadow type callback says: a shadow buffer shadow (its kind the priority) or a cube shadow, the size its
// proximity sphere's radius; unless it casts none, is farther from the camera than the type's range (0 for any) or has
// no size. scene is not read.
void meBuildShadowLists([[maybe_unused]] app::appScene_s* scene, avatar::avatarInst_s* avatar, uint32_t isInGarden) {
  uint32_t type = 0;
  uint32_t kind = 0;
  float scale = 1.0f;
  float range = 0.0f;
  scenePinataLightingShadowTypeCallback(avatar, isInGarden, &type, &kind, &scale, &range);
  if (type == kShadowNone) {
    return;
  }
  const float size = avatar::avatarInstGetProximitySphereRadius(avatar);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (range > 0.0f) {
    ml::mlVec camera;
    cam::camMainGetPos(&camera);
    const float rangeSq = range * range;
    const float distanceSq = DistanceSq(camera, pos);
    if (distanceSq > rangeSq) {
      return;
    }
  }
  if (!(size > 0.0f)) {
    return;
  }
  const uint32_t listIndex = light::lightShadowGetShadowCasterListIndex();
  if (type == kShadowBuffer) {
    if (light::lightShadowShadowBufferAddShadow(avatar, size, size, 1, kind, 0, 0, 0, listIndex) < 0) {
      g_leftOutCasters.push_back({avatar, size, kind});
    }
  } else if (type == kShadowCube) {
    light::lightShadowCubeShadowBufferAddModelToShadowList(avatar, listIndex, size);
  }
}
DETIP_NATIVE(sub_82264CD8, meBuildShadowLists);

// meSortAvatars(scene, list, pass, listIndex): the avatars of a draw list (their nodes of view listIndex) sorted nearest
// the camera first. Each avatar's squared distance to the camera goes in its node, and the node moves back past every
// node farther away, one swap at a time (an insertion sort on the linked list). Without a camera the distances are to
// the origin. scene and pass are not read.
//
// Natively the insertion sort gives way to a merge sort of the list in an array once it has swapped many nodes
// (SortHybrid): the same distances in the same nodes and the same order, in n log n where the original takes the
// square of the list's length. The check mode sorts the list both ways and compares (debug_algorithms.h).
void meSortAvatars([[maybe_unused]] app::appScene_s* scene, ds::dsLinkedListNode_s* list, [[maybe_unused]] uint32_t pass, uint32_t listIndex) {
  DETIP_ZONE("meSortAvatars");
  ml::mlVec eye{};
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  if (camera != nullptr) {
    eye = camera->pos;
  }
  if (list->nextPtr == nullptr) {
    return;
  }
  bool anyNaN = false;
  if (debug::debugAlgorithmsOriginal() || list->nextPtr->prevPtr != list) {
    InsertionSortList(list, listIndex, eye, &anyNaN);
    return;
  }
  if (!debug::debugAlgorithmsCheck()) {
    SortHybrid(list, listIndex, eye);
    return;
  }

  // The check: the list sorted the native way, its order kept, then put back as it came and sorted the original's way.
  thread_local std::vector<SortEntry> before;
  thread_local std::vector<SortEntry> sorted;
  TakeEntries(list, nullptr, listIndex, eye, before, &anyNaN);
  SortHybrid(list, listIndex, eye);
  TakeEntries(list, nullptr, listIndex, eye, sorted, &anyNaN);
  Relink(list, before);
  InsertionSortList(list, listIndex, eye, &anyNaN);
  size_t at = 0;
  const ds::dsLinkedListNode_s* node = list->nextPtr;
  while (node != nullptr && at < sorted.size() && node == sorted[at].node && *avatar::avatarDrawCameraNodeGetDistanceSqr(const_cast<ds::dsLinkedListNode_s*>(node)) == sorted[at].distanceSq) {
    node = node->nextPtr;
    ++at;
  }
  const bool same = node == nullptr && at == sorted.size();
  debug::debugAlgorithmChecked(debug::AlgorithmCheck::kDrawSort, same, [&] { return std::format("the orders part at entry {} of {}", at, sorted.size()); });
  Relink(list, sorted);
}
DETIP_NATIVE(sub_82265088, meSortAvatars);

// sceneObjDrawShadowUpdate(scene): the shadow casters of the drawn scene gathered into this tick's list: its first
// background (the garden) always, its model drawn as it stands, then every avatar of the camera list with a shadow
// type (meBuildShadowLists). Whether the scene is a garden with its ground and its sun's light set goes to the shadow
// type callback. The original also reads the list's own sentinel as an avatar; natively the walk starts at its first
// node, and the casters the original's list turned away get a second look at the end.
void sceneObjDrawShadowUpdate(app::appScene_s* scene) {
  DETIP_ZONE("sceneObjDrawShadowUpdate");
  const garden::gardenMain_s* const garden = scene != nullptr && scene->game != nullptr ? scene->game->garden.get() : nullptr;
  const bool inGarden = garden != nullptr && garden->gardenWidth > 0 && diggablesurface::diggableSurfaceOfScene(scene) != nullptr && scene->light.valid == 1;
  cam::camManUpdateAndCalculateViewForActiveCameraX();
  const uint32_t list = rendermanager::rendermanagerGetSyncFlags()->synced != 0 ? 0 : app::appGetTickCount() & 1;
  thread::threadSpinLockNested_s* const lock = light::lightShadowGetShadowListLock(list);
  thread::threadSpinLockNestedLock(lock);
  light::lightShadowSetShadowCasterListIndex(list);
  light::lightShadowShadowBuffer_s& buffer = light::lightShadowGetShadowBuffers()->buffers[list];
  buffer.shadowCount = 0;
  buffer.lowPriorityShadowCount = 0;
  g_leftOutCasters.clear();
  if (avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene); background != nullptr) {
    light::lightShadowShadowBufferAddShadow(background, kBackgroundShadowSize, kBackgroundShadowSize, 0, 1, 1, 1, 0, list);
  }
  for (ds::dsLinkedListNode_s* node = scene->obj.cameraListSentinel[0].nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromDrawCameraNode(node, 0);
    if (avatar->_shadow.type != 0) {
      meBuildShadowLists(scene, avatar, inGarden ? 1 : 0);
    }
  }
  for (const LeftOutCaster& caster : g_leftOutCasters) {
    light::lightShadowShadowBufferAddLeftOut(caster.avatar, caster.radius, caster.kind, list);
  }
  thread::threadSpinLockNestedUnlock(lock);
}
DETIP_NATIVE(sub_82264AE0, sceneObjDrawShadowUpdate);

}  // namespace detip::native::scene
