// scene_region, native: the scene's regions: a list of 64 byte entries (spheres, upright cylinders and turned boxes,
// each with flags, a kind and a tag), made from the level's region markers, the lookups of the region a position is
// in, and their serialisers.

#include "game/scene/scene_region.h"

#include <cmath>

#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The kind sceneRegionGetFirstOfKind3Position looks for.
constexpr uint32_t kRegionIdKind3 = 3;

// The node types of a region's two shapes.
constexpr uint32_t kNodeRegionBox = 11021;
constexpr uint32_t kNodeRegionCircle = 11022;

// The regions of the workspace's list, first and one past the last.
sceneRegion_s* RegionsBegin(const sceneRegionWorkspace_s* regions) {
  return reinterpret_cast<sceneRegion_s*>(regions->regionList.base.get());
}

sceneRegion_s* RegionsEnd(const sceneRegionWorkspace_s* regions) {
  return reinterpret_cast<sceneRegion_s*>(regions->regionList.top.get());
}

// The first region whose flags meet the mask and which holds the position (and, with useId and an id, has that tag or
// none); null for none, or when no region has a flag of the mask.
sceneRegion_s* FindRegion(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask, bool useId, uint32_t id) {
  if ((regions->allUnitsFlags & mask) == 0) {
    return nullptr;
  }
  sceneRegion_s* const top = RegionsEnd(regions);
  for (sceneRegion_s* region = RegionsBegin(regions); region < top; ++region) {
    if ((region->flags & mask) == 0) {
      continue;
    }
    if (useId && id != 0 && region->tag != 0 && id != region->tag) {
      continue;
    }
    float distance;
    if (meInRegion(region, pos, &distance) != 0) {
      return region;
    }
  }
  return nullptr;
}

}  // namespace

// sceneRegionInsertRegionBox(regions, kind, flags, parentMarker, centre, x, y, z, yaw, extraData1 to 4, id): a box
// region of the kind made at the centre with its three half sizes and its yaw.
sceneRegion_s* sceneRegionInsertRegionBox(sceneRegions_s* regions, uint32_t kind, uint32_t flags, uint32_t parentMarker, const ml::mlVec* centre, float x, float y, float z, float yaw, int32_t extraData1, int32_t extraData2, int32_t extraData3, int32_t extraData4, int32_t id) {
  sceneRegion_s* const region = meMakeRegion(regions, kSceneRegionTypeBox, kind, flags, parentMarker, extraData1, extraData2, extraData3, extraData4, id);
  region->box.position = *centre;
  region->box.radiusX = x;
  region->box.radiusY = y;
  region->box.radiusZ = z;
  region->box.yaw = yaw;
  return region;
}
DETIP_NATIVE(sub_8226A148, sceneRegionInsertRegionBox);

// sceneRegionGetRandomPosInRegion(regions, region, excludeRegion, out): an unoccupied position in the region on the
// scene's A* graph (outside excludeRegion), put on the floor; 0 when there is no region or no room.
int32_t sceneRegionGetRandomPosInRegion(sceneRegionWorkspace_s* regions, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out) {
  if (region == nullptr) {
    return 0;
  }
  app::appScene_s* const scene = regions->scene;
  if (sceneAStarGetUnoccupiedPositionWithinRegion(&scene->aStar, region, excludeRegion, out, 0.0f, nullptr) == 0) {
    return 0;
  }
  sceneExtentGetSafeFloorPositionFromXZ(&scene->extent, out);
  return 1;
}
DETIP_NATIVE(sub_8226A1F0, sceneRegionGetRandomPosInRegion);

// sceneRegionGetRegionFlags(regions, pos, mask): the first region of the mask that holds the position, null for none.
sceneRegion_s* sceneRegionGetRegionFlags(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask) {
  return FindRegion(regions, pos, mask, false, 0);
}
DETIP_NATIVE(sub_8226A490, sceneRegionGetRegionFlags);

// sceneRegionGetRegionFlagsWithIgnoreOption(regions, pos, mask, unused, id): as sceneRegionGetRegionFlags, only among
// the regions without a tag or with the id given (any region for id 0).
sceneRegion_s* sceneRegionGetRegionFlagsWithIgnoreOption(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask, [[maybe_unused]] uint32_t unused, uint32_t id) {
  return FindRegion(regions, pos, mask, true, id);
}
DETIP_NATIVE(sub_8226A510, sceneRegionGetRegionFlagsWithIgnoreOption);

// sceneRegionGetFirstOfKind3Position(regions, unused, out) (name proposed): the centre of the first region of kind 3
// when it is a circle or a box, the origin otherwise (and when there is none).
void sceneRegionGetFirstOfKind3Position(const sceneRegionWorkspace_s* regions, [[maybe_unused]] uint32_t unused, ml::mlVec* out) {
  sceneRegion_s* const top = RegionsEnd(regions);
  for (const sceneRegion_s* region = RegionsBegin(regions); region < top; ++region) {
    if (region->regionId != kRegionIdKind3) {
      continue;
    }
    *out = {};
    if (region->type <= kSceneRegionTypeBox) {
      *out = region->circle.position;
    }
    return;
  }
  *out = {};
}
DETIP_NATIVE(sub_8226A6A0, sceneRegionGetFirstOfKind3Position);

// meInRegion(region, position, distance): whether the position is in the region. A box asks sceneRegionBoxIsInRegion;
// a sphere stores how far outside the position is when it is; a cylinder (kSceneRegionFlagXZOnly) compares across only
// and stores nothing. Other shapes hold nothing.
int32_t meInRegion(const sceneRegion_s* region, const ml::mlVec* position, float* distance) {
  const uint16_t type = region->type;
  if (type == kSceneRegionTypeBox) {
    return sceneRegionBoxIsInRegion(region, position, distance);
  }
  if (type > kSceneRegionTypeBox) {
    return 0;
  }
  const sceneRegionCircle_s& circle = region->circle;
  if ((region->flags & kSceneRegionFlagXZOnly) == 0) {
    const float outside = Distance(*position, circle.position) - circle.radius;
    if (outside > 0.0f) {
      *distance = outside;
      return 0;
    }
    return 1;
  }
  return DistanceXZ(*position, circle.position) < circle.radius ? 1 : 0;
}
DETIP_NATIVE(sub_8226AF30, meInRegion);

// meMakeRegion(regions, shape, kind, flags, parentMarker, extraData1 to 4, id): a new region entry filled in (its shape
// left to the caller), an id above 1 kept as its tag (0 otherwise), and its flags added to the regions'.
sceneRegion_s* meMakeRegion(sceneRegions_s* regions, uint32_t shape, uint32_t kind, uint32_t flags, uint32_t parentMarker, int32_t extraData1, int32_t extraData2, int32_t extraData3, int32_t extraData4, int32_t id) {
  sceneRegion_s* const region = static_cast<sceneRegion_s*>(ds::dsList2Insert(&regions->regionList));
  region->type = static_cast<uint16_t>(shape);
  region->regionId = kind;
  region->flags = flags;
  region->parentMarker = static_cast<uint16_t>(parentMarker);
  region->regionWorkspace = regions;
  region->extraData1 = extraData1;
  region->extraData2 = extraData2;
  region->extraData3 = extraData3;
  region->extraData4 = extraData4;
  region->tag = id > 1 ? static_cast<uint32_t>(id) : 0u;
  regions->allUnitsFlags |= flags;
  return region;
}
DETIP_NATIVE(sub_8226AFE0, meMakeRegion);

// sceneRegionWorkspace_Serialise(stream, toBeSerialised): the regions through the dsList2 serialise loop, then the flags
// of all of them. Returns 1.
int32_t sceneRegionWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneRegionWorkspace_s* toBeSerialised) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneRegionWorkspace_s));
  ds::dsList2_s* const list = &toBeSerialised->regionList;
  for (uint8_t* region = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(sceneRegion_s)), "regionList"); region != nullptr; region = ds::dsList2SerialiseLoopX(stream, list, region)) {
    sceneRegion_Serialise(stream, reinterpret_cast<sceneRegion_s*>(region));
  }
  serialise::RWInt(stream, &toBeSerialised->allUnitsFlags, "allUnitsFlags");
  return 1;
}
DETIP_NATIVE(sub_8226A720, sceneRegionWorkspace_Serialise);

// sceneRegion_Serialise(stream, region): a region: its kind, flags (the result not kept), shape, parent marker,
// workspace pointer, four extra words and tag (the result not kept), then its shape's structure, a box for a box and a
// circle for a circle (none for any other shape). Returns 1.
int32_t sceneRegion_Serialise(serialise::serialiseStream_s* stream, sceneRegion_s* region) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneRegion_s));
  serialise::RWInt(stream, &region->regionId, "regionId");
  serialise::RWIntLeaveSuccess(stream, &region->flags, "flags");
  serialise::RWShort(stream, &region->type, "type");
  serialise::RWShort(stream, &region->parentMarker, "parentMarker");
  serialise::RWPointer(stream, &region->regionWorkspace, "regionWorkspace");
  serialise::RWInt(stream, &region->extraData1, "extraData1");
  serialise::RWInt(stream, &region->extraData2, "extraData2");
  serialise::RWInt(stream, &region->extraData3, "extraData3");
  serialise::RWInt(stream, &region->extraData4, "extraData4");
  serialise::RWIntLeaveSuccess(stream, &region->tag, "tag");
  const uint16_t type = region->type;
  if (type == kSceneRegionTypeBox) {
    serialise::RWStructure(stream, &region->box, "box", kNodeRegionBox, 1, sceneRegionBox_Serialise);
  } else if (type < kSceneRegionTypeBox) {
    serialise::RWStructure(stream, &region->circle, "circle", kNodeRegionCircle, 1, sceneRegionCircle_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_8226A7F8, sceneRegion_Serialise);

// sceneRegionCircle_Serialise(stream, circle): a circle: its position, radius and squared radius. Returns 1.
int32_t sceneRegionCircle_Serialise(serialise::serialiseStream_s* stream, sceneRegionCircle_s* circle) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneRegionCircle_s));
  serialise::RWStructure(stream, &circle->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &circle->radius, "radius");
  serialise::RWFloat(stream, &circle->radSqr, "radSqr");
  return 1;
}
DETIP_NATIVE(sub_8226ABD8, sceneRegionCircle_Serialise);

// sceneRegionBox_Serialise(stream, box): a box: its position, its three half sizes and its yaw. Returns 1.
int32_t sceneRegionBox_Serialise(serialise::serialiseStream_s* stream, sceneRegionBox_s* box) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneRegionBox_s));
  serialise::RWStructure(stream, &box->position, "position", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &box->radiusX, "radiusX");
  serialise::RWFloat(stream, &box->radiusY, "radiusY");
  serialise::RWFloat(stream, &box->radiusZ, "radiusZ");
  serialise::RWFloat(stream, &box->yaw, "yaw");
  return 1;
}
DETIP_NATIVE(sub_8226AD38, sceneRegionBox_Serialise);

// sceneRegionBoxIsInRegionXZ(box, pos) (name proposed): whether pos is inside the box across, its height not tested. A
// turned box works in its own space.
int32_t sceneRegionBoxIsInRegionXZ(const sceneRegion_s* box, const ml::mlVec* pos) {
  const sceneRegionBox_s& shape = box->box;
  ml::mlVec delta = *pos - shape.position;
  const float yaw = shape.yaw;
  ml::mlVec offset = delta;
  if (yaw != 0.0f) {
    ml::mlVecRotateYaw(&offset, &offset, -yaw);
    delta.z = offset.z;
    delta.x = offset.x;
  }
  const float halfX = shape.radiusX;
  if (-halfX - delta.x > 0.0f || delta.x - halfX > 0.0f) {
    return 0;
  }
  const float halfZ = shape.radiusZ;
  if (-halfZ - delta.z > 0.0f || delta.z - halfZ > 0.0f) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8226A070, sceneRegionBoxIsInRegionXZ);

// sceneRegionGetBoundingBoxXZ(regions, kind, min, max): the bounds across of the first region of the kind (its
// centre's height for both); 0 when there is none, or it is neither a circle nor a box.
int32_t sceneRegionGetBoundingBoxXZ(sceneRegions_s* regions, uint32_t kind, ml::mlVec* min, ml::mlVec* max) {
  sceneRegion_s* const top = RegionsEnd(regions);
  sceneRegion_s* region = RegionsBegin(regions);
  for (; region < top; ++region) {
    if (region->regionId == kind) {
      break;
    }
  }
  if (!(region < top)) {
    return 0;
  }
  const uint16_t type = region->type;
  if (type == kSceneRegionTypeCircle) {
    const sceneRegionCircle_s& circle = region->circle;
    *min = {circle.position.x - circle.radius, circle.position.y, circle.position.z - circle.radius};
    const float radius = circle.radius;
    *max = {radius + circle.position.x, circle.position.y, radius + circle.position.z};
    return 1;
  }
  if (type != kSceneRegionTypeBox) {
    return 0;
  }
  const sceneRegionBox_s& box = region->box;
  *min = {box.position.x - box.radiusX, box.position.y, box.position.z - box.radiusZ};
  const float halfX = box.radiusX;
  *max = {halfX + box.position.x, box.position.y, box.radiusZ + box.position.z};
  return 1;
}
DETIP_NATIVE(sub_8226A5B0, sceneRegionGetBoundingBoxXZ);

// The fields of a region other areas and modules read inline (native only).
uint16_t sceneRegionGetShape(const sceneRegion_s* region) {
  return region->type;
}

const ml::mlVec* sceneRegionGetCentre(const sceneRegion_s* region) {
  return &region->circle.position;
}

float sceneRegionGetRadius(const sceneRegion_s* region) {
  return region->circle.radius;
}

float sceneRegionGetBoxHalfZ(const sceneRegion_s* region) {
  return region->box.radiusZ;
}

float sceneRegionGetBoxYaw(const sceneRegion_s* region) {
  return region->box.yaw;
}

uint32_t sceneRegionGetTag(const sceneRegion_s* region) {
  return region->tag;
}

}  // namespace detip::native::scene
