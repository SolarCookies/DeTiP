// garden_perimeter, native: the garden's perimeter of stones (stage 1 game/garden/garden_perimeter.cpp): the stone
// count and spacing for the garden's width, the four edges of stones made, moved to a new size, raised, dropped and
// freed, the actors and props put right after a resize, the diggable surface's white line, the weather the perimeter
// keeps while it moves, and the saves of all of it.

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/garden/garden.h"
#include "game/garden/garden_geometry_pending.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/player/player.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_interp.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

constexpr float kSpacingExtra = 8.0f;   // 82152408, the stones stand this far out past the garden's half width
constexpr float kGroundLift = std::bit_cast<float>(0x3DCCCCCDu);  // 8215C720, 0.1: a stone stands above the ground
constexpr float kThrowTargetY = -7.0f;  // 82161448, the y a stone thrown to a new place aims for, under the ground
constexpr float kOutsideGap = 20000.0f;  // 8215C728, how far beyond the edge an avatar outside is put
constexpr float kStrayDistance = 8.0f;   // native only: a stone this far from its place, on x or z, is out of place
constexpr float kSearchRadius = 75.0f;  // 82BF8010, the largest radius the free spot search looks out to

// The white line: how near the garden's half width must be to its largest to count as full size (0.01), and the
// line's thickness (0.005, twice that at full size or outside the main garden).
constexpr float kWhiteLineTolerance = std::bit_cast<float>(0x3C23D70Au);  // 820E62A4
constexpr float kWhiteLineThickness = std::bit_cast<float>(0x3BA3D70Au);  // 82161910

// The times the weather's cloud cover and rain take to go back to the perimeter's values (settled), and to full
// (resize), in fractions of a day.
constexpr float kCloudBackTime = std::bit_cast<float>(0x3C2AAAABu);  // 821619D0
constexpr float kRainBackTime = std::bit_cast<float>(0x3BAAAAABu);   // 821619CC
constexpr float kCloudFullTime = std::bit_cast<float>(0x3B088889u);  // 82161174
constexpr float kRainFullTime = std::bit_cast<float>(0x3A888889u);   // 821619D4

// The stone: its tag, the spawn's flags, and the mode a stone prop is thrown in, raised (2) or dropped (3).
constexpr int32_t kStoneTag = 733;
constexpr uint32_t kStoneSpawnFlags = 6;
constexpr uint32_t kPropModeThrown = 4;
constexpr uint32_t kStoneThrown = 1;
constexpr uint32_t kStoneRaised = 2;
constexpr uint32_t kStoneDropped = 3;

// objNetSyncInst_s.properties: the stone syncs.
constexpr uint32_t kNetSyncProperty = 1;

// The garden's region kinds: the perimeter's and the garden's own.
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionGarden = 3;

// The pinata classes the reposition looks at: residents and class 2 have not settled until they arrive; props.
constexpr uint32_t kTagClassResident = 0;
constexpr uint32_t kTagClass2 = 2;
constexpr uint32_t kTagClassProp = 27;

// The free spot search's flags and the region's kind (the perimeter's).
constexpr uint32_t kSearchFlags = 4;

// The edges and corners meGetRepositioningEdgeOrCorner tells apart, 8 for none.
constexpr uint32_t kEdgeNone = 8;

// The four width thresholds' assets, and the bytes a stage 1 aid text holds.
constexpr const char* kWidthLevelNames[4] = {"widthLevel0", "widthLevel1", "widthLevel2", "widthLevel3"};
constexpr uint32_t kWidthLevels = 4;

// The node types of the perimeter's save: a linked list node, a stone, and the stone counts.
constexpr uint32_t kTypeLinkedListNode = 1003;
constexpr uint32_t kTypeStone = 46023;
constexpr uint32_t kTypeNumStones = static_cast<uint32_t>(-19515);

// gardenPerimeterStaticWorkspace (dword_83DBE2C0 in the guest, saved as "disableStoneGeneration"): set, the perimeter
// makes no stones. Nothing in retail sets it.
int32_t gDisableStoneGeneration = 0;

// The stone whose list node is node (the node is the stone's first member).
gardenPerimeterStone_s* StoneOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<gardenPerimeterStone_s*>(node);
}

// An avatar taken out of the scene, unless it is already being deleted.
void RemoveFromScene(avatar::avatarInst_s* avatar) {
  if (avatar->deleteListNode.prevPtr != nullptr) {
    return;
  }
  scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
  scene::meRemoveInst(avatar);
}

// A stone taken out of its list.
void Unlink(gardenPerimeterStone_s* stone) {
  ds::dsLinkedListNode_s* const previous = stone->node.prevPtr;
  ds::dsLinkedListNode_s* const next = stone->node.nextPtr;
  if (previous != nullptr) {
    previous->nextPtr = next;
  }
  if (stone->node.nextPtr != nullptr) {
    stone->node.nextPtr->prevPtr = stone->node.prevPtr;
  }
  stone->node.prevPtr = nullptr;
  stone->node.nextPtr = nullptr;
}

// A stone taken out of its list and freed.
void UnlinkAndFree(gardenPerimeterStone_s* stone) {
  Unlink(stone);
  gl::glMemFree(stone);
}

// The stones of a list from its first, counted from the root of the chain the list's node starts (followed back
// through the previous links).
int32_t StoneCount(gardenPerimeterList_s* list) {
  ds::dsLinkedListNode_s* root = list;
  for (ds::dsLinkedListNode_s* up = list->prevPtr; up != nullptr; up = up->prevPtr) {
    root = up;
  }
  int32_t count = 0;
  for (ds::dsLinkedListNode_s* node = root->nextPtr; node != nullptr; node = node->nextPtr) {
    ++count;
  }
  return count;
}

// A weather value sent back towards target from where it is, over time (in the weather's units, fractions of a day).
void BlendWeather(ml::mlFloatBlend_s* value, float target, float time) {
  const float clamped = ml::mlInterpKeepInRange(value, target);
  value->from = value->value;
  value->to = clamped;
  value->elapsedTime = 0.0f;
  value->blendTime = time;
}

// The weather's cloud cover and rain sent back to the values the perimeter kept, and the light levels sent to the
// other boxes.
void RestoreWeather(app::appScene_s* scene, const gardenPerimeterWorkspace_s* perimeter) {
  weather::weatherObject_s& weather = scene->weather;
  BlendWeather(&weather.cloudCover, perimeter->prevCloudCover, kCloudBackTime);
  BlendWeather(&weather.precipitationLevel, perimeter->prevPrecipitationLevel, kRainBackTime);
  entity::scenecontrol::entitySceneControlPinataWeatherController_meSendLightLevels(perimeter->prevCloudCover, perimeter->prevPrecipitationLevel, 0u);
}

// The props that stay where they are when the perimeter moves (tags 733, 734, 859 to 867, 872 to 882, 906 and 917, the
// switch table at 824E5554); every other prop outside the garden is removed.
bool PropStays(int32_t tag) {
  const uint32_t index = static_cast<uint32_t>(tag - kStoneTag);
  if (index > 184) {
    return false;
  }
  return index <= 1 || (index >= 126 && index <= 134) || (index >= 139 && index <= 149) || index == 173 || index == 184;
}

// One edge of the perimeter: its stones, the corner its first stone stands at (half the garden's width plus 8 out from
// the centre) and which way the next ones go, along x (axis 0) or z (axis 1).
struct PerimeterEdge {
  ds::dsLinkedListNode_s* list;
  float x;
  float z;
  bool negate;
  uint32_t axis;
};

// The four edges: top, right, bottom, left.
std::array<PerimeterEdge, 4> PerimeterEdges(gardenMain_s* garden) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  const float half = static_cast<float>(garden->gardenHalfWidth) + kSpacingExtra;
  return {{{&perimeter.topSentinel, -half, half, false, 0}, {&perimeter.rightSentinel, half, half, true, 1}, {&perimeter.bottomSentinel, half, -half, true, 0}, {&perimeter.leftSentinel, -half, -half, false, 1}}};
}

// Whether a stone of the edge stands away from its place, the spacing apart from the corner on.
bool EdgeHasStray(const PerimeterEdge& edge, float spacing) {
  const float step = edge.negate ? -spacing : spacing;
  ml::mlVec place = {edge.x, 0.0f, edge.z};
  for (const ds::dsLinkedListNode_s* node = edge.list->nextPtr; node != nullptr; node = node->nextPtr) {
    const avatar::avatarInst_s* const avatar = reinterpret_cast<const gardenPerimeterStone_s*>(node)->avatar;
    if (avatar != nullptr) {
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      if (std::abs(pos.x - place.x) > kStrayDistance || std::abs(pos.z - place.z) > kStrayDistance) {
        return true;
      }
    }
    (edge.axis == 0 ? place.x : place.z) += step;
  }
  return false;
}

// The first avatar node of the scene's avatar list from node on whose avatar is not being deleted, or null.
ds::dsLinkedListNode_s* CountedNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

// The first of the scene's regions of the kind, null for none.
const scene::sceneRegion_s* FindRegion(const app::appScene_s* scene, uint32_t kind) {
  const ds::dsList2_s& regions = scene->region.regionList;
  const scene::sceneRegion_s* const end = reinterpret_cast<const scene::sceneRegion_s*>(regions.top.get());
  for (const scene::sceneRegion_s* region = reinterpret_cast<const scene::sceneRegion_s*>(regions.base.get()); region < end; ++region) {
    if (region->regionId == kind) {
      return region;
    }
  }
  return nullptr;
}

// The A* surface table of an avatar's own path search (its path object's A* instance), which the free spot checks
// are told to use.
const astar::aStarSurfaceTable_s* AvatarSurfaceTable(const avatar::avatarInst_s* avatar) {
  return &avatar->_pathObject.pathObject->aStarInstance->surfaces;
}

}  // namespace

// gardenPerimeterSetParameters(garden, length): the stone count of the first of the three sizes whose threshold the
// length does not pass (wanted mode 1), and the spacing of the stones over the length.
//
// Retail quirk: a length past the third threshold but not past the fourth gets no stones (count 0, wanted mode 3, the
// spacing left), while one past the fourth keeps the count it had and only has its spacing worked out again.
void gardenPerimeterSetParameters(gardenMain_s* garden, int32_t length) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  perimeter.prevNumEdgeStones = perimeter.numEdgeStones;
  const int32_t* const thresholds = perimeter.widthThresholds;
  bool sized = true;
  int32_t count = 0;
  if (!(thresholds[0] < length)) {
    count = perimeter.numStones.stones[0];
  } else if (!(thresholds[1] < length)) {
    count = perimeter.numStones.stones[1];
  } else if (!(thresholds[2] < length)) {
    count = perimeter.numStones.stones[2];
  } else if (thresholds[3] < length) {
    sized = false;
  } else {
    perimeter.numEdgeStones = 0;
    perimeter.wantedMode = kPerimeterModeDrop;
    return;
  }
  if (sized) {
    perimeter.numEdgeStones = count;
    perimeter.wantedMode = kPerimeterModeResize;
  }
  const int32_t stones = perimeter.numEdgeStones;
  perimeter.prevStoneSpacing = perimeter.stoneSpacing;
  perimeter.stoneSpacing = (static_cast<float>(length) + kSpacingExtra) / static_cast<float>(stones);
}
DETIP_NATIVE(sub_824E4210, gardenPerimeterSetParameters);

// meDeleteStones(garden, scene, removeAvatars): the stones of the four edges (top, right, bottom, left) freed, their
// avatars taken out of the scene when asked. The scene is not read.
void meDeleteStones(gardenMain_s* garden, [[maybe_unused]] app::appScene_s* scene, uint32_t removeAvatars) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  meReleaseStoneMem(StoneOf(perimeter.topSentinel.nextPtr), perimeter.numEdgeStones, static_cast<int32_t>(removeAvatars));
  meReleaseStoneMem(StoneOf(perimeter.rightSentinel.nextPtr), perimeter.numEdgeStones, static_cast<int32_t>(removeAvatars));
  meReleaseStoneMem(StoneOf(perimeter.bottomSentinel.nextPtr), perimeter.numEdgeStones, static_cast<int32_t>(removeAvatars));
  meReleaseStoneMem(StoneOf(perimeter.leftSentinel.nextPtr), perimeter.numEdgeStones, static_cast<int32_t>(removeAvatars));
}
DETIP_NATIVE(sub_824E4B70, meDeleteStones);

// meReleaseStoneMem(stone, count, removeAvatars): up to count stones from this one unlinked and freed, their avatars
// taken out of the scene first when asked (unless already being deleted).
void meReleaseStoneMem(gardenPerimeterStone_s* stone, int32_t count, int32_t removeAvatars) {
  if (count <= 0) {
    return;
  }
  for (int32_t index = 0; index < count && stone != nullptr; ++index) {
    gardenPerimeterStone_s* const next = StoneOf(stone->node.nextPtr);
    Unlink(stone);
    avatar::avatarInst_s* const avatar = stone->avatar;
    if (avatar != nullptr && removeAvatars != 0) {
      RemoveFromScene(avatar);
    }
    stone->avatar = nullptr;
    gl::glMemFree(stone);
    stone = next;
  }
}
DETIP_NATIVE(sub_824E4BE8, meReleaseStoneMem);

// gardenPerimeterStaticWorkspace_Serialise(stream, workspace): the flag that holds the stones back (a 4 byte
// structure). Returns 1.
int32_t gardenPerimeterStaticWorkspace_Serialise(serialiseStream_s* stream, int32_t* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*workspace)));
  serialise::RWInt(stream, workspace, "disableStoneGeneration");
  return 1;
}
DETIP_NATIVE(sub_824E5EF8, gardenPerimeterStaticWorkspace_Serialise);

// gardenPerimeterRemoveLinkWithKey(list, avatar) (name proposed): the first stone after the list's node whose avatar is
// the key unlinked and freed. The stones are counted from the root of the chain first, and the search stops after that
// many.
//
// Retail quirk: the original reads the next stone from the stone it just freed, whose link is 0, so the search ends
// there; natively it stops without reading freed memory.
void gardenPerimeterRemoveLinkWithKey(gardenPerimeterList_s* list, avatar::avatarInst_s* avatar) {
  const int32_t count = StoneCount(list);
  ds::dsLinkedListNode_s* node = list->nextPtr;
  for (int32_t index = 0; index < count && node != nullptr; ++index) {
    gardenPerimeterStone_s* const stone = StoneOf(node);
    if (stone->avatar == avatar) {
      UnlinkAndFree(stone);
      return;
    }
    node = node->nextPtr;
  }
}
DETIP_NATIVE(sub_824E5E28, gardenPerimeterRemoveLinkWithKey);

// gardenPerimeterStone_Serialise(stream, stone): the stone's list node as a structure, then its avatar pointer.
// Returns 1.
int32_t gardenPerimeterStone_Serialise(serialiseStream_s* stream, gardenPerimeterStone_s* stone) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenPerimeterStone_s)));
  serialise::RWStructure(stream, &stone->node, "link", kTypeLinkedListNode, 1u, ds::dsLinkedListNode_Serialise);
  serialise::RWPointer(stream, &stone->avatar, "stoneAvatar");
  return 1;
}
DETIP_NATIVE(sub_824E5F90, gardenPerimeterStone_Serialise);

// gardenPerimeterTick(garden): a mode change waits for the stones still moving to finish: resize moves on to raise,
// raise to settled, and drop (unless this box is a client) first sends the weather back to the values the perimeter
// kept before it settles.
void gardenPerimeterTick(gardenMain_s* garden) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  const int32_t mode = perimeter.mode;
  if (mode != kPerimeterModeResize && mode != kPerimeterModeRaise && mode != kPerimeterModeDrop) {
    return;
  }
  if (perimeter.numStonesWorking > 0) {
    return;
  }
  if (mode == kPerimeterModeResize) {
    gardenPerimeter_meSetMode(garden, &perimeter, kPerimeterModeRaise);
    return;
  }
  if (mode == kPerimeterModeDrop && live::liveSessionInstIsClient(0u) == 0) {
    RestoreWeather(garden->scene, &perimeter);
  }
  gardenPerimeter_meSetMode(garden, &perimeter, kPerimeterModeSettled);
}
DETIP_NATIVE(sub_824E40E8, gardenPerimeterTick);

// meGetRepositioningEdgeOrCorner(avatar, pos, halfDepth, halfWidth): which edge or corner of the garden pos is moved
// out past (0 to 7), or 8 for none: x and z tested against the half width, and z against the half depth for the last
// four. The avatar is not read.
int32_t meGetRepositioningEdgeOrCorner([[maybe_unused]] const avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t halfDepth, int32_t halfWidth) {
  const float minWidth = static_cast<float>(static_cast<int32_t>(0u - static_cast<uint32_t>(halfWidth)));
  const float maxWidth = static_cast<float>(halfWidth);
  if (!(pos->x < minWidth) && pos->x < maxWidth) {
    return pos->z > maxWidth ? 0 : 1;
  }
  if (!(pos->z < minWidth) && pos->z < maxWidth) {
    return pos->x > maxWidth ? 3 : 2;
  }
  if (!(pos->z < maxWidth) && pos->z < static_cast<float>(halfDepth)) {
    return !(pos->x < minWidth) ? 5 : 4;
  }
  if (!(pos->z < static_cast<float>(static_cast<int32_t>(0u - static_cast<uint32_t>(halfDepth)))) && pos->z < minWidth) {
    return !(pos->x < minWidth) ? 7 : 6;
  }
  return static_cast<int32_t>(kEdgeNone);
}
DETIP_NATIVE(sub_824E4F10, meGetRepositioningEdgeOrCorner);

// gardenPerimeterNumStones_Serialise(stream, counts): the stone counts of the three sizes. Returns 1.
int32_t gardenPerimeterNumStones_Serialise(serialiseStream_s* stream, gardenPerimeterNumStones_s* counts) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenPerimeterNumStones_s)));
  serialise::RWInt(stream, &counts->stones[0], "level0_NumStones");
  serialise::RWInt(stream, &counts->stones[1], "level1_NumStones");
  serialise::RWInt(stream, &counts->stones[2], "level2_NumStones");
  return 1;
}
DETIP_NATIVE(sub_824E6078, gardenPerimeterNumStones_Serialise);

// meUpdateStones(garden, scene): the stones of the four edges (top, right, bottom, left) thrown to their new places
// from their corners (half the garden's width plus 8 out from the centre, y 0) at the new spacing, the old spacing
// spreading the stones added; what the count grew by sets the time the stones take (4 a stone). The old count then
// takes the new.
void meUpdateStones(gardenMain_s* garden, app::appScene_s* scene) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  const int32_t count = perimeter.numEdgeStones;
  int32_t previous = perimeter.prevNumEdgeStones;
  const int32_t added = static_cast<int32_t>(static_cast<uint32_t>(count) - static_cast<uint32_t>(previous));
  if (added < 0) {
    previous = count;
  }
  if (added > 0) {
    perimeter.numStonesWorking = static_cast<int32_t>(static_cast<uint32_t>(added) << 2);
  }
  for (const PerimeterEdge& edge : PerimeterEdges(garden)) {
    ml::mlVec corner = {edge.x, 0.0f, edge.z};
    const float spacing = perimeter.stoneSpacing;
    const float previousSpacing = perimeter.prevStoneSpacing;
    meUpdateEdge(scene, edge.list, &corner, edge.negate ? -spacing : spacing, edge.negate ? -previousSpacing : previousSpacing, previous, edge.axis, added);
  }
  perimeter.prevNumEdgeStones = perimeter.numEdgeStones;
}
DETIP_NATIVE(sub_824E4A10, meUpdateStones);

// gardenPerimeterReturnStrayStones(garden): a loaded garden with a stone away from its place has its stones moved there
// as a resize moves them (native only). Until December 2026 this program sent the stones a wider garden adds to the old
// border, and saves keep where they stand.
void gardenPerimeterReturnStrayStones(gardenMain_s* garden) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  if (perimeter.mode != kPerimeterModeSettled || !(perimeter.numEdgeStones > 0) || live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  for (const PerimeterEdge& edge : PerimeterEdges(garden)) {
    if (EdgeHasStray(edge, perimeter.stoneSpacing)) {
      platform::LogInfo("garden: a border stone stands away from its place; the stones move to the border");
      gardenPerimeter_meSetMode(garden, &perimeter, kPerimeterModeResize);
      return;
    }
  }
}

// terrain_meUpdateWhiteLine(garden): the scene's diggable surface's white line set from the garden: its distance from
// the centre half the ratio of the garden's half width to its largest, its thickness 0.005, doubled when the two are
// within 0.01 of each other or the garden is not the main one. In the main garden of any scene but the new front
// end's, a scene with an influence map also has the grass on the garden's edge cleared.
void terrain_meUpdateWhiteLine(gardenMain_s* garden) {
  diggablesurface::diggablesurfaceInst_s* const surface = SceneSurface(garden->scene);
  if (surface == nullptr) {
    return;
  }
  const float halfWidth = static_cast<float>(garden->gardenHalfWidth);
  const float size = static_cast<float>(garden->gardenMaxHalfWidth);
  const bool close = !(halfWidth < size - kWhiteLineTolerance) && !(halfWidth > size + kWhiteLineTolerance);
  const bool other = gardenMainGetGarden() != garden;
  surface->whiteLineDistanceFromCentre = (halfWidth / size) * 0.5f;
  const float factor = (close || other) ? 2.0f : 1.0f;
  surface->whiteLineThickness = factor * kWhiteLineThickness;
  if (gardenMainGetGarden() != garden) {
    return;
  }
  const app::appScene_s* const scene = garden->scene;
  if (gl::glStringCompare(scene->sceneName, "aid_script_pinata_game_newfrontend_garden") == 0) {
    return;
  }
  if (scene->game->iMap != nullptr) {
    diggablesurface::diggablesurfaceClearGrassOnGardenEdge(surface);
  }
}
DETIP_NATIVE(sub_824E5CC8, terrain_meUpdateWhiteLine);

// meCreateStones(garden, scene): unless held back, the perimeter's stones laid along its four edges from the corners
// half the garden's width plus 8 out (top along x, right back along z, bottom back along x, left along z), the spacing
// apart, each standing on the ground; the old count then takes the new.
void meCreateStones(gardenMain_s* garden, app::appScene_s* scene) {
  struct Side {
    ds::dsLinkedListNode_s* list;
    int32_t axis;  // 0 x, 2 z
    bool forward;
    float x;
    float z;
  };
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  if (gDisableStoneGeneration != 0 || !(perimeter.numEdgeStones > 0)) {
    return;
  }
  const float half = static_cast<float>(garden->gardenHalfWidth);
  const float edge = half + kSpacingExtra;
  ml::mlVec pos{-edge, 0.0f, edge};
  const Side sides[4] = {{&perimeter.topSentinel, 0, true, -edge, edge}, {&perimeter.rightSentinel, 2, false, edge, edge}, {&perimeter.bottomSentinel, 0, false, edge, -edge}, {&perimeter.leftSentinel, 2, true, -edge, -edge}};
  bool first = true;
  for (const Side& side : sides) {
    if (!first) {
      pos = {side.x, 0.0f, side.z};
    }
    first = false;
    for (int32_t stone = 0; stone < perimeter.numEdgeStones; ++stone) {
      meAddStone(scene, side.list, &pos, nullptr, 1);
      float& along = side.axis == 0 ? pos.x : pos.z;
      const float at = along;
      const float spacing = perimeter.stoneSpacing;
      along = side.forward ? spacing + at : at - spacing;
    }
  }
  perimeter.prevNumEdgeStones = perimeter.numEdgeStones;
}
DETIP_NATIVE(sub_824E4830, meCreateStones);

// meAddStone(scene, list, pos, target, snapToGround): a stone (tag 733, a random scale from 0.5 to 1 and turn about y)
// made at pos, set on the garden scene's ground when asked, thrown towards target when one is given, synced, and added
// to the end of the stone list.
void meAddStone(app::appScene_s* scene, gardenPerimeterList_s* list, ml::mlVec* pos, const ml::mlVec* target, int32_t snapToGround) {
  ml::mlRot_s rot;
  const float scaleUnit = ml::RandomUnit();
  rot.p = 0.0f;
  const float scale = scaleUnit * 0.5f + 0.5f;
  const float turnUnit = ml::RandomUnit();
  rot.r = 0.0f;
  rot.y = turnUnit * ml::kTwoPi;
  gardenPerimeterStone_s* const stone = static_cast<gardenPerimeterStone_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gardenPerimeterStone_s))));
  if (snapToGround != 0) {
    const diggablesurface::diggablesurfaceInst_s* const surface = SceneSurface(GardenOfScene(scene)->scene);
    if (surface != nullptr) {
      pos->y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos) + kGroundLift;
    }
  }
  char name[stats::kAidTextSize];
  uint8_t aid[8];
  asset::assetDbPackageManagerLoadUnit_s unit;
  stats::statsCommonGetStatsAidFromTag(kStoneTag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerInitLoadUnit(&unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, &unit, 1u, 0);
  stone->avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, pos, &rot, kStoneTag, 0u, kStoneSpawnFlags, scale, 0.5f);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  if (target != nullptr) {
    avatar::avatarInst_s* const avatar = stone->avatar;
    entity::entityAvatarPinataPropInst_s* const prop = entity::PropOf(avatar);
    ml::mlVec* const thrown = &prop->perimeterStone.dir;
    *thrown = *target - *pos;
    prop->perimeterStone.initialWp = *pos;
    prop->wantedMode = kStoneThrown;
  }
  avatar::avatarInst_s* const avatar = stone->avatar;
  obj::objNetSyncInst_s& netsync = avatar->objectInstance._netsync;
  netsync.properties |= kNetSyncProperty;
  netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&avatar->objectInstance);
  ds::dsLinkedListNode_s* tail = list;
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  tail->nextPtr = &stone->node;
  stone->node.prevPtr = tail;
  stone->node.nextPtr = nullptr;
}
DETIP_NATIVE(sub_824E4CA8, meAddStone);

// meFindUnOccupiedPos(pos, scene, avatar): pos left alone when the avatar's radius is clear on its scene's A* graph
// there; else moved to a free spot round it (0 to 75 out, in the garden scene's perimeter region), of the avatar's
// radius and with room for its radius plus its hit sphere's offset through its matrix. The radius is the body's
// radius times the body's actor's scale; the original reaches the actor (the avatar itself) through its body's back
// pointer. Returns whether a spot was clear or found.
int32_t meFindUnOccupiedPos(ml::mlVec* pos, app::appScene_s* scene, avatar::avatarInst_s* avatar) {
  const pinataactor::pinataactorBodyInst_s* const body = pinataactor::PinataBodyOf(actor::ActorOf(avatar)->body);
  const app::appScene_s* const gardenScene = GardenOfScene(scene)->scene;
  const float radius = pinataactor::BodySize(&body->actorBody);
  const float reach = pinataactor::StandSpace(&body->actorBody);
  const scene::sceneRegion_s* const region = FindRegion(gardenScene, kRegionPerimeter);
  const astar::aStarSurfaceTable_s* const surfaces = AvatarSurfaceTable(avatar);
  const int32_t isClear = scene::sceneAStarIsPositionRadiusAllClear(&avatar->scene->aStar, pos, radius, surfaces);
  if (isClear != 0) {
    return isClear;
  }
  return scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(&scene->aStar, nullptr, pos, 0.0f, kSearchRadius, radius, region, nullptr, pos, kSearchFlags, 0u, reach, surfaces, 1, 0);
}
DETIP_NATIVE(sub_824E5860, meFindUnOccupiedPos);

// meGetNewNonResidentPos(avatar, pos, edge, halfWidth): an avatar outside the perimeter moved away from the garden: by
// the edge or corner it is at (meGetRepositioningEdgeOrCorner), 20000 beyond the half width on that side, to the
// nearest free spot there, and warped to it.
void meGetNewNonResidentPos(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t edge, int32_t halfWidth) {
  const auto outside = [halfWidth](bool positive) {
    const int32_t side = positive ? halfWidth : static_cast<int32_t>(0u - static_cast<uint32_t>(halfWidth));
    return positive ? static_cast<float>(side) + kOutsideGap : static_cast<float>(side) - kOutsideGap;
  };
  ml::mlVec out;
  switch (edge) {
    case 0:
      out = {pos->x, pos->y, outside(true)};
      break;
    case 1:
      out = {pos->x, pos->y, outside(false)};
      break;
    case 2:
      out = {outside(false), pos->y, pos->z};
      break;
    case 3:
      out = {outside(true), pos->y, pos->z};
      break;
    case 4:
      out.y = pos->y;
      out.z = outside(true);
      out.x = outside(false);
      break;
    case 5: {
      const float far = outside(true);
      out = {far, pos->y, far};
      break;
    }
    case 6: {
      const float far = outside(false);
      out = {far, pos->y, far};
      break;
    }
    case 7:
      out.y = pos->y;
      out.x = outside(true);
      out.z = outside(false);
      break;
    default:
      out = *pos;
      break;
  }
  meFindUnOccupiedPos(&out, avatar->scene, avatar);
  ::detip::native::support::supportPinataActorPosWarp(avatar, &out);
}
DETIP_NATIVE(sub_824E5048, meGetNewNonResidentPos);

// meUpdateEdge(scene, list, corner, spacing, previousSpacing, previous, axis, added): the first `previous` stones of an
// edge thrown to their new places from the corner, a spacing apart along x (axis 0) or z (axis 1); when stones are
// added, the last of them also marks where those go (previousSpacing shared out over them, under the ground), and they
// are made at the corner and thrown there; stones taken away are taken out of the scene and freed.
//
// Retail quirk: a stone taken away with no avatar has the original read its fields through guest address 0; natively
// the stone is only freed.
void meUpdateEdge(app::appScene_s* scene, gardenPerimeterList_s* list, ml::mlVec* corner, float spacing, float previousSpacing, int32_t previous, uint32_t axis, int32_t added) {
  ml::mlVec* targets = nullptr;
  if (added > 0) {
    targets = static_cast<ml::mlVec*>(gl::glMemAllocCleared(static_cast<uint32_t>(added) * static_cast<uint32_t>(sizeof(ml::mlVec))));
    for (int32_t index = 0; index < added; ++index) {
      targets[index] = *corner;
    }
  }
  gardenPerimeterStone_s* stone = StoneOf(list->nextPtr);
  if (previous > 0) {
    for (int32_t index = 0; index < previous && stone != nullptr; ++index) {
      ml::mlVec pos;
      avatar::avatarPosGet(stone->avatar, &pos);
      avatar::avatarInst_s* const avatar = stone->avatar;
      const ml::mlVec centre = *corner;
      entity::entityAvatarPinataPropInst_s* const prop = entity::PropOf(avatar);
      ml::mlVec* const thrown = &prop->perimeterStone.dir;
      *thrown = centre - pos;
      prop->perimeterStone.initialWp = pos;
      if (targets != nullptr && index == previous - 1) {
        const float share = 1.0f / (static_cast<float>(added) + 1.0f);
        for (int32_t step = 1; step <= added; ++step) {
          const float offset = static_cast<float>(step) * share * previousSpacing;
          ml::mlVec& target = targets[step - 1];
          if (axis == 0) {
            target.x = pos.x + offset;
            target.z = pos.z;
          } else if (axis == 1) {
            target.x = pos.x;
            target.z = pos.z + offset;
          } else {
            continue;
          }
          target.y = kThrowTargetY;
        }
      }
      if (axis == 0) {
        corner->x = centre.x + spacing;
      } else if (axis == 1) {
        corner->z = centre.z + spacing;
      }
      stone = StoneOf(stone->node.nextPtr);
    }
  }
  if (added < 0) {
    const int32_t removed = -added;
    for (int32_t index = 0; index < removed && stone != nullptr; ++index) {
      gardenPerimeterStone_s* const next = StoneOf(stone->node.nextPtr);
      Unlink(stone);
      if (stone->avatar != nullptr) {
        RemoveFromScene(stone->avatar);
      }
      stone->avatar = nullptr;
      gl::glMemFree(stone);
      stone = next;
    }
  } else if (added > 0) {
    for (int32_t index = 0; index < added; ++index) {
      meAddStone(scene, list, &targets[index], corner, 0);
      if (axis == 0) {
        corner->x += spacing;
      } else if (axis == 1) {
        corner->z += spacing;
      }
    }
  }
  if (targets != nullptr) {
    gl::glMemFree(targets);
  }
}
DETIP_NATIVE(sub_824E59E8, meUpdateEdge);

// gardenPerimeterConstruct(garden, serialising): the perimeter of a garden with a width (at least the width the active
// player's profile saved) in a scene with an A* graph: its width thresholds from the four widthLevel assets; unless
// serialising, outside a sub garden its stone counts from the perimeterStones asset, its lists cleared, its size set
// for the width and its stones made, and the white line updated. Then (unless serialising and skipped) the weather
// values are cleared and the mode settled.
//
// The widthLevel words and the perimeterStones counts are read straight out of the assets' data, as stage 1 does; a
// native loader has to hand them over as the original's records (a word each, three words).
void gardenPerimeterConstruct(gardenMain_s* garden, uint32_t serialising) {
  gardenPerimeterWorkspace_s& perimeter = garden->perimeter;
  app::appScene_s* const scene = garden->scene;
  float width = static_cast<float>(garden->gardenWidth);
  const player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  bool build = true;
  if (player != nullptr) {
    const float saved = static_cast<float>(*player::profileInstGetGardenWidth(player::playerInstGetProfile(player)));
    if (!(width > 0.0f)) {
      build = false;
    } else if (saved > width) {
      width = saved;
    }
  }
  if (build && (!(width > 0.0f) || scene->aStar.data == nullptr)) {
    build = false;
  }
  if (!build) {
    if (serialising != 0) {
      return;
    }
  } else {
    perimeter.widthThresholds = static_cast<int32_t*>(gl::glMemAlloc(kWidthLevels * static_cast<uint32_t>(sizeof(int32_t))));
    for (uint32_t level = 0; level < kWidthLevels; ++level) {
      uint8_t aid[8];
      game::gameAssetRefGetAid(kWidthLevelNames[level], aid);
      const auto* const data = static_cast<const gardenWidthLevel_s*>(asset::assetManOpen_821D1CD0(aid));
      perimeter.widthThresholds[level] = data->width;
      asset::assetManCloseData(data);
    }
    if (serialising != 0) {
      return;
    }
    if (::detip::native::support::supportSceneIsThisASubGardenScene(scene) == 0) {
      uint8_t countsAid[8];
      game::gameAssetRefGetAid("perimeterStones", countsAid);
      const auto* const data = static_cast<const gardenPerimeterNumStones_s*>(asset::assetManOpen_821D1CD0(countsAid));
      perimeter.numStones = *data;
      asset::assetManCloseData(data);
      perimeter.topSentinel = {};
      const int32_t length = ml::fpu::ConvertToInt32TowardZero(width);
      perimeter.rightSentinel = {};
      perimeter.bottomSentinel = {};
      perimeter.leftSentinel = {};
      gardenPerimeterSetParameters(garden, length);
      meCreateStones(garden, scene);
    }
    terrain_meUpdateWhiteLine(garden);
  }
  perimeter.prevCloudCover = 0.0f;
  perimeter.mode = kPerimeterModeSettled;
  perimeter.prevPrecipitationLevel = 0.0f;
  perimeter.wantedMode = kPerimeterModeSettled;
}
DETIP_NATIVE(sub_824E3EA8, gardenPerimeterConstruct);

// gardenPerimeter_meSetMode(garden, perimeter, mode): a new mode entered. Settled: the actors and props moved clear of
// the perimeter, the white line updated, and the host sends the weather back to the values the perimeter kept. Resize:
// the stones thrown to their new places, and the host keeps the weather's cloud cover and rain and takes both to full.
// Raise: every stone raised, the time 4 a stone. Drop: the top edge's stones disappear where they stand, the others'
// are dropped, and all of them are freed, the time 4 a stone.
//
// Retail quirk: raise and drop count the top edge's stones and walk that many of every edge without testing for the
// end; natively a shorter edge stops at its end.
void gardenPerimeter_meSetMode(gardenMain_s* garden, gardenPerimeterWorkspace_s* perimeter, int32_t mode) {
  app::appScene_s* const scene = garden->scene;
  if (mode == perimeter->mode) {
    return;
  }
  perimeter->mode = mode;
  if (mode == kPerimeterModeSettled) {
    meRepositionActorsAndProps(garden, scene);
    terrain_meUpdateWhiteLine(garden);
    if (live::liveSessionInstIsClient(0u) != 0) {
      return;
    }
    RestoreWeather(scene, perimeter);
    return;
  }
  if (mode == kPerimeterModeResize) {
    meUpdateStones(garden, scene);
    if (live::liveSessionInstIsClient(0u) != 0) {
      return;
    }
    weather::weatherObject_s& weather = scene->weather;
    perimeter->prevCloudCover = weather.cloudCover.value;
    BlendWeather(&weather.cloudCover, 1.0f, kCloudFullTime);
    perimeter->prevPrecipitationLevel = weather.precipitationLevel.value;
    BlendWeather(&weather.precipitationLevel, 1.0f, kRainFullTime);
    entity::scenecontrol::entitySceneControlPinataWeatherController_meSendLightLevels(1.0f, 1.0f, 1u);
    return;
  }
  ds::dsLinkedListNode_s* const lists[4] = {&perimeter->topSentinel, &perimeter->bottomSentinel, &perimeter->leftSentinel, &perimeter->rightSentinel};
  if (mode == kPerimeterModeRaise) {
    const int32_t count = StoneCount(&perimeter->topSentinel);
    perimeter->numStonesWorking = static_cast<int32_t>(static_cast<uint32_t>(count) << 2);
    for (ds::dsLinkedListNode_s* const list : lists) {
      ds::dsLinkedListNode_s* node = list->nextPtr;
      for (int32_t index = 0; index < count && node != nullptr; ++index) {
        avatar::avatarInst_s* const avatar = StoneOf(node)->avatar;
        entity::entityAvatarPinataPropSetMode(avatar, kPropModeThrown);
        entity::PropOf(avatar)->wantedMode = kStoneRaised;
        node = node->nextPtr;
      }
    }
    return;
  }
  if (mode == kPerimeterModeDrop) {
    const int32_t count = StoneCount(&perimeter->topSentinel);
    perimeter->numEdgeStones = 0;
    perimeter->numStonesWorking = static_cast<int32_t>(static_cast<uint32_t>(count) << 2);
    ds::dsLinkedListNode_s* node = lists[0]->nextPtr;
    for (int32_t index = 0; index < count && node != nullptr; ++index) {
      gardenPerimeterStone_s* const current = StoneOf(node);
      node = node->nextPtr;
      entity::entityAvatarPinataPropSetActionDisappearing(current->avatar);
      UnlinkAndFree(current);
    }
    for (uint32_t list = 1; list < 4; ++list) {
      node = lists[list]->nextPtr;
      for (int32_t index = 0; index < count && node != nullptr; ++index) {
        gardenPerimeterStone_s* const current = StoneOf(node);
        node = node->nextPtr;
        avatar::avatarInst_s* const avatar = current->avatar;
        ml::mlVec pos;
        avatar::avatarPosGet(avatar, &pos);
        entity::PropOf(avatar)->perimeterStone.initialWp = pos;
        entity::entityAvatarPinataPropSetMode(avatar, kPropModeThrown);
        entity::PropOf(avatar)->wantedMode = kStoneDropped;
        UnlinkAndFree(current);
      }
    }
  }
}
DETIP_NATIVE(sub_824E42D0, gardenPerimeter_meSetMode);

// meRepositionActorsAndProps(garden, scene): after the perimeter moved, the scene's actors put right: one inside the
// garden region with no tag that has not settled (a resident or class 2 not yet arrived) is moved out past the edge
// it is at; one in the perimeter region that has settled is scaled in from the old width to the new when the garden
// shrank. Then every prop (class 27) outside the garden region is taken out of the scene, but for the ones that stay.
void meRepositionActorsAndProps(gardenMain_s* garden, app::appScene_s* scene) {
  const scene::sceneRegionWorkspace_s* const regions = &garden->scene->region;
  ds::dsLinkedListNode_s* const actors = scene->obj.actorListSentinel.nextPtr;
  const int32_t oldWidth = garden->prevGardenWidth;
  const int32_t oldHalfWidth = garden->prevGardenHalfWidth;
  const int32_t halfWidth = garden->gardenHalfWidth;
  ml::mlVec pos;
  ml::mlVec moved;
  if (actors != nullptr) {
    const int32_t width = garden->gardenWidth;
    for (ds::dsLinkedListNode_s* node = actors; node != nullptr; node = node->nextPtr) {
      avatar::avatarInst_s* const avatar = avatar::avatarInstFromSceneListNode(node);
      avatar::avatarPosGet(avatar, &pos);
      const uint32_t tagClass = avatar->_pinata.tagClass;
      const bool unsettled = tagClass == kTagClassResident || tagClass == kTagClass2;
      if (gardenRegionContainsPosition(regions, &pos, kRegionGarden) != 0) {
        if (avatar->_pinata.tag != 0 || !unsettled) {
          continue;
        }
        const uint8_t* const resident = avatar::avatarInstGetResidentFlag(avatar);
        if (resident == nullptr || *resident != 0) {
          continue;
        }
        const int32_t edge = meGetRepositioningEdgeOrCorner(avatar, &pos, oldWidth, oldHalfWidth);
        meGetNewNonResidentPos(avatar, &pos, static_cast<uint32_t>(edge), halfWidth);
        continue;
      }
      if (gardenRegionContainsPosition(regions, &pos, kRegionPerimeter) == 0) {
        continue;
      }
      if (unsettled) {
        const uint8_t* const resident = avatar::avatarInstGetResidentFlag(avatar);
        if (resident != nullptr && *resident == 0) {
          continue;
        }
      }
      if (!(oldWidth > width)) {
        continue;
      }
      const float oldHalf = static_cast<float>(oldHalfWidth);
      const float scale = 1.0f / static_cast<float>(oldWidth);
      const float newWidth = static_cast<float>(width);
      const float newHalf = static_cast<float>(halfWidth);
      moved.x = (oldHalf + pos.x) * scale * newWidth - newHalf;
      moved.y = pos.y;
      moved.z = (oldHalf + pos.z) * scale * newWidth - newHalf;
      ::detip::native::support::supportPinataActorPosWarp(avatar, &moved);
    }
  }
  ds::dsLinkedListNode_s* node = CountedNode(scene->obj.avatarListSentinel.nextPtr);
  while (node != nullptr) {
    ds::dsLinkedListNode_s* const next = CountedNode(node->nextPtr);
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->_pinata.tagClass == kTagClassProp && !PropStays(avatar->_pinata.tag)) {
      avatar::avatarPosGet(avatar, &moved);
      if (gardenRegionContainsPosition(regions, &moved, kRegionGarden) == 0) {
        RemoveFromScene(avatar);
      }
    }
    node = next;
  }
}
DETIP_NATIVE(sub_824E52D8, meRepositionActorsAndProps);

namespace {

// One stone a read stream finds next: a cleared stone made, begun and serialised, then ended. The stone, or null when
// the stream has none.
gardenPerimeterStone_s* ReadStone(serialiseStream_s* stream, const char* name) {
  serialise::serialiseTreeNode_s* const found = serialise::serialiseStreamReadFindStructureNodeX(stream, kTypeStone, name, 1u);
  if (found == nullptr) {
    return nullptr;
  }
  gardenPerimeterStone_s* const stone = static_cast<gardenPerimeterStone_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(gardenPerimeterStone_s))));
  serialise::serialiseStreamReadBeginStructureX2(stream, found, stone, name, kTypeStone);
  gardenPerimeterStone_Serialise(stream, stone);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return stone;
}

// One stone written as a structure of its list.
void WriteStone(serialiseStream_s* stream, gardenPerimeterStone_s* stone, const char* name) {
  serialise::serialiseStreamWriteBeginStructureX(stream, stone, name, kTypeStone, 1u);
  gardenPerimeterStone_Serialise(stream, stone);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// A list of stones behind its sentinel (the guest's dsLinkedList serialise macro): the sentinel as a structure, then the
// stones as a loop of structures. A write stream walks the list from the sentinel; a read stream takes stones while
// the stream's next node is one.
//
// Retail quirk: the stones read are not linked in here (their registered list nodes restore the links), and a stream
// that is not a read one while the read branch runs writes the last stone read again; both kept.
void SerialiseStoneList(serialiseStream_s* stream, ds::dsLinkedListNode_s* sentinel, const char* sentinelName, const char* name) {
  serialise::RWStructure(stream, sentinel, sentinelName, kTypeLinkedListNode, 1u, ds::dsLinkedListNode_Serialise);
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamWrite || type == serialise::kStreamWriteStub) {
    ds::dsLinkedListNode_s* node = sentinel->nextPtr;
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; node != nullptr; node = node->nextPtr) {
      if (serialise::serialiseStreamRW_IsReadStream(stream) != 0) {
        ReadStone(stream, name);
      } else {
        WriteStone(stream, StoneOf(node), name);
      }
    }
  } else {
    gardenPerimeterStone_s* stone = nullptr;
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while (serialise::serialiseStreamReadGetNodeType(stream) == kTypeStone) {
      if (serialise::serialiseStreamRW_IsReadStream(stream) != 0) {
        gardenPerimeterStone_s* const read = ReadStone(stream, name);
        if (read != nullptr) {
          stone = read;
        }
      } else if (stone != nullptr) {
        WriteStone(stream, stone, name);
      }
    }
  }
  stream->isSerialisingLoop = 0;
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// gardenPerimeterWorkspace_Serialise(stream, perimeter): the four edges' stone lists (top, bottom, left, right) each
// behind its sentinel, the stone counts and spacings, the mode and wanted mode (whose results are not kept), the
// stones still moving, the weather values kept, and the stone counts of the three sizes. Returns 1.
int32_t gardenPerimeterWorkspace_Serialise(serialiseStream_s* stream, gardenPerimeterWorkspace_s* perimeter) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenPerimeterWorkspace_s)));
  SerialiseStoneList(stream, &perimeter->topSentinel, "topEdgeSentinel_sentinel", "topEdgeSentinel");
  SerialiseStoneList(stream, &perimeter->bottomSentinel, "bottomEdgeSentinel_sentinel", "bottomEdgeSentinel");
  SerialiseStoneList(stream, &perimeter->leftSentinel, "leftEdgeSentinel_sentinel", "leftEdgeSentinel");
  SerialiseStoneList(stream, &perimeter->rightSentinel, "rightEdgeSentinel_sentinel", "rightEdgeSentinel");
  serialise::RWInt(stream, &perimeter->numEdgeStones, "numEdgeStones");
  serialise::RWInt(stream, &perimeter->prevNumEdgeStones, "prevNumEdgeStones");
  serialise::RWFloat(stream, &perimeter->prevStoneSpacing, "prevStoneSpacing");
  serialise::RWFloat(stream, &perimeter->stoneSpacing, "stoneSpacing");
  serialise::RWIntLeaveSuccess(stream, &perimeter->mode, "mode");
  serialise::RWIntLeaveSuccess(stream, &perimeter->wantedMode, "wantedMode");
  serialise::RWInt(stream, &perimeter->numStonesWorking, "numStonesWorking");
  serialise::RWFloat(stream, &perimeter->prevCloudCover, "prevCloudCover");
  serialise::RWFloat(stream, &perimeter->prevPrecipitationLevel, "prevPrecipitationLevel");
  serialise::RWStructure(stream, &perimeter->numStones, "numStones", kTypeNumStones, 1u, gardenPerimeterNumStones_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824E61B8, gardenPerimeterWorkspace_Serialise);

}  // namespace detip::native::garden
