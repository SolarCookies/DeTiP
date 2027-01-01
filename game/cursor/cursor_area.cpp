// cursor_area, native: the area a cursor marks out on the ground (cursorArea_s, up to 50 vertices, each with the spade
// avatar that marks it): pushing and popping vertices, clearing it, the point in area test, the vertices' spades and the
// beams between them, its bounds and size, and the area rasterized into the garden's cells with an action applied to
// each (the rasterizer itself is in cursor_area_raster.cpp). The retail link order also puts the challenge
// requirements' serialiser here (stage 1 game/cursor/cursor_area.cpp).

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_area.h"
#include "game/cursor/cursor_cookiecutter_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"

namespace detip::native::challenge {

namespace {

// The requirements' asset id member: its name and node type (assetId_s), and the bytes a failed read clears.
constexpr const char* kNameReqsAid = "sourceAid";  // 0x8212B3D0
constexpr uint32_t kNodeAssetId = 1002;
constexpr uint32_t kAssetIdBytes = 8;

}  // namespace

// meReqsInst_Serialise(stream, reqs) (name proposed): the requirements' asset id; a read stream initialises them from
// it again (and sets the word at +1900 to -1). Returns 1.
int32_t meReqsInst_Serialise(serialise::serialiseStream_s* stream, challengeRequirementInst_s* reqs) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, challengeRequirementInstSize());
  uint8_t* const aid = challengeRequirementInstGetAid(reqs);
  bool written = false;
  if (serialiseStreamRW_BeginStructureX(stream, aid, kNameReqsAid, kNodeAssetId, 1) != 0) {
    audio::assetId_Serialise(stream, aid);
    written = serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!written) {
    serialiseStreamRW_Failed(stream, aid, kAssetIdBytes);
  }
  const int32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    meInitReqsInst(reqs, challengeRequirementInstGetAid(reqs));
    *challengeRequirementInstGetWord1900(reqs) = 0xFFFFFFFFu;
  }
  return 1;
}
DETIP_NATIVE(sub_822BFA00, meReqsInst_Serialise);

}  // namespace detip::native::challenge

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// What a vertex is raised by over the point it is put at.
constexpr float kVertexRaise = 3.0f;  // 0x8212B3DC

// The spade a vertex shows as: its tag, the tag class the garden budget is asked about and its mode.
constexpr int32_t kSpadeTag = 1108;
constexpr int32_t kSpadeTagClass = 32;
constexpr uint32_t kSpadeSpawnB = 8;

// An avatar taken out of its scene with its children, unless it already waits to be deleted.
void RemoveAvatar(avatarInst_s* avatar) {
  if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
}

// The rotation a vertex's yaw stands for (no pitch or roll).
ml::mlRot_s YawRot(float yaw) {
  return {0.0f, yaw, 0.0f};
}

}  // namespace

// cursorAreaClear(area): every vertex's spade removed and the vertices cleared.
void cursorAreaClear(cursorArea_s* area) {
  for (uint32_t index = 0; index < area->count; ++index) {
    cursorAreaVertex_s& vertex = area->vertices[index];
    avatarInst_s* spade = vertex.spade;
    if (spade != nullptr) {
      RemoveAvatar(spade);
      vertex.spade = nullptr;
    }
    vertex = cursorAreaVertex_s{};
  }
  area->count = 0;
}
DETIP_NATIVE(sub_822BFAF0, cursorAreaClear);

// cursorAreaPushVertex(area, pos, yaw): a vertex added at pos (when there is room); with spades on, it only counts when
// its spade could be made. Returns 1 when there was room.
uint32_t cursorAreaPushVertex(cursorArea_s* area, const ml::mlVec* pos, float yaw) {
  const uint32_t count = area->count;
  if (count >= kCursorAreaMaxVertices) {
    return 0;
  }
  cursorAreaVertex_s* vertex = &area->vertices[count];
  cursorAreaSetVertex(vertex, pos, yaw);
  if (area->showsSpades == 0 || cursorAreaCreateVertexSpade(area, vertex) != 0) {
    ++area->count;
  }
  return 1;
}
DETIP_NATIVE(sub_822BFB78, cursorAreaPushVertex);

// cursorAreaPopVertex(area): the last vertex's spade removed and the vertex cleared. Returns 0 when there was none.
uint32_t cursorAreaPopVertex(cursorArea_s* area) {
  const uint32_t count = area->count;
  if (count == 0) {
    return 0;
  }
  cursorAreaVertex_s* vertex = &area->vertices[count - 1];
  cursorAreaRemoveVertexSpade(vertex);
  *vertex = cursorAreaVertex_s{};
  --area->count;
  return 1;
}
DETIP_NATIVE(sub_822BFC08, cursorAreaPopVertex);

// cursorAreaAvatarRemoved(area, avatar) (name proposed): an avatar that left forgotten: as a vertex's spade (with
// spades on) and as the targeted avatar.
void cursorAreaAvatarRemoved(cursorArea_s* area, avatarInst_s* avatar) {
  if (area->showsSpades != 0) {
    for (uint32_t index = 0; index < area->count; ++index) {
      if (avatar == area->vertices[index].spade.get()) {
        area->vertices[index].spade = nullptr;
        break;
      }
    }
  }
  if (avatar == area->target.get()) {
    area->target = nullptr;
  }
}
DETIP_NATIVE(sub_822BFFE8, cursorAreaAvatarRemoved);

// cursorAreaIsPointInside(area, point) (name proposed): whether the point is a vertex, lies on an edge, or is inside the
// area (an odd number of edges cross the line through it along z, on its lower x side).
int32_t cursorAreaIsPointInside(const cursorArea_s* area, const ml::mlVec* point) {
  const uint32_t count = area->count;
  uint32_t inside = 0;
  if (count == 0) {
    return 0;
  }
  uint32_t previous = count - 1;
  for (uint32_t index = 0; index < count; ++index) {
    const ml::mlVec& vertex = area->vertices[index].pos;
    const float xi = vertex.x;
    const float zj = area->vertices[previous].pos.z;
    if (xi == point->x && vertex.y == point->y && vertex.z == point->z) {
      return 1;
    }
    const bool spans = (!(vertex.z > point->z) && !(zj < point->z)) || (!(zj > point->z) && !(vertex.z < point->z));
    if (spans && !(vertex.z == zj)) {
      const float rise = point->z - vertex.z;
      const float run = zj - vertex.z;
      const float dx = area->vertices[previous].pos.x - xi;
      const float x = xi + rise / run * dx;
      if (x < point->x) {
        inside = (inside & 0xFFu) == 0 ? 1u : 0u;
      } else if (xi + rise / run * dx == point->x) {
        return 1;
      }
    }
    previous = index;
  }
  return static_cast<int32_t>(inside & 0xFFu);
}
DETIP_NATIVE(sub_822C0440, cursorAreaIsPointInside);

// cursorAreaCompareX(a, b) (name proposed): float a less float b, toward zero: the order the bounds and the rasterizer
// sort their x and z by.
int32_t cursorAreaCompareX(const void* a, const void* b) {
  const float difference = *static_cast<const float*>(a) - *static_cast<const float*>(b);
  return fpu::ConvertToInt32TowardZero(static_cast<double>(difference));
}
DETIP_NATIVE(sub_822C0538, cursorAreaCompareX);

// cursorAreaSetVertex(vertex, pos, yaw) (name proposed): the vertex at pos raised by 3 with the yaw, and its spade moved
// and turned there.
void cursorAreaSetVertex(cursorAreaVertex_s* vertex, const ml::mlVec* pos, float yaw) {
  avatarInst_s* spade = vertex->spade;
  vertex->pos = {pos->x, pos->y + kVertexRaise, pos->z};
  vertex->yaw = yaw;
  if (spade == nullptr) {
    return;
  }
  avatar::avatarPosSet(spade, &vertex->pos);
  const ml::mlRot_s rot = YawRot(vertex->yaw);
  avatar::avatarRotSetPYR(vertex->spade, &rot);
}
DETIP_NATIVE(sub_822C0558, cursorAreaSetVertex);

// cursorAreaCreateVertexSpade(area, vertex) (name proposed): a spade made at the vertex for the cursor's player (when the
// garden budget has room for one), with the player's spade levels, standing erect. Returns 1 when it was made.
uint32_t cursorAreaCreateVertexSpade(cursorArea_s* area, cursorAreaVertex_s* vertex) {
  player::playerInst_s* user = player::playerInstGetFromKey(static_cast<uint8_t>(area->cursor->playerKey));
  if (user == nullptr) {
    return 0;
  }
  player::profileInst_s* profile = user->profile;
  if (profile == nullptr || garden::gardenBudgetGetIsTagAvailable(kSpadeTag, kSpadeTagClass) == 0) {
    return 0;
  }
  const ml::mlRot_s rot = YawRot(vertex->yaw);
  app::appScene_s* scene = area->cursor->base.scene;
  avatarInst_s* spade = spawn::spawn_supportPinataCreateGeneralEx(scene, &vertex->pos, &rot, kSpadeTag, 0u, kSpadeSpawnB, 1.0f, 0.0f);
  vertex->spade = spade;
  uint32_t levels[3] = {};
  player::playerProfileGetSpadeLevels(profile, user, &levels[0], &levels[1], &levels[2], static_cast<uint32_t>(area->cursor->couch));
  // The original writes the levels and the mode through a spade that could not be made as well; natively that is left
  // out.
  if (spade != nullptr) {
    entity::entityAvatarPinataSpadeInst_s* part = entity::SpadeOf(spade);
    part->partIndices[0] = static_cast<int32_t>(levels[0]);
    part->partIndices[1] = static_cast<int32_t>(levels[1]);
    part->partIndices[2] = static_cast<int32_t>(levels[2]);
    entity::entityAvatarPinataSpade_meSetMode(spade, entity::kSpadeModeErect);
  }
  return 1;
}
DETIP_NATIVE(sub_822C05E0, cursorAreaCreateVertexSpade);

// cursorAreaRemoveVertexSpade(vertex) (name proposed): the vertex's spade taken out of the scene and forgotten.
void cursorAreaRemoveVertexSpade(cursorAreaVertex_s* vertex) {
  avatarInst_s* spade = vertex->spade;
  if (spade == nullptr) {
    return;
  }
  RemoveAvatar(spade);
  vertex->spade = nullptr;
}
DETIP_NATIVE(sub_822C06D0, cursorAreaRemoveVertexSpade);

namespace {

// The bounds sort the x and z of up to this many vertices (the original's two arrays in its frame).
constexpr uint32_t kBoundsMaxVertices = 52;

}  // namespace

// cursorAreaGetBounds(vertices, count, pos, rot, bounds) (name proposed): the bounds of the vertices: their x and z each
// sorted, the corners of the smallest and largest moved by pos and rot when either is given, and each pair put in
// order.
void cursorAreaGetBounds(const cursorAreaVertex_s* vertices, int32_t count, const ml::mlVec* pos, const ml::mlRot_s* rot, cursorAreaBounds_s* bounds) {
  float xs[kBoundsMaxVertices];
  float zs[kBoundsMaxVertices];
  for (uint32_t index = 0; index < static_cast<uint32_t>(count); ++index) {
    xs[index] = vertices[index].pos.x;
    zs[index] = vertices[index].pos.z;
  }
  crt::qsort(xs, static_cast<uint32_t>(count), sizeof(float), cursorAreaCompareX);
  crt::qsort(zs, static_cast<uint32_t>(count), sizeof(float), cursorAreaCompareX);
  const uint32_t last = static_cast<uint32_t>(count) - 1;
  ml::mlVec high{xs[last], 0.0f, zs[last]};
  ml::mlVec low{xs[0], 0.0f, zs[0]};
  if (pos != nullptr || rot != nullptr) {
    ml::mlVecMovePosAndRotRelativeToPoint(&low, nullptr, &low, nullptr, pos, rot);
    ml::mlVecMovePosAndRotRelativeToPoint(&high, nullptr, &high, nullptr, pos, rot);
  }
  // A NaN keeps the order as it is (the compares are unordered false).
  bounds->minX = std::min(low.x, high.x);
  bounds->maxX = std::max(high.x, low.x);
  bounds->minZ = std::min(low.z, high.z);
  bounds->maxZ = std::max(high.z, low.z);
}
DETIP_NATIVE(sub_822C0738, cursorAreaGetBounds);

// cursorAreaGetSize(area, extra, measured) (name proposed): the ground the area covers, measured over its vertices with
// the point `extra` added as one more vertex when it is given (then two vertices are enough, else four). *measured is
// set once it was measured; 0 for too few vertices.
float cursorAreaGetSize(cursorArea_s* area, const ml::mlVec* extra, uint32_t* measured) {
  *measured = 0;
  float size = 0.0f;
  ds::dsList2_s edges;
  ds::dsList2_s active;
  ds::dsList2ConstructX(&edges, sizeof(cursorAreaEdge_s), kCursorAreaEdgeListStep, 0);
  ds::dsList2ConstructX(&active, sizeof(cursorAreaActiveEdge_s), kCursorAreaActiveListStep, 0);
  const uint32_t count = area->count;
  if (count > 1) {
    if (extra != nullptr) {
      // The vertices' positions copied with the extra point after them.
      cursorAreaVertex_s vertices[kCursorAreaMaxVertices + 1];
      for (uint32_t index = 0; index < count; ++index) {
        vertices[index].pos = area->vertices[index].pos;
      }
      vertices[count].pos = *extra;
      size = cursorAreaMeasure(vertices, count + 1, &edges, &active, measured);
    } else if (count > 3) {
      size = cursorAreaMeasure(area->vertices, count, &edges, &active, measured);
    }
  }
  ds::dsList2Destruct(&active);
  ds::dsList2Destruct(&edges);
  return size;
}
DETIP_NATIVE(sub_822C0940, cursorAreaGetSize);

namespace {

// The diggable surface avatar's class.
constexpr int32_t kSurfaceAvatarClass = 23;

// The scene's diggable surface: its diggable surface avatar's ground when that avatar is of the surface class, else
// null.
diggablesurface::diggablesurfaceInst_s* SceneSurface(app::appScene_s* scene) {
  avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != kSurfaceAvatarClass) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The garden's cell size: its largest width over 128, as a float.
float GardenCellSize(const garden::gardenMain_s* garden) {
  return static_cast<float>(static_cast<uint32_t>(garden->gardenMaxWidth) >> 7);
}

// The scene of the first app scene unit whose type word is 1, null when none is.
app::appScene_s* ActiveUnitScene() {
  constexpr uint32_t kUnits = 5;
  for (uint32_t unit = 0; unit < kUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == 1) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

// The working lists of a rasterized area: its edges and the edges active on a row.
struct AreaLists {
  AreaLists() {
    ds::dsList2ConstructX(&edges, sizeof(cursorAreaEdge_s), kCursorAreaEdgeListStep, 0);
    ds::dsList2ConstructX(&active, sizeof(cursorAreaActiveEdge_s), kCursorAreaActiveListStep, 0);
  }
  ~AreaLists() {
    ds::dsList2Destruct(&edges);
    ds::dsList2Destruct(&active);
  }
  AreaLists(const AreaLists&) = delete;
  AreaLists& operator=(const AreaLists&) = delete;
  ds::dsList2_s edges;
  ds::dsList2_s active;
};

// The area rasterized and `action` applied to each of its cells on the surface. The original keeps the cells in two
// buffers of 7000, one for the local cursor (0x83EC7518) and one for a remote action (0x83EB2CF8); here they are counted
// first and given the room they take, as a larger area (10x Dig Area, settings.h) may have more.
void RasterizeAndApply(const cursorArea_s* area, AreaLists& lists, garden::gardenMain_s* garden, diggablesurface::diggablesurfaceInst_s* surface, uint32_t action, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t kind, uint32_t user) {
  cursorAreaBounds_s bounds;
  cursorAreaGetBounds(area->vertices, static_cast<int32_t>(area->count), pos, rot, &bounds);
  const float cell = GardenCellSize(garden);
  uint32_t cellCount = 0;
  const auto rasterize = [&](ml::mlVec* cells) {
    cursorAreaBuildEdges(area->vertices, area->count, scale, pos, rot, &lists.edges);
    cursorAreaRasterizeEdges(&bounds, cell, &lists.edges, &lists.active, cells, &cellCount);
  };
  rasterize(nullptr);
  std::vector<ml::mlVec> cells(cellCount);
  rasterize(cells.data());
  cursorAreaApplyActionToCells(static_cast<int32_t>(action), cell, static_cast<float>(cellCount), kind, cells.data(), &bounds, surface, user);
}

// The beams between the area's spades: a spade's locator of id 17 is where a beam starts, and its handle part's avatar
// holds the beams (its membranes of the reaching type), which bits 2 and 3 of its model's switch state byte 9 (the
// byte at +221) hide.
constexpr uint32_t kLocatorBeam = 17;
constexpr uint32_t kBeamSwitchByte = 9;
constexpr uint8_t kBeamSwitchMask = 0xF3;
constexpr uint8_t kBeamSwitchHidden = 4;

// The avatar holding a spade's beams, null without one. The original reads it through a missing spade as well, where
// the guest's low memory gives 0.
avatarInst_s* BeamHolder(avatarInst_s* spade) {
  if (spade == nullptr) {
    return nullptr;
  }
  return entity::SpadeOf(spade)->parts.handle.avatar;
}

// The beams of a holder shown or hidden.
void ShowBeams(avatarInst_s* holder, bool shown) {
  ds::dsList_s* list = holder->_model.membraneList.unitList;
  if (list == nullptr) {
    return;
  }
  auto* end = reinterpret_cast<avatar::avatarModelMembraneUnit_s*>(list->top.get());
  for (auto* unit = reinterpret_cast<avatar::avatarModelMembraneUnit_s*>(list->base.get()); unit < end; ++unit) {
    if (unit->type != avatar::kMembraneTypeReaching) {
      continue;
    }
    unit->isEnabled = shown ? 1 : 0;
    model::modelInst_s* model = holder->_model.draw;
    if (model != nullptr) {
      uint8_t& flags = gl::glModelGetSwitchStates(model)[kBeamSwitchByte];
      flags = static_cast<uint8_t>((flags & kBeamSwitchMask) | (shown ? 0 : kBeamSwitchHidden));
    }
  }
}

// The beams of a holder aimed at a point.
void AimBeams(avatarInst_s* holder, const ml::mlVec* at) {
  avatar::avatarModelMembraneSetUnitForces(&holder->_model.membraneList, at);
}

// The first beam locator of a spade, or null (also for a missing spade, whose locators the original reads as 0).
const db::dbLocatorUnit_s* BeamLocator(const avatarInst_s* spade) {
  if (spade == nullptr) {
    return nullptr;
  }
  const db::dbLocator_s* locators = spade->_model.locators;
  if (locators == nullptr) {
    return nullptr;
  }
  const db::dbLocatorUnit_s* units = db::LocatorUnits(locators);
  for (uint32_t index = 0; index < locators->numLocators; ++index) {
    if (units[index].id == kLocatorBeam) {
      return &units[index];
    }
  }
  return nullptr;
}

// Where a spade's first beam locator is, left as it is without a spade or locator.
void BeamStart(avatarInst_s* spade, ml::mlVec* pos) {
  if (spade == nullptr) {
    return;
  }
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(spade, kLocatorBeam);
  if (locator != nullptr) {
    avatar::avatarModelLocatorGetPosition(spade, locator, pos);
  }
}

}  // namespace

// cursorAreaUpdateBeams(area) (name proposed): the beams that join the area's spades: each spade's beams hidden and
// aimed at the first spade's beam locator, the spade before it shown and aimed at this one's; once there are more than
// two vertices the last spade's beams shown and aimed back at the first; and the targeted spade's beams aimed at the
// last spade (shown, or hidden when the area is empty).
void cursorAreaUpdateBeams(cursorArea_s* area) {
  ml::mlVec first{0.0f, 0.0f, 0.0f};
  ml::mlVec last{0.0f, 0.0f, 0.0f};
  if (area->count != 0) {
    BeamStart(area->vertices[0].spade, &first);
    BeamStart(area->vertices[area->count - 1].spade, &last);
  }
  for (uint32_t index = 0; index < area->count; index = (index + 1) & 0xFFu) {
    cursorAreaVertex_s& vertex = area->vertices[index];
    avatarInst_s* spade = vertex.spade;
    const db::dbLocatorUnit_s* locator = BeamLocator(spade);
    if (locator == nullptr || BeamHolder(spade) == nullptr) {
      continue;
    }
    model::modelInst_s* model = spade->_model.draw;
    const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    ml::mlVec here;
    db::dbLocatorGetPosition(locator, &spade->_mtx.basis, pose, &here);
    ShowBeams(BeamHolder(vertex.spade), false);
    AimBeams(BeamHolder(vertex.spade), &first);
    if (index != 0) {
      // The vertex before has a spade wherever this one has (the area only counts a vertex whose spade was made); the
      // original aims through whatever the guest reads otherwise.
      avatarInst_s* previous = BeamHolder(area->vertices[index - 1].spade);
      if (previous != nullptr) {
        AimBeams(previous, &here);
        ShowBeams(previous, true);
      }
    }
  }
  if (area->count > 2) {
    avatarInst_s* holder = BeamHolder(area->vertices[area->count - 1].spade);
    if (holder != nullptr) {
      AimBeams(holder, &first);
      ShowBeams(BeamHolder(area->vertices[area->count - 1].spade), true);
    }
  }
  avatarInst_s* holder = BeamHolder(area->target);
  if (holder == nullptr) {
    return;
  }
  if (area->count != 0) {
    AimBeams(holder, &last);
    ShowBeams(BeamHolder(area->target), true);
  } else {
    ShowBeams(holder, false);
  }
}
DETIP_NATIVE(sub_822C0058, cursorAreaUpdateBeams);

// cursorAreaRasterizeAndApplyAction(area, scene, value, action, pos, rot, scale, kind, user): the area's polygon, scaled
// and moved by pos and rot, rasterized in the garden's cells and the action applied to each, the surface's snow area
// then marked for rebuilding. Unless this box is a client of a session, an action in the active scene is passed on for
// the area's cursor. The value is not read. The area is a cursorArea_s (a garden feature's record holds one).
void cursorAreaRasterizeAndApplyAction(const void* area, app::appScene_s* scene, [[maybe_unused]] float value, uint32_t action, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, uint32_t kind, uint32_t user) {
  const auto* cursorArea = static_cast<const cursorArea_s*>(area);
  {
    AreaLists lists;
    if (cursorArea->count > 0) {
      garden::gardenMain_s* garden = scene->game->garden;
      diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(garden->scene);
      RasterizeAndApply(cursorArea, lists, garden, surface, action, pos, rot, scale, static_cast<int32_t>(kind), user);
      // The original writes the flag through a missing surface too; natively that is left out.
      if (surface != nullptr) {
        surface->snowAreaFieldDirty = 1;
      }
    }
  }
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
    return;
  }
  if (scene == ActiveUnitScene() && cursorArea->cursor != nullptr) {
    cursorNetSyncSendAreaAction(cursorArea->cursor, action);
  }
}
DETIP_NATIVE(sub_822BFC88, cursorAreaRasterizeAndApplyAction);

// cursorAreaApplyRemoteAction(area, action) (name proposed): an area action another box sent, applied here: the area
// rasterized at full scale in the garden's cells and the action applied to each, of kind 1 and for no user.
void cursorAreaApplyRemoteAction(const cursorArea_s* area, uint32_t action) {
  AreaLists lists;
  if (area->count > 0) {
    diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(garden::gardenMainGetGarden()->scene);
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    RasterizeAndApply(area, lists, garden, surface, action, nullptr, nullptr, 1.0f, 1, 0);
  }
}
DETIP_NATIVE(sub_822BFE80, cursorAreaApplyRemoteAction);

}  // namespace detip::native::cursor
