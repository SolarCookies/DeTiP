// garden_region, native: the garden's regions (stage 1 game/garden/garden_region.cpp): the garden, its fixed perimeter
// and the forest around it, as regions of the scene, and the questions asked of them: which region a position is in,
// the nearest boundary, clipping into one, a random place in one.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/garden/garden_support.h"
#include "game/scene/scene_region.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::garden {

using namespace support;

namespace {

// gardenRegionId_e: the kinds the garden's regions are made with, innermost last.
constexpr uint32_t kRegionForest = 1;
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kRegionNone = 4;

// sceneRegion_s.flags: the garden's regions are tested across only; an excluded region is skipped by the searches.
constexpr uint32_t kRegionFlags = scene::kSceneRegionFlagXZOnly;
constexpr uint32_t kRegionExcluded = 4;

constexpr float kFarthest = std::bit_cast<float>(0x7F7FFFFFu);  // 82161304, FLT_MAX
constexpr float kEpsilon = std::bit_cast<float>(0x34000000u);   // 8216110C, FLT_EPSILON
constexpr float kNudge = 16.0f;                                // 8200843C

// The centre every garden region is made around (an mlVec of 0 at 820EB760).
constexpr ml::mlVec kRegionCentre = {0.0f, 0.0f, 0.0f};

scene::sceneRegionWorkspace_s* Regions(const gardenMain_s* garden) {
  return &garden->scene->region;
}

scene::sceneRegion_s* RegionsBegin(const scene::sceneRegionWorkspace_s* regions) {
  return reinterpret_cast<scene::sceneRegion_s*>(regions->regionList.base.get());
}

scene::sceneRegion_s* RegionsEnd(const scene::sceneRegionWorkspace_s* regions) {
  return reinterpret_cast<scene::sceneRegion_s*>(regions->regionList.top.get());
}

// The first region of the kind, null for none.
scene::sceneRegion_s* FindRegion(const scene::sceneRegionWorkspace_s* regions, uint32_t id) {
  scene::sceneRegion_s* const end = RegionsEnd(regions);
  for (scene::sceneRegion_s* region = RegionsBegin(regions); region < end; ++region) {
    if (region->regionId == id) {
      return region;
    }
  }
  return nullptr;
}

// fsel(a - b, a, b) and fsel(a - b, b, a): the larger and the smaller of a and b when neither is a NaN.
float Larger(float a, float b) {
  return std::max(b, a);
}

float Smaller(float a, float b) {
  return std::min(a, b);
}

}  // namespace

// gardenRegionContainsPosition(regions, pos, region): 1 when a region of the kind holds pos.
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region) {
  scene::sceneRegion_s* const end = RegionsEnd(regions);
  for (scene::sceneRegion_s* unit = RegionsBegin(regions); unit < end; ++unit) {
    float distance = 0.0f;
    if (unit->regionId == region && scene::meInRegion(unit, pos, &distance) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8226A270, gardenRegionContainsPosition);

// The same for callers holding the regions without const (other modules declare it so).
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region) {
  return gardenRegionContainsPosition(static_cast<const scene::sceneRegionWorkspace_s*>(regions), pos, region);
}

// gardenRegionGetClosestBoundaryPoint(regions, type, pos, out, a): the point on the boundary of the regions of the kind
// nearest pos into out (0 when there are no regions at all). Returns 1 when pos is inside one of them. A region of a
// shape other than circle and box keeps the previous region's point.
//
// Retail quirk: before the first circle or box the point is what the original's stack held; natively it starts at 0.
int32_t gardenRegionGetClosestBoundaryPoint(scene::sceneRegionWorkspace_s* regions, uint32_t type, const ml::mlVec* pos, ml::mlVec* out, uint32_t a) {
  if (regions->regionList.top == regions->regionList.base) {
    *out = {};
    return 0;
  }
  scene::sceneRegion_s* const end = RegionsEnd(regions);
  scene::sceneRegion_s* unit = RegionsBegin(regions);
  if (!(unit < end)) {
    return 0;
  }
  float best = kFarthest;
  int32_t inside = 0;
  ml::mlVec candidate = {0.0f, 0.0f, 0.0f};
  for (; unit < end; ++unit) {
    if (unit->regionId != type) {
      continue;
    }
    int32_t hit = 0;
    if (unit->type < scene::kSceneRegionTypeBox) {
      const scene::sceneRegionCircle_s& circle = unit->circle;
      const ml::mlVec delta = *pos - circle.position;
      const float distance = Length(delta) + kEpsilon;
      const float scale = circle.radius / distance;
      candidate = circle.position + delta * scale;
      hit = distance < circle.radius ? 1 : 0;
    } else if (unit->type == scene::kSceneRegionTypeBox) {
      hit = scene::sceneRegionBoxGetClosestBoundaryPoint(unit, pos, &candidate, static_cast<int32_t>(a));
    }
    inside |= hit;
    const float distanceSqr = DistanceSq(*pos, candidate);
    if (distanceSqr < best) {
      best = distanceSqr;
      *out = candidate;
    }
  }
  return inside;
}
DETIP_NATIVE(sub_8226A2E0, gardenRegionGetClosestBoundaryPoint);

// gardenRegionConstruct(garden): the garden's three regions as boxes of the scene around the centre: the garden (its
// half width), the fixed perimeter and the forest. None without a garden width.
void gardenRegionConstruct(gardenMain_s* garden) {
  const float perimeterHalfWidth = static_cast<float>(garden->perimeterFixedHalfWidth);
  const float gardenHalfWidth = static_cast<float>(garden->gardenHalfWidth);
  const float forestHalfWidth = static_cast<float>(meCalculateForestHalfWidth(garden));
  if (!(gardenHalfWidth > 0.0f)) {
    return;
  }
  scene::sceneRegionInsertRegionBox(Regions(garden), kRegionGarden, kRegionFlags, 0u, &kRegionCentre, gardenHalfWidth, 0.0f, gardenHalfWidth, 0.0f, 0, 0, 0, 0, 0);
  scene::sceneRegionInsertRegionBox(Regions(garden), kRegionPerimeter, kRegionFlags, 0u, &kRegionCentre, perimeterHalfWidth, 0.0f, perimeterHalfWidth, 0.0f, 0, 0, 0, 0, 0);
  scene::sceneRegionInsertRegionBox(Regions(garden), kRegionForest, kRegionFlags, 0u, &kRegionCentre, forestHalfWidth, 0.0f, forestHalfWidth, 0.0f, 0, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_824E7BE0, gardenRegionConstruct);

// gardenRegionSetExclusionRegion(garden, id, exclude): the first region of the kind marked excluded (or not), and the
// flags of all its workspace's regions brought up to date.
//
// Retail quirk: without such a region the original works on guest address 0; natively nothing changes.
void gardenRegionSetExclusionRegion(gardenMain_s* garden, int32_t id, uint32_t exclude) {
  scene::sceneRegion_s* const region = FindRegion(Regions(garden), static_cast<uint32_t>(id));
  if (region == nullptr) {
    return;
  }
  scene::sceneRegionWorkspace_s* const workspace = region->regionWorkspace;
  if (exclude != 0) {
    region->flags |= kRegionExcluded;
    workspace->allUnitsFlags |= region->flags;
    return;
  }
  region->flags &= ~kRegionExcluded;
  scene::sceneRegion_s* const end = RegionsEnd(workspace);
  workspace->allUnitsFlags = 0;
  for (const scene::sceneRegion_s* other = RegionsBegin(workspace); other < end; ++other) {
    workspace->allUnitsFlags |= other->flags;
  }
}
DETIP_NATIVE(sub_824E7D30, gardenRegionSetExclusionRegion);

// gardenRegionClipOffset(garden, kind, pos, inset): pos moved inside the bounding box of the regions of the kind, shrunk
// by inset on x and z. Returns 1 when it moved, 0 when it was inside (or there is no such region).
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset) {
  ml::mlVec min = {0.0f, 0.0f, 0.0f};
  ml::mlVec max = {0.0f, 0.0f, 0.0f};
  if (scene::sceneRegionGetBoundingBoxXZ(Regions(garden), kind, &min, &max) == 0) {
    return 0;
  }
  const float x = pos->x;
  const float lowX = min.x + inset;
  const float lowZ = min.z + inset;
  const float highX = max.x - inset;
  const float highZ = max.z - inset;
  if (!(x < lowX) && !(pos->z < lowZ) && !(x > highX) && !(pos->z > highZ)) {
    return 0;
  }
  const float z = pos->z;
  const float clampedX = Larger(x, lowX);
  const float clampedZ = Larger(z, lowZ);
  pos->x = Smaller(clampedX, highX);
  pos->z = Smaller(clampedZ, highZ);
  return 1;
}
DETIP_NATIVE(sub_824E7DF8, gardenRegionClipOffset);

// gardenRegionContainsPositionMutuallyExclusive(garden, region, pos): 1 when a region of the kind holds pos and no
// region of a kind inside it (up to the garden's) does.
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos) {
  const scene::sceneRegionWorkspace_s* const regions = Regions(garden);
  if (gardenRegionContainsPosition(regions, pos, region) == 0) {
    return 0;
  }
  for (int32_t inner = static_cast<int32_t>(region) + 1; inner < static_cast<int32_t>(kRegionNone); ++inner) {
    if (gardenRegionContainsPosition(regions, pos, static_cast<uint32_t>(inner)) != 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824E7EF0, gardenRegionContainsPositionMutuallyExclusive);

// gardenRegionGetRegionIdFromPosition(garden, pos): the innermost kind of region holding pos, 4 for none.
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos) {
  const scene::sceneRegionWorkspace_s* const regions = Regions(garden);
  for (uint32_t id = kRegionGarden; id > 0; --id) {
    if (gardenRegionContainsPosition(regions, pos, id) != 0) {
      return static_cast<int32_t>(id);
    }
  }
  return static_cast<int32_t>(kRegionNone);
}
DETIP_NATIVE(sub_824E7F70, gardenRegionGetRegionIdFromPosition);

// gardenRegionGetSceneRegion(garden, id): the first region of the kind, or null.
scene::sceneRegion_s* gardenRegionGetSceneRegion(gardenMain_s* garden, int32_t id) {
  return FindRegion(Regions(garden), static_cast<uint32_t>(id));
}
DETIP_NATIVE(sub_824E7FC8, gardenRegionGetSceneRegion);

// gardenRegionGetRandomPosInRegionExclusive(garden, region, pos): a random position in the garden, or in the perimeter
// outside the garden. Returns 0 for other kinds.
//
// Retail quirk: the original reaches sceneRegionGetRandomPosInRegion by a tail call, and the A* search under it reads
// stack it never set, so what it finds depends on the caller's stack. Natively it is a plain call.
int32_t gardenRegionGetRandomPosInRegionExclusive(gardenMain_s* garden, int32_t region, ml::mlVec* pos) {
  scene::sceneRegionWorkspace_s* const regions = Regions(garden);
  if (region == static_cast<int32_t>(kRegionPerimeter)) {
    const scene::sceneRegion_s* const excluded = FindRegion(regions, kRegionGarden);
    const scene::sceneRegion_s* const perimeter = FindRegion(regions, kRegionPerimeter);
    return scene::sceneRegionGetRandomPosInRegion(regions, perimeter, excluded, pos);
  }
  if (region == static_cast<int32_t>(kRegionGarden)) {
    return scene::sceneRegionGetRandomPosInRegion(regions, FindRegion(regions, kRegionGarden), nullptr, pos);
  }
  return 0;
}
DETIP_NATIVE(sub_824E8000, gardenRegionGetRandomPosInRegionExclusive);

// gardenRegionGetClosestRegionId(garden, pos): the kind of the first region holding pos, else of the nearest region; 0
// without regions.
int32_t gardenRegionGetClosestRegionId(gardenMain_s* garden, const ml::mlVec* pos) {
  const scene::sceneRegionWorkspace_s* const regions = Regions(garden);
  const scene::sceneRegion_s* nearest = nullptr;
  float best = kFarthest;
  const scene::sceneRegion_s* const end = RegionsEnd(regions);
  const scene::sceneRegion_s* region = RegionsBegin(regions);
  for (; region < end; ++region) {
    float distance = kFarthest;
    if (scene::meInRegion(region, pos, &distance) != 0) {
      break;
    }
    if (nearest == nullptr || distance < best) {
      nearest = region;
      best = distance;
    }
  }
  const scene::sceneRegion_s* const chosen = region < end ? region : nearest;
  return chosen != nullptr ? static_cast<int32_t>(chosen->regionId) : 0;
}
DETIP_NATIVE(sub_824E80D0, gardenRegionGetClosestRegionId);

// gardenRegionContainsPositionNudged(garden, region, pos) (name proposed): 1 when pos, or pos moved 16 toward the centre
// on x and z, is in the garden region. The region asked about is not read.
int32_t gardenRegionContainsPositionNudged(gardenMain_s* garden, [[maybe_unused]] uint32_t region, const ml::mlVec* pos) {
  const scene::sceneRegionWorkspace_s* const regions = Regions(garden);
  if (gardenRegionContainsPosition(regions, pos, kRegionGarden) != 0) {
    return 1;
  }
  ml::mlVec nudged{pos->x < 0.0f ? pos->x + kNudge : pos->x - kNudge, pos->y, pos->z < 0.0f ? pos->z + kNudge : pos->z - kNudge};
  return gardenRegionContainsPosition(regions, &nudged, kRegionGarden);
}
DETIP_NATIVE(sub_824E8178, gardenRegionContainsPositionNudged);

}  // namespace detip::native::garden
