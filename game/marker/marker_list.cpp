// marker_list, native: a level's marker list: a heap copy of its markers asset (a count and the block's size, then the
// marker records one after another, marker_types.h), the lookups by id and by type, and the stream source marker the
// source file map puts here.

#include <cstring>

#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "core/native.h"
#include "game/scene/scene_types.h"

namespace detip::native::marker {

namespace {

// The marker after this one: the next record (the console steps by the type's size in its size table).
marker_Common_Structure_s* NextMarker(marker_Common_Structure_s* marker) {
  return markerNextRecord(marker);
}

// The byte offset of a marker in its list.
uint32_t OffsetOf(const markerList_s* list, const marker_Common_Structure_s* marker) {
  return static_cast<uint32_t>(reinterpret_cast<const uint8_t*>(marker) - reinterpret_cast<const uint8_t*>(list));
}

// The data the stream source marker's scene timer starts from (32 bytes, copied by sceneTimerCreate): three bytes the
// original sets as 4, 32 and 1, the marker's position, and its two sizes each after a zero.
struct StreamSourceTimerData {
  uint8_t unknown_00;
  uint8_t unknown_01;
  uint8_t unknown_02;
  uint8_t pad_03;
  mlVec position;
  float unknown_10;
  float sizeA;
  float unknown_18;
  float sizeB;
};
static_assert(sizeof(StreamSourceTimerData) == 0x20);

// sceneTimerCreate's third argument, which it does not read.
constexpr uint32_t kStreamSourceTimerKind = 3;

}  // namespace

// markerListAlloc(aid): a heap copy of a markers asset (its records, marker_types.h), its markers up to the type 0 one
// that ends them, with the count and the list's size; the asset is closed again. An empty list (count 0, size 8) when
// the asset is missing.
markerList_s* markerListAlloc(const uint8_t* aid) {
  uint32_t size = sizeof(markerList_s);
  const marker_s* data = asset::assetDbExists(aid) != 0 ? static_cast<const marker_s*>(asset::assetManOpen_821D1CD0(aid)) : nullptr;
  if (data == nullptr) {
    markerList_s* empty = static_cast<markerList_s*>(gl::glMemAlloc(sizeof(markerList_s)));
    empty->numMarkers = 0;
    empty->size = size;
    return empty;
  }
  uint32_t count = 0;
  while (data[count].common.markerId != kMarkerTypeEnd) {
    ++count;
  }
  size += count * static_cast<uint32_t>(sizeof(marker_s));
  markerList_s* list = static_cast<markerList_s*>(gl::glMemAlloc(size));
  if (count != 0) {
    std::memcpy(list + 1, data, count * sizeof(marker_s));
  }
  list->numMarkers = count;
  asset::assetManCloseData(data);
  list->size = size;
  return list;
}
DETIP_NATIVE(sub_82241740, markerListAlloc);

// markerStreamSourceExecute(marker, scene) (name proposed): a scene timer on the scene's background avatar, from the
// marker's position and two sizes; nothing without a background avatar. Always 0.
int32_t markerStreamSourceExecute(const marker_StreamSource_Structure_s* marker, app::appScene_s* scene) {
  avatar::avatarInst_s* background = app::appSceneGetBackgroundAvatar(scene);
  if (background == nullptr) {
    return 0;
  }
  StreamSourceTimerData data;
  data.unknown_00 = 4;
  data.unknown_01 = 32;
  data.unknown_02 = 1;
  data.pad_03 = 0;
  data.position = marker->common.pos;
  data.sizeA = marker->unknown_2C;
  data.unknown_10 = 0.0f;
  data.sizeB = marker->unknown_30;
  data.unknown_18 = 0.0f;
  scene::sceneTimerCreate(&scene->target, background, kStreamSourceTimerKind, 0, 0, &data);
  return 0;
}
DETIP_NATIVE(sub_822416A0, markerStreamSourceExecute);

// markerListGet(list, id): the marker with the unique id (its low 16 bits), null for none.
marker_Common_Structure_s* markerListGet(markerList_s* list, uint32_t id) {
  const uint32_t count = list->numMarkers;
  marker_Common_Structure_s* marker = markerListFirstRecord(list);
  if (count == 0) {
    return nullptr;
  }
  const uint32_t wanted = id & 0xFFFF;
  for (uint32_t i = 0;;) {
    if (marker->uniqueId == wanted) {
      return marker;
    }
    ++i;
    marker = NextMarker(marker);
    if (!(i < count)) {
      return nullptr;
    }
  }
}
DETIP_NATIVE(sub_82241888, markerListGet);

// markerListGetFirst(list): the first marker, null for an empty list.
marker_Common_Structure_s* markerListGetFirst(markerList_s* list) {
  if (list->numMarkers != 0) {
    return markerListFirstRecord(list);
  }
  return nullptr;
}
DETIP_NATIVE(sub_822418D8, markerListGetFirst);

// markerListGetNextOfType(list, marker, type): the next marker of the type (its low 16 bits) after this one within the
// list's size, null for none.
marker_Common_Structure_s* markerListGetNextOfType(markerList_s* list, marker_Common_Structure_s* marker, uint32_t type) {
  const uint32_t size = list->size;
  const uint32_t wanted = type & 0xFFFF;
  for (marker_Common_Structure_s* next = NextMarker(marker); OffsetOf(list, next) < size; next = NextMarker(next)) {
    if (next->markerId == wanted) {
      return next;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822418F0, markerListGetNextOfType);

}  // namespace detip::native::marker
