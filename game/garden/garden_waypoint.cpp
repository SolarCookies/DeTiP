// garden_waypoint, native: the garden's way point hubs (stage 1 game/garden/garden_waypoint.cpp): the hub markers of
// the scene visitors are sent to, which of their markers are taken and by whom, whether a hub suits a species, a free
// spawn point drawn at random, and their save.

#include <cmath>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatabg/pinatabg.h"
#include "game/scene/scene_pinata_target.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The hub markers (marker type 21), and the blocks a hub's list of taken markers grows by (a halfword each).
constexpr uint32_t kMarkerTypeHub = 21;
constexpr uint16_t kHubListGrowth = 3;

// The node type of a hub.
constexpr uint32_t kTypeHub = static_cast<uint32_t>(-30526);

// How near a target of the scene's group a hub's marker must be to suit (8.0 at 82152408).
constexpr float kSuitableDistance = 8.0f;

// A hub marker's kinds: a flying spot and a climbing spot, which the species needs the anim for.
constexpr uint32_t kKindFly = 1;
constexpr uint32_t kKindClimb = 2;

// The class with no name in the class name table, and a species with no climbing form.
constexpr int32_t kTagClassNone = 46;
constexpr int32_t kNoClimbTag = 3;

// What FindNearestInGroup is asked for: any type, any availability, any state.
constexpr int32_t kTargetAnyType = 0;
constexpr uint32_t kTargetAnyAvailability = 1;
constexpr int32_t kTargetAnyState = 1;

// The first marker of the hub type in the list, null for none.
//
// Retail quirk: a scene without a marker list hands the original guest address 0, whose word it reads as the marker
// count; natively there are no hubs.
marker::marker_Common_Structure_s* FirstHubMarker(marker::markerList_s* list) {
  if (list == nullptr || list->numMarkers == 0) {
    return nullptr;
  }
  marker::marker_Common_Structure_s* const first = marker::markerListFirstRecord(list);
  if (first->markerId == kMarkerTypeHub) {
    return first;
  }
  return marker::markerListGetNextOfType(list, first, kMarkerTypeHub);
}

}  // namespace

// meGetMarkers(wayPoints, scene): a hub for each hub marker of the scene's marker list, counted first, each with its
// marker, nothing taken and an empty list of taken markers (halfwords, growing by 3).
void meGetMarkers(gardenWayPointWorkspace_s* wayPoints, app::appScene_s* scene) {
  marker::markerList_s* const list = scene->marker.list;
  marker::marker_Common_Structure_s* marker = FirstHubMarker(list);
  wayPoints->hubCount = 0;
  if (marker == nullptr) {
    return;
  }
  int32_t count = 0;
  do {
    count = wayPoints->hubCount + 1;
    wayPoints->hubCount = count;
    marker = marker::markerListGetNextOfType(list, marker, kMarkerTypeHub);
  } while (marker != nullptr);
  if (count <= 0) {
    return;
  }
  wayPoints->hubList = static_cast<gardenWayPointHub_s*>(gl::glMemAlloc(static_cast<uint32_t>(count) * static_cast<uint32_t>(sizeof(gardenWayPointHub_s))));
  marker = FirstHubMarker(list);
  for (int32_t index = 0; index < wayPoints->hubCount; ++index) {
    gardenWayPointHub_s& hub = wayPoints->hubList[index];
    hub.markerUnit = reinterpret_cast<gardenHubMarker_s*>(marker);
    hub.inUse = 0;
    hub.inUseType = 0;
    ds::dsList2ConstructX(&hub.usedByUniqueIdList, static_cast<int32_t>(sizeof(uint16_t)), 0, 0);
    hub.usedByUniqueIdList.allocSize = kHubListGrowth;
    marker = marker::markerListGetNextOfType(list, marker, kMarkerTypeHub);
  }
}
DETIP_NATIVE(sub_824E9190, meGetMarkers);

// gardenWayPointDestruct(garden): every hub's list destroyed and the hubs freed.
void gardenWayPointDestruct(gardenMain_s* garden) {
  gardenWayPointWorkspace_s& wayPoints = garden->wayPoints;
  if (wayPoints.hubCount == 0) {
    return;
  }
  for (int32_t index = 0; index < wayPoints.hubCount; ++index) {
    ds::dsList2Destruct(&wayPoints.hubList[index].usedByUniqueIdList);
  }
  gl::glMemFree(wayPoints.hubList);
  wayPoints.hubList = nullptr;
  wayPoints.hubCount = 0;
}
DETIP_NATIVE(sub_824E9308, gardenWayPointDestruct);

// gardenWayPointsSetHubInUse(garden, hub, marker, user): one more of the hub's markers taken (marker), by user.
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t marker, uint32_t user) {
  gardenWayPointHub_s& unit = garden->wayPoints.hubList[hub];
  ++unit.inUse;
  unit.inUseType = user;
  uint16_t* const block = static_cast<uint16_t*>(ds::dsList2Insert(&unit.usedByUniqueIdList));
  *block = static_cast<uint16_t>(marker);
}
DETIP_NATIVE(sub_824E9378, gardenWayPointsSetHubInUse);

// gardenWayPointsFinishedWithHub(garden, marker): the marker given back in every hub in use that holds it; a hub with
// none taken loses its user.
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t marker) {
  gardenWayPointWorkspace_s& wayPoints = garden->wayPoints;
  for (int32_t index = 0; index < wayPoints.hubCount; ++index) {
    gardenWayPointHub_s& hub = wayPoints.hubList[index];
    if (hub.inUse == 0) {
      continue;
    }
    ds::dsList2_s& list = hub.usedByUniqueIdList;
    const uint16_t* const end = reinterpret_cast<const uint16_t*>(list.top.get());
    const uint16_t* entry = reinterpret_cast<const uint16_t*>(list.base.get());
    uint32_t position = 0;
    for (; entry < end; ++entry, ++position) {
      if (*entry == (marker & 0xFFFFu)) {
        break;
      }
    }
    if (!(entry < end)) {
      continue;
    }
    --hub.inUse;
    if (hub.inUse == 0) {
      hub.inUseType = 0;
    }
    ds::dsList2RemoveBlock(&list, list.base.get() + static_cast<uint32_t>(list.blockSize) * position);
  }
}
DETIP_NATIVE(sub_824E93E0, gardenWayPointsFinishedWithHub);

// gardenWayPointHub_Serialise(stream, hub): the hub's address (its marker field), the count taken, the taken markers
// and the user (its result not kept). Returns 1.
int32_t gardenWayPointHub_Serialise(serialiseStream_s* stream, gardenWayPointHub_s* hub) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenWayPointHub_s)));
  serialise::serialiseStreamRW_AddressX(stream, &hub->markerUnit, "markerUnit");
  serialise::RWInt(stream, &hub->inUse, "inUse");
  ds::dsList2_s* const list = &hub->usedByUniqueIdList;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(uint16_t)), "usedByUniqueIdList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    serialise::RWShort(stream, reinterpret_cast<uint16_t*>(block), "listEntry");
  }
  serialise::RWIntLeaveSuccess(stream, &hub->inUseType, "inUseType");
  return 1;
}
DETIP_NATIVE(sub_824E9AF0, gardenWayPointHub_Serialise);

// gardenWayPointWorkspace_Serialise(stream, wayPoints): the hub count, then each hub as a structure of a loop (when
// there is a hub list). Returns 1.
int32_t gardenWayPointWorkspace_Serialise(serialiseStream_s* stream, gardenWayPointWorkspace_s* wayPoints) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenWayPointWorkspace_s)));
  serialise::RWInt(stream, &wayPoints->hubCount, "hubCount");
  if (wayPoints->hubList == nullptr) {
    return 1;
  }
  stream->isSerialisingLoop = 1;
  for (int32_t index = 0; index < wayPoints->hubCount; ++index) {
    serialise::RWStructure(stream, &wayPoints->hubList[index], "hubList", kTypeHub, 1u, gardenWayPointHub_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824E9C60, gardenWayPointWorkspace_Serialise);

// meIsWaypointSuitable(group, tag, pos, direction, found): whether the group's target nearest pos (any type, any
// availability, any state, of at least the tag as its level, as the original asks) is within 8, available for the tag
// and reachable in the direction; that target goes into found (when given; null otherwise). Returns 1 when it suits.
//
// Retail quirk: the original reads the target's position before testing it for null (and then turns it down);
// natively a null target is turned down first, with the same result.
int32_t meIsWaypointSuitable(ds::dsHandleUnit_s* group, int32_t tag, const ml::mlVec* pos, uint32_t direction, Ptr<ds::dsHandleUnit_s>* found) {
  if (found != nullptr) {
    *found = nullptr;
  }
  const ::detip::native::support::supportPinataTargetHandle_s groupHandle = group;
  ::detip::native::support::supportPinataTargetHandle_s nearest = nullptr;
  ds::dsHandleUnit_s* const target = *::detip::native::support::supportPinataTargetFindNearestInGroup(&nearest, &groupHandle, nullptr, pos, tag, kTargetAnyType, kTargetAnyAvailability, kTargetAnyState);
  if (target == nullptr) {
    return 0;
  }
  const scene::scenePinataTargetUnion_s* const data = static_cast<const scene::scenePinataTargetUnion_s*>(target->object.get());
  if (data == nullptr) {
    return 0;
  }
  const float distance = Distance(*pos, data->target.pos);
  if (distance > kSuitableDistance) {
    return 0;
  }
  if (scene::scenePinataTargetIsAvailableEx(data, tag) == 0) {
    return 0;
  }
  const scene::scenePinataTargetHandle_s handle = target;
  if (scene::scenePinataTargetIsPathDirectionValid(&handle, static_cast<int32_t>(direction)) == 0) {
    return 0;
  }
  if (found != nullptr) {
    *found = target;
  }
  return 1;
}
DETIP_NATIVE(sub_824E99F0, meIsWaypointSuitable);

// meFindSuitableWaypointInHubForTag(garden, hub, tag, direction, out, found): whether the hub's marker suits the
// species: a flying or climbing spot needs the species' fly or climb anim (aid_anim_pinata_actor_<class>_<species>_fly
// or _climb) and then takes its flying or climbing form, and the target of the first background's target group (its
// +3716) nearest the marker must suit (meIsWaypointSuitable). The marker's position goes into out. The stats are let go
// either way. Returns 1 when it suits.
//
// Retail quirk: without stats for the tag the original reads its fields through guest address 0 and lowers the word at
// guest address 8; natively the hub does not suit.
int32_t meFindSuitableWaypointInHubForTag(gardenMain_s* garden, int32_t hub, int32_t tag, uint32_t direction, ml::mlVec* out, Ptr<ds::dsHandleUnit_s>* found) {
  avatar::avatarInst_s* const owner = app::appSceneGetFirstBackground(garden->scene);
  stats::statsManagerUnit_s* const stats = stats::meLoadStats(tag);
  if (stats == nullptr) {
    return 0;
  }
  const stats::statsCommon_s* const data = stats->common;
  int32_t useTag = stats::statsCommonGetItemTag(data);
  const uint32_t kind = garden->wayPoints.hubList[hub].markerUnit->kind;
  ds::dsHandleUnit_s* const group = owner != nullptr ? pinatabg::PinataBgOf(owner)->targetGroup.get() : nullptr;
  const bool hasGroup = group != nullptr;
  bool suits = hasGroup;
  if (hasGroup && (kind == kKindFly || kind == kKindClimb)) {
    const int32_t tagClass = ::detip::native::support::supportPinataTagClassify(data->ownTag);
    const char* const className = tagClass == kTagClassNone ? "Unknown" : ::detip::native::support::supportPinataTagClassName(tagClass);
    char animName[stats::kAidTextSize];
    libcmt::sprintf_s(animName, stats::kAidTextSize, "aid_anim_pinata_actor_%s_%s_%s", className, "%s", kind == kKindFly ? "fly" : "climb");
    char aid[stats::kAidTextSize];
    if (stats::statsCommonGetAid(data, aid, animName) == 0) {
      suits = false;
    } else if (kind == kKindFly) {
      useTag = stats::statsCommonGetFlyTag(data);
    } else {
      const int32_t climbTag = stats::statsCommonGetClimbTag(data);
      if (climbTag == kNoClimbTag) {
        suits = false;
      } else {
        useTag = climbTag;
      }
    }
  }
  --stats->refCount;
  if (!suits || !hasGroup) {
    return 0;
  }
  const gardenHubMarker_s* const marker = garden->wayPoints.hubList[hub].markerUnit;
  *out = marker->common.pos;
  return meIsWaypointSuitable(group, useTag, out, direction, found) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_824E97C8, meFindSuitableWaypointInHubForTag);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, type, tag, found): a hub drawn at random (each tried
// once) whose marker the entry point's mask allows and that suits the species: a hub in use only for the same entry
// type, a free one when its marker is kept for no type or this one. The hub's marker position goes into pos and its
// index into hub. Returns 1 when one was found.
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found) {
  gardenWayPointWorkspace_s& wayPoints = garden->wayPoints;
  ds::dsList2_s hubs;
  ds::dsList2ConstructX(&hubs, static_cast<int32_t>(sizeof(int32_t)), wayPoints.hubCount, 0);
  for (int32_t index = 0; index < wayPoints.hubCount; ++index) {
    *static_cast<int32_t*>(ds::dsList2Insert(&hubs)) = index;
  }

  uint32_t remaining = hubs.listSize;
  int32_t chosen = 0;
  if (remaining != 0) {
    while (chosen == 0) {
      const float unit = ml::RandomUnit();
      const float count = static_cast<float>(static_cast<int32_t>(remaining));
      const int32_t pick = static_cast<int32_t>(unit * count);
      uint8_t* const entry = hubs.base.get() + static_cast<uint32_t>(pick) * hubs.blockSize;
      const int32_t index = *reinterpret_cast<const int32_t*>(entry);
      const gardenWayPointHub_s& hubEntry = wayPoints.hubList[index];
      const gardenHubMarker_s* const marker = hubEntry.markerUnit;
      bool taken = false;
      if (allowed[marker->spawnPoint] != 0) {
        ml::mlVec inUsePos;
        ml::mlVec freePos;
        ml::mlVec* at = nullptr;
        if (hubEntry.inUse != 0) {
          if (static_cast<int32_t>(hubEntry.inUseType) == static_cast<int32_t>(type)) {
            at = &inUsePos;
          }
        } else {
          const int32_t keptFor = marker->entryType;
          if (keptFor == 0 || keptFor == static_cast<int32_t>(type)) {
            at = &freePos;
          }
        }
        if (at != nullptr && meFindSuitableWaypointInHubForTag(garden, index, tag, type, at, found) != 0) {
          chosen = 1;
          *pos = *at;
          *hub = index;
          taken = true;
        }
      }
      if (!taken) {
        ds::dsList2RemoveBlock(&hubs, entry);
        --remaining;
      }
      if (remaining == 0) {
        break;
      }
    }
  }
  // The list let go as the original inlines it: its blocks freed unless they are the spare list's.
  uint8_t* const first = hubs.base;
  if (first != nullptr && reinterpret_cast<uintptr_t>(first) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(&hubs) == 0) {
    gl::glMemFree(first);
  }
  return chosen;
}
DETIP_NATIVE(sub_824E94D0, gardenWayPointsGetUnusedSpawnPoint);

}  // namespace detip::native::garden
