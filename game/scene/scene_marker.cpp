// scene_marker, native: the scene's markers (from its marker list asset): counting them, the first, the nth and the next
// of a type, and the closest to a position. The retail build only asks for type 5 (the sound sources) and folded that
// into the counting, nth and closest functions: their markerId is not read.

#include "game/scene/scene_control.h"

#include "game/marker/marker.h"
#include "game/marker/marker_types.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kFarthest = 1000000000.0f;  // 0x8216182C

// The one marker type the retail build asks for.
constexpr uint32_t kMarkerType = marker::kMarkerTypeSoundSource;

using marker::marker_Common_Structure_s;
using marker::markerList_s;

// The list's first marker, null for an empty list.
marker_Common_Structure_s* FirstMarker(markerList_s* list) {
  return list->numMarkers != 0 ? marker::markerListFirstRecord(list) : nullptr;
}

// The marker after marker: the next record (the console steps by its type's size).
marker_Common_Structure_s* NextMarker(marker_Common_Structure_s* marker) {
  return marker::markerNextRecord(marker);
}

// Whether marker is of the type (its low 16 bits).
bool IsOfType(const marker_Common_Structure_s* marker, uint32_t markerId) {
  return marker->markerId == (markerId & 0xFFFF);
}

uint16_t GetNext(sceneMarkerWorkspace_s* markerWorkspace, uint32_t uniqueId, int32_t wrap) {
  return sceneMarkerGetNextMarkerOfType(markerWorkspace, uniqueId, kMarkerType, wrap);
}

}  // namespace

// sceneMarkerGetTotalNumberOfType(markerWorkspace, markerId): how many markers of type 5 the scene has.
int32_t sceneMarkerGetTotalNumberOfType(sceneMarkerWorkspace_s* markerWorkspace, [[maybe_unused]] uint32_t markerId) {
  uint32_t id = sceneMarkerGetFirst(markerWorkspace, kMarkerType);
  if (id == 0) {
    return 0;
  }
  int32_t count = 1;
  id = GetNext(markerWorkspace, id, 0);
  while (id != 0) {
    ++count;
    id = GetNext(markerWorkspace, id, 0);
  }
  return count;
}
DETIP_NATIVE(sub_82263918, sceneMarkerGetTotalNumberOfType);

// sceneMarkerGetFirst(markerWorkspace, markerId): the unique id of the first marker of the type, 0 for none.
uint16_t sceneMarkerGetFirst(sceneMarkerWorkspace_s* markerWorkspace, uint32_t markerId) {
  markerList_s* const list = markerWorkspace->list;
  if (list == nullptr) {
    return 0;
  }
  const uint32_t count = list->numMarkers;
  marker_Common_Structure_s* marker = FirstMarker(list);
  for (uint32_t i = 0; i < count; ++i) {
    if (IsOfType(marker, markerId)) {
      return marker->uniqueId;
    }
    marker = NextMarker(marker);
  }
  return 0;
}
DETIP_NATIVE(sub_822639B0, sceneMarkerGetFirst);

// sceneMarkerGetNthOfType(markerWorkspace, markerId, n): the unique id of the nth marker of type 5 after the first,
// counting round the list; 0 without a list.
uint16_t sceneMarkerGetNthOfType(sceneMarkerWorkspace_s* markerWorkspace, [[maybe_unused]] uint32_t markerId, int32_t n) {
  if (markerWorkspace->list == nullptr) {
    return 0;
  }
  uint16_t id = GetNext(markerWorkspace, 0, 1);
  for (int32_t i = n; i > 0; --i) {
    id = GetNext(markerWorkspace, id, 1);
  }
  return id;
}
DETIP_NATIVE(sub_82263A20, sceneMarkerGetNthOfType);

// sceneMarkerGetClosestOfType(markers, pos, type): the unique id of the marker of type 5 closest to pos (a marker that
// cannot be found counts as at the origin), 0 for none. type is not read.
uint32_t sceneMarkerGetClosestOfType(sceneMarkerWorkspace_s* markers, const ml::mlVec* pos, [[maybe_unused]] uint32_t type) {
  markerList_s* const list = markers->list;
  if (list == nullptr) {
    return 0;
  }
  uint32_t closest = 0;
  float best = kFarthest;
  const int32_t total = sceneMarkerGetTotalNumberOfType(markers, kMarkerType);
  if (total <= 0) {
    return 0;
  }
  for (int32_t i = 0; i < total; ++i) {
    const uint32_t id = sceneMarkerGetNthOfType(markers, kMarkerType, i);
    const marker_Common_Structure_s* const marker = marker::markerListGet(list, id);
    ml::mlVec place{};
    if (marker != nullptr) {
      place = marker->pos;
    }
    const float distance = DistanceSq(*pos, place);
    if (distance < best) {
      closest = id;
      best = distance;
    }
  }
  return closest & 0xFFFF;
}
DETIP_NATIVE(sub_82263AA0, sceneMarkerGetClosestOfType);

// sceneMarkerGetNextMarkerOfType(markerWorkspace, uniqueId, markerId, wrap): the unique id of the next marker after
// uniqueId of the type (the type of the marker it starts from for type 0), round to the list's start with wrap; 0 when
// there is none. An unknown uniqueId starts from the first marker, which answers itself when of the type. An empty list
// answers 0 (the original reads guest memory at 0 for its first marker).
uint16_t sceneMarkerGetNextMarkerOfType(sceneMarkerWorkspace_s* markerWorkspace, uint32_t uniqueId, uint32_t markerId, int32_t wrap) {
  markerList_s* const list = markerWorkspace->list;
  if (list == nullptr) {
    return 0;
  }
  marker_Common_Structure_s* start = marker::markerListGet(list, uniqueId);
  if (start == nullptr) {
    start = FirstMarker(list);
    if (start == nullptr) {
      return 0;
    }
    if (IsOfType(start, markerId)) {
      return start->uniqueId;
    }
  }
  if ((markerId & 0xFFFF) == 0) {
    markerId = start->markerId;
  }
  marker_Common_Structure_s* marker = start;
  do {
    marker = NextMarker(marker);
    const uint32_t offset = static_cast<uint32_t>(reinterpret_cast<uint8_t*>(marker) - reinterpret_cast<uint8_t*>(list));
    if (!(offset < list->size) || marker == nullptr) {
      if (wrap == 0) {
        return 0;
      }
      marker = FirstMarker(list);
    }
    if (IsOfType(marker, markerId)) {
      break;
    }
  } while (marker != start);
  return IsOfType(marker, markerId) ? marker->uniqueId : 0;
}
DETIP_NATIVE(sub_82263B88, sceneMarkerGetNextMarkerOfType);

// The marker set's marker list (+0), read inline by the original.
marker::markerList_s* sceneMarkerWorkspaceGetList(const sceneMarkerWorkspace_s* markers) {
  return markers->list;
}

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's marker set (+0x588).
scene::sceneMarkerWorkspace_s* appSceneGetMarkers(appScene_s* scene) {
  return &scene->marker;
}

}  // namespace detip::native::app
