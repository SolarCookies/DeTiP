// garden_perimeterbox, native: the places around the garden's perimeter box (stage 1
// game/garden/garden_perimeterbox.cpp): four corners and the sections of the four sides between them, the one nearest a
// position, a free A* spot near one, and their save.

#include <algorithm>

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_astar.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

constexpr float kCloseMargin = 32.0f;  // 8210A9EC

// The node type the first place is saved as (li r6,-19517).
constexpr uint32_t kTypePerimeterBox = static_cast<uint32_t>(-19517);

// The garden's region kinds the A* search uses: the garden's own (marked as being searched meanwhile) and the
// perimeter's, the one the spot is looked for in.
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionSearching = 4;

// The A* search's flags.
constexpr uint32_t kSearchFlags = 4;

// A place between start and end (each x, 0, z), its centre half way, as meAddCorners writes it: the ends stored first,
// the centre summed from them as stored, then halved.
void SetCorner(gardenPerimeterBoxPosition_s* position, float startX, float startZ, float endX, float endZ) {
  position->start = {startX, 0.0f, startZ};
  position->end = {endX, 0.0f, endZ};
  const ml::mlVec place = position->start + position->end;
  position->centre = place * 0.5f;
}

// The larger of value and floor, as fsel picks it (a NaN difference picks floor).
float AtLeast(float value, float floor) {
  return std::max(floor, value);
}

// The smaller of value and ceiling, as fsel picks it (a NaN difference picks value).
float AtMost(float value, float ceiling) {
  return std::min(value, ceiling);
}

// The first of the scene's regions of the kind, null for none.
scene::sceneRegion_s* FindRegion(app::appScene_s* scene, uint32_t kind) {
  ds::dsList2_s& regions = scene->region.regionList;
  scene::sceneRegion_s* const end = reinterpret_cast<scene::sceneRegion_s*>(regions.top.get());
  for (scene::sceneRegion_s* region = reinterpret_cast<scene::sceneRegion_s*>(regions.base.get()); region < end; ++region) {
    if (region->regionId == kind) {
      return region;
    }
  }
  return nullptr;
}

}  // namespace

// gardenPerimeterBoxWorkspace_Serialise(stream, workspace): the count, then the first place as a structure registered
// by its address. A place that fails to begin is dropped on reading, and the stream is not failed. Returns 1.
int32_t gardenPerimeterBoxWorkspace_Serialise(serialiseStream_s* stream, gardenPerimeterBoxWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenPerimeterBoxWorkspace_s)));
  serialise::RWInt(stream, &workspace->count, "listCount");
  gardenPerimeterBoxPosition_s* const positions = workspace->positions;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, positions, "list", kTypePerimeterBox, 1u) != 0) {
    gardenPerimeterBox_Serialise(stream, positions);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    workspace->positions = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_824E7AE8, gardenPerimeterBoxWorkspace_Serialise);

// gardenPerimeterBoxConstruct(garden): the box's sides split into whole sections by the garden's width over the fixed
// perimeter width (rounded down, at least 1), the places allocated ((sections + 1) * 4 of them), and the corners and
// sides added. A garden with no width or perimeter width gets none.
void gardenPerimeterBoxConstruct(gardenMain_s* garden) {
  const float width = static_cast<float>(garden->gardenWidth);
  const float depth = static_cast<float>(garden->perimeterFixedWidth);
  if (!(depth > 0.0f) || !(width > 0.0f)) {
    return;
  }
  const float ratio = width / depth;
  int32_t sections = ml::fpu::ConvertToInt32TowardZero(ratio);
  if (static_cast<float>(sections) > ratio) {
    sections -= 1;
  }
  if (sections == 0) {
    sections = 1;
  }
  gardenPerimeterBoxWorkspace_s* const positions = &garden->perimeterBoxes;
  const uint32_t count = static_cast<uint32_t>(sections + 1) << 2;
  positions->count = static_cast<int32_t>(count);
  positions->positions = static_cast<gardenPerimeterBoxPosition_s*>(gl::glMemAlloc(count * static_cast<uint32_t>(sizeof(gardenPerimeterBoxPosition_s))));
  meAddCorners(positions, depth, width, static_cast<uint32_t>(sections));
  meAddSides(positions, depth, width, static_cast<uint32_t>(sections));
}
DETIP_NATIVE(sub_824E74D8, gardenPerimeterBoxConstruct);

// gardenPerimeterBox_Serialise(stream, box): the place's centre and its two ends (saved as min and max), each a vector
// structure registered by its address. Returns 1.
int32_t gardenPerimeterBox_Serialise(serialiseStream_s* stream, gardenPerimeterBoxPosition_s* box) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenPerimeterBoxPosition_s)));
  serialise::RWStructure(stream, &box->centre, "centre", ml::kTypeIdVec, 1u, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &box->start, "min", ml::kTypeIdVec, 1u, ml::mlVec_Serialise);
  serialise::RWStructure(stream, &box->end, "max", ml::kTypeIdVec, 1u, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824E7958, gardenPerimeterBox_Serialise);

// gardenPerimeterBoxGetNearest(garden, pos): the centre of the place nearest pos across the ground (x and z), the
// first of equal ones; null when there are none.
const ml::mlVec* gardenPerimeterBoxGetNearest(gardenMain_s* garden, const ml::mlVec* pos) {
  float nearest = 0.0f;
  const gardenPerimeterBoxPosition_s* found = nullptr;
  const gardenPerimeterBoxWorkspace_s& boxes = garden->perimeterBoxes;
  const gardenPerimeterBoxPosition_s* const first = boxes.positions;
  for (int32_t index = 0; index < boxes.count; ++index) {
    const gardenPerimeterBoxPosition_s* const position = first + index;
    const float distance = DistanceSqXZ(*pos, position->centre);
    if (found == nullptr || !(distance >= nearest)) {
      found = position;
      nearest = distance;
    }
  }
  return found != nullptr ? &found->centre : nullptr;
}
DETIP_NATIVE(sub_824E75E8, gardenPerimeterBoxGetNearest);

// meAddCorners(positions, depth, width, sections): the four corner places, the first and then one after each side's
// sections (every sections + 1 places), each between two points half the width and half the width plus the depth out
// from the middle.
void meAddCorners(gardenPerimeterBoxWorkspace_s* positions, float depth, float width, uint32_t sections) {
  gardenPerimeterBoxPosition_s* const list = positions->positions;
  const float inner = width * 0.5f;
  const float outer = inner + depth;
  const uint32_t stride = sections + 1;
  SetCorner(list, -outer, inner, -inner, outer);
  SetCorner(list + stride, inner, inner, outer, outer);
  SetCorner(list + stride * 2, inner, -outer, outer, -inner);
  SetCorner(list + stride * 3, -outer, -outer, -inner, -inner);
}
DETIP_NATIVE(sub_824E6E38, meAddCorners);

// meAddSide(out, cursor, half, step, count): count places from out, each centred on the cursor with its ends half back
// and half on (x and z, y 0), the cursor moved on by step after each. The original unrolls the loop by four.
void meAddSide(gardenPerimeterBoxPosition_s* out, ml::mlVec* cursor, const ml::mlVec* half, const ml::mlVec* step, int32_t count) {
  for (int32_t index = 0; index < count; ++index) {
    gardenPerimeterBoxPosition_s& position = out[index];
    position.centre = *cursor;
    position.start = {cursor->x - half->x, 0.0f, cursor->z - half->z};
    position.end = {cursor->x + half->x, 0.0f, cursor->z + half->z};
    *cursor += *step;
  }
}
DETIP_NATIVE(sub_824E7050, meAddSide);

// meAddSides(positions, depth, width, sections): the sections of the four sides, each after its corner and a width over
// sections long, walking round the box: along x, back along z, back along x, then along z.
void meAddSides(gardenPerimeterBoxWorkspace_s* positions, float depth, float width, uint32_t sections) {
  const float sectionCount = static_cast<float>(static_cast<int32_t>(sections));
  const float halfDepth = depth * 0.5f;
  const float halfWidth = width * 0.5f;
  const float length = width / sectionCount;
  const float inner = halfWidth - halfDepth;
  const float outer = halfWidth + halfDepth;
  const float halfLength = length * 0.5f;
  const int32_t count = static_cast<int32_t>(sections);
  gardenPerimeterBoxPosition_s* const list = positions->positions;
  ml::mlVec cursor = {-inner, 0.0f, outer};
  ml::mlVec half = {halfLength, 0.0f, halfDepth};
  ml::mlVec step = {length, 0.0f, 0.0f};
  meAddSide(list + 1, &cursor, &half, &step, count);
  cursor = {outer, 0.0f, inner};
  half = {halfDepth, 0.0f, halfLength};
  step = {0.0f, 0.0f, -length};
  meAddSide(list + (sections + 2), &cursor, &half, &step, count);
  cursor = {inner, 0.0f, -outer};
  half = {halfLength, 0.0f, halfDepth};
  step = {-length, 0.0f, 0.0f};
  meAddSide(list + (sections * 2 + 3), &cursor, &half, &step, count);
  cursor = {-outer, 0.0f, -inner};
  half = {halfDepth, 0.0f, halfLength};
  step = {0.0f, 0.0f, length};
  meAddSide(list + (sections * 3 + 4), &cursor, &half, &step, count);
}
DETIP_NATIVE(sub_824E7308, meAddSides);

// gardenPerimeterBoxGetAStarPosWithinClose(garden, box, out, space): a free A* spot (sceneAStar's
// GetUnoccupiedPositionWithinXZBoxSource, into out) between the place's two ends, each kept within the garden's half
// width (the start from -half - 32 to half, the end from -half to half + 32), in the perimeter region, with room for
// space. The garden's region is marked as being searched (flag 4) meanwhile, and its workspace's flags rebuilt after.
// box is the centre gardenPerimeterBoxGetNearest returned, the first member of its place. Returns the search's result.
//
// Stage 1 passes the caller's leftover f1 (the stand space meGetWalkToLocation passes) on to the search; natively it is
// the space parameter. Retail quirk: without a garden region the original reads and writes through guest address 0;
// natively the marking is skipped.
int32_t gardenPerimeterBoxGetAStarPosWithinClose(gardenMain_s* garden, const ml::mlVec* box, ml::mlVec* out, float space) {
  const gardenPerimeterBoxPosition_s* const position = reinterpret_cast<const gardenPerimeterBoxPosition_s*>(box);
  const float endX = position->end.x;
  const float endZ = position->end.z;
  const float startX = position->start.x;
  const float startZ = position->start.z;
  const float close = static_cast<float>(garden->gardenHalfWidth);
  const float low = -close;
  const float high = close + kCloseMargin;
  const float lowest = low - kCloseMargin;
  const ml::mlVec endBox = {AtMost(AtLeast(endX, low), high), position->start.y, AtMost(AtLeast(endZ, low), high)};
  const ml::mlVec startBox = {AtMost(AtLeast(startX, lowest), close), position->start.y, AtMost(AtLeast(startZ, lowest), close)};

  app::appScene_s* const scene = garden->scene;
  scene::sceneRegion_s* const marked = FindRegion(scene, kRegionGarden);
  if (marked != nullptr) {
    marked->flags |= kRegionSearching;
    scene::sceneRegionWorkspace_s* const workspace = marked->regionWorkspace;
    workspace->allUnitsFlags |= marked->flags;
  }

  const scene::sceneRegion_s* const perimeter = FindRegion(scene, kRegionPerimeter);
  const int32_t found = scene::sceneAStarGetUnoccupiedPositionWithinXZBoxSource(&scene->aStar, nullptr, &startBox, &endBox, perimeter, nullptr, out, kSearchFlags, 0u, space, nullptr);

  scene::sceneRegion_s* const searched = FindRegion(scene, kRegionGarden);
  if (searched != nullptr) {
    searched->flags &= ~kRegionSearching;
    scene::sceneRegionWorkspace_s* const workspace = searched->regionWorkspace;
    const scene::sceneRegion_s* const end = reinterpret_cast<const scene::sceneRegion_s*>(workspace->regionList.top.get());
    workspace->allUnitsFlags = 0;
    for (const scene::sceneRegion_s* region = reinterpret_cast<const scene::sceneRegion_s*>(workspace->regionList.base.get()); region < end; ++region) {
      workspace->allUnitsFlags |= region->flags;
    }
  }
  return found;
}
DETIP_NATIVE(sub_824E7770, gardenPerimeterBoxGetAStarPosWithinClose);

}  // namespace detip::native::garden
