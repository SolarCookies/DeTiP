// scene_region_box, native: the scene's region boxes (whether a point is in one, and the closest point on its boundary);
// the linker placed beside them a path check over a path object's path and the stepped bundle loading of a loading
// scene.

#include "game/scene/scene_region.h"

#include <algorithm>
#include <cmath>

#include "game/asset/asset.h"
#include "game/scene/scene_types.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The length of (a, b), the square root taken in double as the original's fsqrt.
float Length2d(float a, float b) {
  return std::sqrt(b * b + a * a);
}

}  // namespace

// scenePathPassesThrough(pathObject, pair, target, limit) (name proposed): whether the path of the path object's A*
// search reaches the target node, or steps across the pair's edge (pair[0] to pair[2] and pair[1] to pair[3], either
// way round from the node before), within its first limit + 1 nodes. The search must exist; the original reads through
// it unchecked.
int32_t scenePathPassesThrough(const scenePathObject_s* pathObject, const int32_t* pair, int32_t target, int32_t limit) {
  const ds::dsList_s* const path = pathObject->aStarInstance->path;
  if (path == nullptr) {
    return 0;
  }
  const int32_t count = static_cast<int32_t>(path->listSize);
  if (!(limit < count)) {
    limit = count - 1;
  }
  const uint8_t* const nodes = path->base;
  int32_t previous = reinterpret_cast<const astar::aStarPathUnit_s*>(nodes)->node;
  if (limit < 1) {
    return 0;
  }
  const uint32_t stride = path->blockSize;
  for (int32_t i = 1; i <= limit; ++i) {
    const int32_t node = reinterpret_cast<const astar::aStarPathUnit_s*>(nodes + stride * static_cast<uint32_t>(i))->node;
    if (node == target) {
      return 1;
    }
    int32_t side = -1;
    if (pair[0] == previous) {
      side = 1;
    } else if (pair[1] == previous) {
      side = 0;
    }
    if (side >= 0) {
      if (pair[side] == node) {
        return 1;
      }
      if (pair[side + 2] == node) {
        return 1;
      }
    }
    previous = node;
  }
  return 0;
}
DETIP_NATIVE(sub_82269B80, scenePathPassesThrough);

// sceneStreamLoadNextBundle(load) (name proposed): one step of loading the loading scene's bundles: the one loading
// waited for and freed (keeping what it preloaded), then the next one started; 1 once all are done, when the stream is
// reset.
int32_t sceneStreamLoadNextBundle(sceneMainLoadWorkspace_s* load) {
  asset::assetDbPackageManagerLoadUnit_s* const unit = &load->loadUnit.unit;
  if (load->bundleLoading != 0) {
    if (asset::assetDbPackageManagerIsUnitLoaded(unit) == 0) {
      return 0;
    }
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(unit);
    const uint32_t next = load->nextBundle;
    load->bundleLoading = 0;
    load->nextBundle = next + 1;
  }
  if (load->bundleLoading != 0) {
    return 1;
  }
  const uint32_t total = load->numBundles;
  const uint32_t next = load->nextBundle;
  if (!(next < total)) {
    load->nextBundle = 0;
    load->streamStarted = 0;
    return 1;
  }
  asset::assetDbPackageManagerLoadBundlesX(load->bundleAids[next], unit, 0, 0);
  load->bundleLoading = 1;
  return 0;
}
DETIP_NATIVE(sub_82269C40, sceneStreamLoadNextBundle);

// sceneRegionBoxGetClosestBoundaryPoint(box, pos, out, ignoreHeight): the point of the box's boundary closest to pos
// (clamped into the box; a point inside pushed out through its nearest face, through the top or bottom only when the
// height counts); 1 when the point was inside. Its half height is the larger of its other two half sizes (radiusY is
// not read). A turned box works in its own space. Retail quirk: it turns pos itself, not pos less the centre, into the
// box's space, and turns the result (centre included) back the same way.
int32_t sceneRegionBoxGetClosestBoundaryPoint(const sceneRegion_s* box, const ml::mlVec* pos, ml::mlVec* out, int32_t ignoreHeight) {
  const sceneRegionBox_s& shape = box->box;
  float dx;
  float dy;
  float dz;
  if (shape.yaw != 0.0f) {
    ml::mlVec turned;
    ml::mlVecRotateYaw(&turned, pos, -shape.yaw);
    dx = turned.x - shape.position.x;
    dy = turned.y - shape.position.y;
    dz = turned.z - shape.position.z;
  } else {
    dx = pos->x - shape.position.x;
    dy = pos->y - shape.position.y;
    dz = pos->z - shape.position.z;
  }
  const float halfX = shape.radiusX;
  const float halfZ = shape.radiusZ;
  const float halfY = std::max(halfZ, halfX);
  // Clamped into the box, one side at a time (fsel).
  const float atLeastX = std::max(-halfX, dx);
  ml::mlVec nearest{std::min(atLeastX, halfX), std::min(std::max(-halfY, dy), halfY), std::min(std::max(-halfZ, dz), halfZ)};
  const float inX = halfX - std::fabs(nearest.x);
  const float inY = halfY - std::fabs(nearest.y);
  const float inZ = halfZ - std::fabs(nearest.z);
  int32_t inside = 0;
  if (inX > 0.0f && inY > 0.0f && inZ > 0.0f) {
    if (inX < inY && inX < inZ) {
      const float face = shape.radiusX;
      nearest.x = nearest.x >= 0.0f ? face : -face;
    } else if (ignoreHeight == 0 && inY < inZ) {
      nearest.y = nearest.y >= 0.0f ? halfY : -halfY;
    } else {
      const float face = shape.radiusZ;
      nearest.z = nearest.z >= 0.0f ? face : -face;
    }
    inside = 1;
  }
  *out = shape.position + nearest;
  const float yaw = shape.yaw;
  if (yaw != 0.0f) {
    ml::mlVecRotateYaw(out, out, yaw);
  }
  return inside;
}
DETIP_NATIVE(sub_82269D08, sceneRegionBoxGetClosestBoundaryPoint);

// sceneRegionBoxIsInRegion(box, position, distance): whether the position is in the box (its height tested unless the
// box has kSceneRegionFlagXZOnly; a half height of 0 takes the larger of the other two); when it is not, how far
// outside it is (across, then with the height). A turned box works in its own space. A box tested across only always
// stores how far across the point is (0 inside); otherwise a point inside leaves distance alone.
int32_t sceneRegionBoxIsInRegion(const sceneRegion_s* box, const ml::mlVec* position, float* distance) {
  const sceneRegionBox_s& shape = box->box;
  ml::mlVec delta = *position - shape.position;
  const float yaw = shape.yaw;
  ml::mlVec offset = delta;
  if (yaw != 0.0f) {
    ml::mlVecRotateYaw(&offset, &offset, -yaw);
    delta.z = offset.z;
    delta.x = offset.x;
  }
  const float halfX = shape.radiusX;
  const float halfZ = shape.radiusZ;
  const float pastX = delta.x - halfX;
  const float pastZ = delta.z - halfZ;
  const float beforeX = -halfX - delta.x;
  const float beforeZ = -halfZ - delta.z;
  int32_t inside = 1;
  float across = 0.0f;
  if (beforeX > 0.0f || pastX > 0.0f || beforeZ > 0.0f || pastZ > 0.0f) {
    const float outBeforeX = std::max(0.0f, beforeX);
    const float outBeforeZ = std::max(0.0f, beforeZ);
    const float outX = std::max(outBeforeX, pastX);
    const float outZ = std::max(outBeforeZ, pastZ);
    inside = 0;
    across = Length2d(outX, outZ);
  }
  const bool testHeight = (box->flags & kSceneRegionFlagXZOnly) == 0;
  if (!testHeight) {
    *distance = across;
    return inside;
  }
  float above = 0.0f;
  const float height = std::fabs(position->y - shape.position.y);
  float halfY = shape.radiusY;
  if (halfY == 0.0f) {
    halfY = std::max(shape.radiusZ, shape.radiusX);
  }
  const float over = height - halfY;
  const bool heightInside = !(over > 0.0f);
  if (!heightInside) {
    above = over;
  }
  if (inside != 0 && heightInside) {
    return 1;
  }
  const float outAcross = std::max(0.0f, across);
  const float outAbove = std::max(0.0f, above);
  *distance = Length2d(outAcross, outAbove);
  return 0;
}
DETIP_NATIVE(sub_82269EB0, sceneRegionBoxIsInRegion);

}  // namespace detip::native::scene
