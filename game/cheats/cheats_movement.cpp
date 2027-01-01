// cheats, native only: No Clip, Walk Through Walls (cheats.h, cheats_movement.h, docs/native_cheats.md). Stage 1's
// src/modding/cheats/cheats_movement.cpp, at the same points of the game's logic (docs/re/collision.md 2.5 and 5).
//
// No Clip. The cursor is held in a square round the garden's middle each tick (cursorInstClampToGarden): its half
// width is the garden's (less the ring it holds) while a tool is open or something is carried, and the wider cursor
// limit while the default cursor is out (cursorInstGetGardenLimit). Outside the garden's region the game itself puts
// the cursor in its outside mode, where no tool opens, so nothing is dug, watered or placed out there. The cheat
// widens only the default cursor's limit, to the map's extent (the box round the vertices of its background's
// collision triangles), never while the cursor holds something, and keeps the cursor where the map has a floor. Off
// the diggable plot the cursor's ground height came from the plot's nearest edge; there it comes from the map's floor
// instead. Turned off, the next clamp brings the cursor back to the garden's edge. Natively the backgrounds' collision
// triangles are not installed yet (docs/native_progress_assets.md, unit 6): the map's box is then the background
// model's bounds and there is no floor to keep to or ride, so the cursor roams the whole box at the ground height the
// game gives it off the plot (MapBox).
//
// Walk Through Walls. Fences and walls are fence pieces (entityAvatarPinataFence, gates too). A fence enters the A*
// grid through its juice's A* callback (fence::meAffectAStar): its panel bits go into the garden's fence panels, which
// cut the connections between the grid nodes on either side, and its two ends add to the solid count of their nodes.
// The game takes that away itself for a fence picked up or a gate opened (pinataobjAffectAStar(fence, 0)). While on,
// every fence is kept that way, so no path, destination search or pen sees it, and walkers' bodies are not pushed off
// its volumes (_avatarDeflectTest, the pinata body's only test against other avatars). Thrown objects test avatars
// through other hit tests, which stay as they are. Turned off, each fence gets its A* effect back as the game decides
// it on putting one down (meAdjustPanelsForPickedUpCount).

#include "game/cheats/cheats_movement.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_surfacemonitor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/hit/hit_types.h"
#include "game/pinatabg/pinatabg.h"
#include "game/pinatajuice/pinatajuice_inst_fields.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_misc_types.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

using avatar::avatarInst_s;
using cursor::cursorInst_s;

// No Clip.

// The triangle mask of floors (docs/re/collision.md 4.2), and how far over and under the map's triangles a floor test
// starts and ends.
constexpr uint32_t kMaskFloor = 0x8;
constexpr float kFloorTestMargin = 1.0f;

// The map's extent: the box round its background's collision triangles.
struct Box {
  float minX, maxX, minY, maxY, minZ, maxZ;
};

// The map's box, made once for each background, whether the background has the collision triangles that tell where its
// floor is, and where each cursor last stood on a floor.
struct NoClip {
  const avatarInst_s* background = nullptr;
  std::optional<Box> box;
  bool floors = false;
  std::unordered_map<const cursorInst_s*, std::pair<float, float>> lastFloor;
};

NoClip& CurrentNoClip() {
  static NoClip state;
  return state;
}

app::appScene_s* SceneOf(const cursorInst_s* cursor) {
  return cursor->base.scene;
}

// The scene's pinata background, null for a scene without one.
avatarInst_s* Background(app::appScene_s* scene) {
  return scene != nullptr && diggablesurface::diggableSurfaceOfScene(scene) != nullptr ? app::appSceneGetFirstBackground(scene) : nullptr;
}

// The box round every vertex of the triangle hits, nothing when they have none.
std::optional<Box> BoxOfHits(const db::dbTriHit_s* hits) {
  const uint32_t count = hits->posArray.numPositions;
  const ml::mlVec* const vertices = hits->posArray.positions;
  if (count == 0 || vertices == nullptr) {
    return std::nullopt;
  }
  Box box{INFINITY, -INFINITY, INFINITY, -INFINITY, INFINITY, -INFINITY};
  for (uint32_t index = 0; index < count; ++index) {
    const ml::mlVec& vertex = vertices[index];
    box = {std::min(box.minX, vertex.x), std::max(box.maxX, vertex.x), std::min(box.minY, vertex.y), std::max(box.maxY, vertex.y), std::min(box.minZ, vertex.z), std::max(box.maxZ, vertex.z)};
  }
  return box;
}

// The map's box for the scene's background: round the vertices of its collision triangles. The native install has
// no triangle hits for the backgrounds yet (docs/native_progress_assets.md, unit 6), so without them it is the box of
// the background model's bounds, which the scene keeps in its extent, and the map has no floor to find: the cursor
// roams the whole box at the ground height the game gives it. Nothing without a pinata background. Made, and logged,
// once for each background.
std::optional<Box> MapBox(app::appScene_s* scene) {
  avatarInst_s* const background = Background(scene);
  if (background == nullptr) {
    return std::nullopt;
  }
  NoClip& state = CurrentNoClip();
  if (background == state.background) {
    return state.box;
  }
  state.background = background;
  state.lastFloor.clear();
  const db::dbTriHit_s* const hits = avatar::avatarHitGetTriHits(background);
  const scene::sceneExtentBounds_s& bounds = scene->extent.bgBound;
  state.floors = hits != nullptr;
  if (hits != nullptr) {
    state.box = BoxOfHits(hits);
  } else if (bounds.isValid != 0) {
    state.box = Box{bounds.min.x, bounds.max.x, bounds.min.y, bounds.max.y, bounds.min.z, bounds.max.z};
  } else {
    state.box.reset();
  }
  if (state.box) {
    const Box& box = *state.box;
    platform::LogInfo("cheats: No Clip: the map's box (from its {}) is x {:.0f} to {:.0f}, z {:.0f} to {:.0f}", hits != nullptr ? "collision triangles" : "model's bounds", box.minX, box.maxX, box.minZ, box.maxZ);
  }
  return state.box;
}

// The square half width that holds the whole box.
float HalfWidth(const Box& box) {
  return std::max({std::fabs(box.minX), std::fabs(box.maxX), std::fabs(box.minZ), std::fabs(box.maxZ)});
}

bool InsideThePlot(const diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos) {
  return diggablesurface::diggablesurfaceInstGetPositionIsWithin(surface, pos) != 0;
}

// The height of the map's floor under (x, z): its highest floor triangle there, or nothing where it has none.
std::optional<float> FloorHeight(app::appScene_s* scene, const Box& box, float x, float z) {
  avatarInst_s* const background = Background(scene);
  if (background == nullptr) {
    return std::nullopt;
  }
  const ml::mlVec from{x, box.maxY + kFloorTestMargin, z};
  ml::mlVec to{x, box.minY - kFloorTestMargin, z};
  hit::HitResult_s result{};
  if (pinatabg::pinatabgClassHitTestMovingPoint(background, &from, &to, kMaskFloor, 0u, &result) == 0) {
    return std::nullopt;
  }
  return to.y;
}

void ClampInto(const Box& box, ml::mlVec* pos) {
  pos->x = std::clamp(pos->x, box.minX, box.maxX);
  pos->z = std::clamp(pos->z, box.minZ, box.maxZ);
}

// Walk Through Walls.

// A fence's tag class.
constexpr uint32_t kTagClassFence = 13;

// Whether the fences of the garden are let go, for which garden, the fences loaded since (their panels set without the
// A*), and whether this file is giving a fence its A* effect itself.
struct Walls {
  bool applied = false;
  const garden::gardenMain_s* garden = nullptr;
  std::unordered_set<const avatarInst_s*> loaded;
  bool restoring = false;
};

Walls& CurrentWalls() {
  static Walls state;
  return state;
}

// A fence piece: of the fence's tag class, with the fence's own A* callback.
bool IsFence(const avatarInst_s* avatar) {
  if (avatar == nullptr || avatar->_pinata.tagClass != kTagClassFence) {
    return false;
  }
  const pinatajuice::pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(avatar);
  return juice != nullptr && pinatajuice::pinatajuiceInstGetAffectAStar(juice) == &entity::fence::meAffectAStar;
}

bool AffectsAStar(const avatarInst_s* fence) {
  return pinatajuice::JuiceOf(fence)->isAffectingAStar != 0;
}

// Carried by the cursor or a pinata: its carrier's id is set.
bool PickedUp(const avatarInst_s* fence) {
  return *reinterpret_cast<const uint16_t*>(&pinatajuice::JuiceOf(fence)->pickup.pickedUpBy.id) != 0;
}

// The fences of the garden's scene.
std::vector<avatarInst_s*> Fences(const garden::gardenMain_s* garden) {
  std::vector<avatarInst_s*> fences;
  const app::appScene_s* const scene = garden->scene;
  if (scene == nullptr) {
    return fences;
  }
  for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    avatarInst_s* const candidate = avatar::avatarInstFromAvatarListNode(node);
    if (avatar::avatarInstGetIsRemoved(candidate) == 0 && IsFence(candidate)) {
      fences.push_back(candidate);
    }
  }
  return fences;
}

// A fence let go of the A*, as the game does for one picked up. A fence loaded meanwhile has its panels without having
// told the A*, so it tells it first and then lets go, which takes the panels away again.
void LetGo(avatarInst_s* fence, bool loaded) {
  Walls& walls = CurrentWalls();
  if (AffectsAStar(fence)) {
    pinataobj::pinataobjAffectAStar(fence, 0u);
  } else if (loaded && !PickedUp(fence)) {
    walls.restoring = true;
    pinataobj::pinataobjAffectAStar(fence, 1u);
    walls.restoring = false;
    pinataobj::pinataobjAffectAStar(fence, 0u);
  }
}

// The nodes the fences changed, written to the pinata A* graph now rather than at the end of the next tick.
void FlushAStar(const garden::gardenMain_s* garden) {
  app::appScene_s* const scene = garden->scene;
  if (scene != nullptr && scene->game != nullptr) {
    scene::sceneMainPinataAStarFlushDirtyNodesToAStar(&scene->game->aStar);
  }
}

void TickWalkThroughWalls(garden::gardenMain_s* garden) {
  Walls& walls = CurrentWalls();
  const bool on = cheatsOn(Cheat::kWalkThroughWalls);
  if (on && (!walls.applied || walls.garden != garden)) {
    const std::vector<avatarInst_s*> fences = Fences(garden);
    for (avatarInst_s* const fence : fences) {
      LetGo(fence, walls.loaded.contains(fence));
    }
    walls.loaded.clear();
    walls.applied = true;
    walls.garden = garden;
    FlushAStar(garden);
    platform::LogInfo("cheats: Walk Through Walls: {} fences let go of the A*", fences.size());
  } else if (on && !walls.loaded.empty()) {
    for (avatarInst_s* const fence : Fences(garden)) {
      if (walls.loaded.contains(fence)) {
        LetGo(fence, true);
      }
    }
    walls.loaded.clear();
    FlushAStar(garden);
  } else if (!on && walls.applied) {
    const std::vector<avatarInst_s*> fences = Fences(garden);
    for (avatarInst_s* const fence : fences) {
      entity::fence::meAdjustPanelsForPickedUpCount(fence);
    }
    walls.applied = false;
    walls.garden = nullptr;
    FlushAStar(garden);
    platform::LogInfo("cheats: Walk Through Walls: {} fences back on the A*", fences.size());
  }
}

}  // namespace

float cheatsCursorGardenLimit(cursorInst_s* cursor, float limit) {
  if (!cheatsOn(Cheat::kNoClip) || cursor::cursorMarkerGetPickedUp(cursor->marker) != nullptr) {
    return limit;
  }
  const std::optional<Box> box = MapBox(SceneOf(cursor));
  if (!box) {
    return limit;
  }
  return std::max(limit, HalfWidth(*box));
}

void cheatsCursorKeepOnMap(cursorInst_s* cursor) {
  if (!cheatsOn(Cheat::kNoClip)) {
    CurrentNoClip().lastFloor.erase(cursor);
    return;
  }
  app::appScene_s* const scene = SceneOf(cursor);
  const std::optional<Box> box = MapBox(scene);
  const diggablesurface::diggablesurfaceInst_s* const surface = diggablesurface::diggableSurfaceOfScene(scene);
  if (!box || surface == nullptr) {
    return;
  }
  ClampInto(*box, &cursor->position);
  ClampInto(*box, &cursor->destination);
  const bool floors = CurrentNoClip().floors;
  const auto onFloor = [&](const ml::mlVec& at) { return !floors || InsideThePlot(surface, &at) || FloorHeight(scene, *box, at.x, at.z).has_value(); };
  auto& lastFloor = CurrentNoClip().lastFloor;
  if (onFloor(cursor->position)) {
    lastFloor[cursor] = {cursor->position.x, cursor->position.z};
  } else if (const auto last = lastFloor.find(cursor); last != lastFloor.end()) {
    cursor->position.x = last->second.first;
    cursor->position.z = last->second.second;
  }
  if (!onFloor(cursor->destination)) {
    cursor->destination.x = cursor->position.x;
    cursor->destination.z = cursor->position.z;
  }
}

float cheatsCursorGroundHeight(const cursor::cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, float height) {
  if (!cheatsOn(Cheat::kNoClip)) {
    return height;
  }
  const diggablesurface::diggablesurfaceInst_s* const surface = monitor->surface;
  const cursorInst_s* const cursor = monitor->cursor;
  if (surface == nullptr || cursor == nullptr || InsideThePlot(surface, pos)) {
    return height;
  }
  app::appScene_s* const scene = SceneOf(cursor);
  const std::optional<Box> box = MapBox(scene);
  if (!box) {
    return height;
  }
  return FloorHeight(scene, *box, pos->x, pos->z).value_or(height);
}

bool cheatsFenceStaysOffAStar(const avatarInst_s* avatar, uint32_t affect) {
  return affect != 0 && !CurrentWalls().restoring && cheatsOn(Cheat::kWalkThroughWalls) && IsFence(avatar);
}

void cheatsFenceLoaded(const avatarInst_s* fence) {
  if (cheatsOn(Cheat::kWalkThroughWalls)) {
    CurrentWalls().loaded.insert(fence);
  }
}

bool cheatsFenceLetsThrough(const avatarInst_s* avatar) {
  return cheatsOn(Cheat::kWalkThroughWalls) && IsFence(avatar);
}

void cheatsMovementGardenTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain != garden::gardenMainGetGarden()) {
    return;
  }
  TickWalkThroughWalls(gardenMain);
}

}  // namespace detip::native::cheats
