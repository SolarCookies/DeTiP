// debug nav, native only: the navigation debug view (debug_nav.h).

#include "game/debug/debug_nav.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_pagelist.h"
#include "game/garden/garden_access.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/settings/settings.h"

namespace detip::native::debug {

namespace {

using ml::mlVec;

// The colours (ImGui's packed RGBA).
constexpr ImU32 kCellClear = IM_COL32(120, 255, 120, 45);
constexpr ImU32 kCellSolid = IM_COL32(255, 40, 40, 110);
constexpr ImU32 kCellOccupied = IM_COL32(255, 150, 0, 100);
constexpr ImU32 kCellDisabled = IM_COL32(110, 110, 110, 120);
constexpr ImU32 kBarredStep = IM_COL32(255, 0, 255, 230);
constexpr ImU32 kBarredDiagonal = IM_COL32(255, 0, 255, 120);
constexpr ImU32 kOverlaySolid = IM_COL32(255, 40, 40, 200);
constexpr ImU32 kPanelBlocking = IM_COL32(255, 230, 0, 255);
constexpr ImU32 kPanelOpening = IM_COL32(0, 230, 255, 255);
constexpr ImU32 kFootprintSolid = IM_COL32(255, 60, 60, 220);
constexpr ImU32 kFootprintOccupancy = IM_COL32(255, 170, 40, 220);
constexpr ImU32 kFootprintCost = IM_COL32(90, 140, 255, 220);
constexpr ImU32 kPath = IM_COL32(60, 200, 255, 255);
constexpr ImU32 kPathSearchEnd = IM_COL32(255, 0, 255, 255);
constexpr ImU32 kMindDestination = IM_COL32(80, 255, 80, 255);
constexpr ImU32 kLabel = IM_COL32(255, 255, 255, 255);
constexpr ImU32 kLabelBacking = IM_COL32(0, 0, 0, 150);

// How far above the ground the view draws, so its lines sit over the grass.
constexpr float kLift = 0.4f;
// A cell is drawn this much of its half size, so neighbouring cells stay apart.
constexpr float kCellShare = 0.85f;
// The fence panel grid's cells (scene_pinata_fence_panels.cpp): 16 units, the panel half a cell off its index.
constexpr float kPanelCell = 16.0f;
constexpr float kPanelHalf = 8.0f;
// A footprint circle's segments, and the near plane the projection clips lines at (clip space z, Direct3D's 0 to w).
constexpr int kCircleSegments = 20;
constexpr float kNearClip = 0.001f;
// Draws without a new snapshot after which the garden counts as left behind.
constexpr uint32_t kStaleDraws = 30;

// The node flags (astar_types.h).
uint32_t Bits(uint32_t value, uint32_t shift, uint32_t width) {
  return (value >> shift) & ((1u << width) - 1u);
}

struct Line {
  mlVec from;
  mlVec to;
  ImU32 colour;
  float thickness;
};

struct Quad {
  mlVec corners[4];
  ImU32 colour;
  bool filled;
};

struct Mark {
  mlVec at;
  ImU32 colour;
  float pixels;
  bool cross;  // a cross, else a filled dot
};

struct Label {
  mlVec at;
  std::string text;
};

// One frame's view in world space.
struct Snapshot {
  std::vector<Quad> quads;
  std::vector<Line> lines;
  std::vector<Mark> marks;
  std::vector<Label> labels;
  uint32_t paths = 0;
  uint32_t solidCells = 0;
  uint32_t barredCells = 0;
  uint32_t panels = 0;
  uint32_t pathObjects = 0;
  uint32_t registeredObjects = 0;
  int32_t panelColumns = 0;  // the fence panel grid's size, 0 without one
  int32_t panelRows = 0;

  void Clear() {
    quads.clear();
    lines.clear();
    marks.clear();
    labels.clear();
    paths = solidCells = barredCells = panels = pathObjects = registeredObjects = 0;
    panelColumns = panelRows = 0;
  }
};

struct NavState {
  std::mutex mutex;
  Snapshot building;  // the game thread's, filled by the tick
  Snapshot shown;     // swapped in once complete, drawn by the HUD
  uint32_t drawsSinceTick = kStaleDraws;
};

NavState& State() {
  static NavState state;
  return state;
}

mlVec Lifted(const mlVec& at) {
  return mlVec{at.x, at.y + kLift, at.z};
}

const astar::aStarNodeData_s* NodeAt(const astar::aStarData_s* data, int32_t node) {
  return reinterpret_cast<const astar::aStarNodeData_s*>(data->nodes.get() + static_cast<uint32_t>(node) * data->nodeStride);
}

// The ground height under a point: the height of the graph's closest node, else the point's own.
float GroundY(const astar::aStarData_s* data, const mlVec& at) {
  int32_t node = -1;
  if (data != nullptr && astar::aStarDataPPGetClosestNodeToPosition(data, &at, &node) && node >= 0) {
    return NodeAt(data, node)->position.y;
  }
  return at.y;
}

void AddCircle(Snapshot& snapshot, const mlVec& centre, float radius, ImU32 colour) {
  constexpr float kTurn = 6.28318530718f;
  mlVec last{centre.x + radius, centre.y, centre.z};
  for (int i = 1; i <= kCircleSegments; ++i) {
    const float angle = kTurn * static_cast<float>(i) / static_cast<float>(kCircleSegments);
    const mlVec next{centre.x + radius * std::cos(angle), centre.y, centre.z + radius * std::sin(angle)};
    snapshot.lines.push_back({last, next, colour, 1.5f});
    last = next;
  }
}

// The base cells, their barred steps, and the overlay cells that are solid.
void AddGraph(Snapshot& snapshot, const astar::aStarData_s* data) {
  if (data == nullptr || data->type != astar::kDataTypePP) {
    return;
  }
  const auto* pp = reinterpret_cast<const astar::aStarDataPP_s*>(data);
  const float half = pp->nodeRadius * kCellShare;
  // The straight steps' edges (west, east, north, south: connection mask bits 0 to 3) and the diagonals' corners (bits
  // 4 to 7: north west, north east, south west, south east), as (x, z) directions.
  constexpr float kStraight[4][2] = {{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
  constexpr float kDiagonal[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}};
  for (int32_t node = 0; node < pp->numberOfNodesBase; ++node) {
    const astar::aStarNodeData_s* const cell = NodeAt(data, node);
    const mlVec at = Lifted(cell->position);
    const uint32_t flags = cell->flags;
    const bool solid = Bits(flags, astar::kNodeSolidCountShift, 4) != 0;
    const bool occupied = Bits(flags, astar::kNodeOccupancyCountShift, 5) != 0;
    const bool disabled = Bits(cell->flags2, astar::kNodeDisabledShift, 1) != 0;
    Quad quad{{{at.x - half, at.y, at.z - half}, {at.x + half, at.y, at.z - half}, {at.x + half, at.y, at.z + half}, {at.x - half, at.y, at.z + half}}, kCellClear, false};
    if (disabled) {
      quad.colour = kCellDisabled;
      quad.filled = true;
    } else if (solid) {
      quad.colour = kCellSolid;
      quad.filled = true;
      ++snapshot.solidCells;
    } else if (occupied) {
      quad.colour = kCellOccupied;
      quad.filled = true;
    }
    snapshot.quads.push_back(quad);
    const uint32_t mask = cell->connectionMask;
    if (mask == 0xFF) {
      continue;
    }
    ++snapshot.barredCells;
    for (int direction = 0; direction < 4; ++direction) {
      if ((mask & (1u << direction)) != 0) {
        continue;
      }
      const float dx = kStraight[direction][0];
      const float dz = kStraight[direction][1];
      const mlVec edge{at.x + dx * half, at.y, at.z + dz * half};
      snapshot.lines.push_back({{edge.x - dz * half, at.y, edge.z - dx * half}, {edge.x + dz * half, at.y, edge.z + dx * half}, kBarredStep, 2.5f});
    }
    for (int direction = 0; direction < 4; ++direction) {
      if ((mask & (0x10u << direction)) != 0) {
        continue;
      }
      const float dx = kDiagonal[direction][0] * half;
      const float dz = kDiagonal[direction][1] * half;
      snapshot.lines.push_back({{at.x + dx * 0.5f, at.y, at.z + dz * 0.5f}, {at.x + dx, at.y, at.z + dz}, kBarredDiagonal, 1.5f});
    }
  }
  const int32_t total = data->numberOfNodes;
  for (int32_t node = pp->numberOfNodesBase; node < total; ++node) {
    const astar::aStarNodeData_s* const cell = NodeAt(data, node);
    if (Bits(cell->flags, astar::kNodeSolidCountShift, 4) != 0) {
      snapshot.marks.push_back({Lifted(cell->position), kOverlaySolid, 3.0f, false});
    }
  }
}

// The garden's fence panels: each set cell of the two layers drawn as the panel it stands for (meGetIndexes run
// backwards): layer 0 panels run along x, layer 1 panels along z.
void AddFencePanels(Snapshot& snapshot, const scene::scenePinataFencePanels_s* panels, const astar::aStarData_s* data) {
  if (panels == nullptr || panels->grid == nullptr) {
    return;
  }
  snapshot.panelColumns = panels->rowSize;
  snapshot.panelRows = panels->rows;
  const float halfSpanX = static_cast<float>(panels->spanX) * 0.5f;
  const float halfSpanZ = static_cast<float>(panels->spanZ) * 0.5f;
  for (int32_t layer = 0; layer < 2; ++layer) {
    for (int32_t row = 0; row < panels->rows; ++row) {
      for (int32_t column = 0; column < panels->rowSize; ++column) {
        const uint32_t bits = panels->grid[(panels->rows * layer + row) * panels->rowSize + column];
        if (bits == 0) {
          continue;
        }
        const bool alongX = layer == 0;
        mlVec centre{kPanelCell * static_cast<float>(column) - halfSpanX, 0.0f, kPanelCell * static_cast<float>(row) - halfSpanZ};
        if (alongX) {
          centre.x += kPanelHalf;
        } else {
          centre.z += kPanelHalf;
        }
        centre.y = GroundY(data, centre) + kLift * 2.0f;
        const mlVec from{centre.x - (alongX ? kPanelHalf : 0.0f), centre.y, centre.z - (alongX ? 0.0f : kPanelHalf)};
        const mlVec to{centre.x + (alongX ? kPanelHalf : 0.0f), centre.y, centre.z + (alongX ? 0.0f : kPanelHalf)};
        const bool blocking = (bits & ~scene::kScenePinataFencePanelOpening) != 0;
        snapshot.lines.push_back({from, to, blocking ? kPanelBlocking : kPanelOpening, 4.0f});
        ++snapshot.panels;
      }
    }
  }
}

// What an avatar's path object does to the graph, as its footprint's colour.
ImU32 FootprintColour(uint32_t representation) {
  switch (static_cast<int32_t>(representation)) {
    case scene::kSceneAStarListSolid:
      return kFootprintSolid;
    case scene::kSceneAStarListCost:
      return kFootprintCost;
    default:
      return kFootprintOccupancy;
  }
}

// Every path object's footprint, while its nodes are registered on the graph.
void AddFootprints(Snapshot& snapshot, app::appScene_s* scene) {
  ds::dsPageList_s* const list = &scene->pathobject.pathObjectList;
  ds::dsMemoryContainerUnit_s* const unit = &list->memoryContainer.firstUnit;
  uint8_t* const first = unit->base;
  if (first == nullptr || !(first < unit->top)) {
    return;
  }
  ds::dsPageListIter_s iter;
  iter.unit = unit;
  iter.data = first - list->blockSize;
  for (uint8_t* block = ds::dsPageListGetFirst(list, &iter); block != nullptr; block = ds::dsPageListGetFirst(list, &iter)) {
    const auto* const object = reinterpret_cast<const scene::scenePathObject_s*>(block);
    ++snapshot.pathObjects;
    if (object->nodeList == nullptr || object->cylinder.radius <= 0.0f) {
      continue;
    }
    ++snapshot.registeredObjects;
    AddCircle(snapshot, Lifted(object->cylinder.base), object->cylinder.radius, FootprintColour(object->representation));
  }
}

// Each actor's A* path (from where it stands through its waypoints), the end node its search was given, and its mind's
// destination with the current goal's name.
void AddActors(Snapshot& snapshot, app::appScene_s* scene, const astar::aStarData_s* data) {
  for (ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = actor::AvatarOf(reinterpret_cast<actor::actorInst_s*>(node));
    mlVec position{};
    avatar::avatarPosGet(avatar, &position);
    const mlVec from = Lifted(position);
    std::string label = std::to_string(avatar->_pinata.tag);
    const scene::scenePathObject_s* const object = avatar->_pathObject.pathObject;
    const astar::aStarInst_s* const search = object != nullptr ? object->aStarInstance.get() : nullptr;
    if (search != nullptr && search->path != nullptr && search->path->listSize != 0) {
      const ds::dsList_s* const path = search->path;
      mlVec last = from;
      for (uint32_t index = 0; index < path->listSize; ++index) {
        const auto* const unit = reinterpret_cast<const astar::aStarPathUnit_s*>(path->base.get() + index * path->blockSize);
        const mlVec point = Lifted(unit->position);
        snapshot.lines.push_back({last, point, kPath, 2.0f});
        snapshot.marks.push_back({point, kPath, 3.5f, false});
        last = point;
      }
      ++snapshot.paths;
      label += " path " + std::to_string(path->listSize);
    }
    if (search != nullptr && data != nullptr && search->destinationNode >= 0 && search->destinationNode < data->numberOfNodes && search->path != nullptr) {
      snapshot.marks.push_back({Lifted(NodeAt(data, search->destinationNode)->position), kPathSearchEnd, 6.0f, true});
    }
    const actor::actorMindInst_s* const mind = actor::ActorOf(avatar)->mind;
    if (mind != nullptr) {
      const ds::dsLinkedListNode_s* const current = mind->_goal.current;
      if (current != nullptr && current != &mind->_goal.sentinel) {
        const auto* const goal = reinterpret_cast<const actor::actorMindGoal_s*>(current);
        if (const char* name = actor::actorMindGoalIdGetName(goal->id); name != nullptr) {
          label += std::string(" ") + name;
        }
        const int32_t top = mind->destinationPositionIndex;
        if (top >= 0 && top < static_cast<int32_t>(actor::kMindDestinations)) {
          const mlVec destination = Lifted(mind->destinationPositionStack[top]);
          snapshot.lines.push_back({from, destination, kMindDestination, 1.0f});
          snapshot.marks.push_back({destination, kMindDestination, 7.0f, true});
        }
      }
    }
    snapshot.labels.push_back({mlVec{position.x, position.y + 6.0f, position.z}, std::move(label)});
  }
}

// A point through the main camera into clip space (row vectors: point times view times projection).
struct Clip {
  float x, y, z, w;
};

Clip Transform(const ml::mlMtx44& m, const mlVec& p) {
  return {p.x * m.m[0][0] + p.y * m.m[1][0] + p.z * m.m[2][0] + m.m[3][0], p.x * m.m[0][1] + p.y * m.m[1][1] + p.z * m.m[2][1] + m.m[3][1], p.x * m.m[0][2] + p.y * m.m[1][2] + p.z * m.m[2][2] + m.m[3][2], p.x * m.m[0][3] + p.y * m.m[1][3] + p.z * m.m[2][3] + m.m[3][3]};
}

// What the view draws with: the camera's view times projection and the display it maps onto.
class Projector {
 public:
  Projector(const ml::mlMtx44& view, const ml::mlMtx44& projection, ImVec2 origin, ImVec2 size) : origin_(origin), size_(size) {
    for (int row = 0; row < 4; ++row) {
      for (int column = 0; column < 4; ++column) {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
          sum += view.m[row][k] * projection.m[k][column];
        }
        matrix_.m[row][column] = sum;
      }
    }
  }

  // A world point on the display; false when it is behind the near plane.
  bool Point(const mlVec& at, ImVec2* out) const { return ToScreen(Transform(matrix_, at), out); }

  // A world line on the display, cut at the near plane; false when none of it is in front.
  bool Segment(const mlVec& from, const mlVec& to, ImVec2* a, ImVec2* b) const {
    Clip p = Transform(matrix_, from);
    Clip q = Transform(matrix_, to);
    const bool pIn = p.z >= kNearClip * p.w && p.w > 0.0f;
    const bool qIn = q.z >= kNearClip * q.w && q.w > 0.0f;
    if (!pIn && !qIn) {
      return false;
    }
    if (!pIn || !qIn) {
      // Where z reaches the near plane along the line (z - near w changes sign).
      const float dp = p.z - kNearClip * p.w;
      const float dq = q.z - kNearClip * q.w;
      const float t = dp / (dp - dq);
      const Clip cut{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t, p.w + (q.w - p.w) * t};
      (pIn ? q : p) = cut;
    }
    return ToScreen(p, a) && ToScreen(q, b);
  }

 private:
  bool ToScreen(const Clip& c, ImVec2* out) const {
    if (c.w <= 0.0f) {
      return false;
    }
    const float y = c.y / c.w;
    out->x = origin_.x + (c.x / c.w * 0.5f + 0.5f) * size_.x;
    out->y = origin_.y + (0.5f - y * 0.5f) * size_.y;
    return true;
  }

  ml::mlMtx44 matrix_{};
  ImVec2 origin_;
  ImVec2 size_;
};

void DrawSnapshot(const Snapshot& snapshot, ImDrawList& list, const Projector& projector) {
  for (const Quad& quad : snapshot.quads) {
    ImVec2 corners[4];
    bool shown = true;
    for (int i = 0; i < 4 && shown; ++i) {
      shown = projector.Point(quad.corners[i], &corners[i]);
    }
    if (!shown) {
      continue;
    }
    if (quad.filled) {
      list.AddQuadFilled(corners[0], corners[1], corners[2], corners[3], quad.colour);
    } else {
      list.AddQuad(corners[0], corners[1], corners[2], corners[3], quad.colour, 1.0f);
    }
  }
  for (const Line& line : snapshot.lines) {
    ImVec2 a, b;
    if (projector.Segment(line.from, line.to, &a, &b)) {
      list.AddLine(a, b, line.colour, line.thickness);
    }
  }
  for (const Mark& mark : snapshot.marks) {
    ImVec2 at;
    if (!projector.Point(mark.at, &at)) {
      continue;
    }
    if (mark.cross) {
      const float r = mark.pixels;
      list.AddLine(ImVec2(at.x - r, at.y - r), ImVec2(at.x + r, at.y + r), mark.colour, 2.5f);
      list.AddLine(ImVec2(at.x - r, at.y + r), ImVec2(at.x + r, at.y - r), mark.colour, 2.5f);
    } else {
      list.AddCircleFilled(at, mark.pixels, mark.colour);
    }
  }
  for (const Label& label : snapshot.labels) {
    ImVec2 at;
    if (!projector.Point(label.at, &at)) {
      continue;
    }
    const ImVec2 extent = ImGui::CalcTextSize(label.text.c_str());
    const ImVec2 min(at.x - extent.x * 0.5f - 3.0f, at.y - extent.y - 3.0f);
    list.AddRectFilled(min, ImVec2(at.x + extent.x * 0.5f + 3.0f, at.y), kLabelBacking, 2.0f);
    list.AddText(ImVec2(min.x + 3.0f, min.y + 1.5f), kLabel, label.text.c_str());
  }
}

// The key to the colours and the snapshot's counts, in the top left corner.
void DrawLegend(const Snapshot& snapshot, ImDrawList& list, ImVec2 origin) {
  struct Entry {
    ImU32 colour;
    const char* text;
  };
  constexpr Entry kEntries[] = {
      {kCellSolid, "solid cell"}, {kCellOccupied, "occupied cell"}, {kCellDisabled, "disabled cell"}, {kBarredStep, "barred step (connection mask)"}, {kPanelBlocking, "fence panel"}, {kPanelOpening, "gate opening"},
      {kFootprintSolid, "footprint: solid"}, {kFootprintOccupancy, "footprint: occupancy"}, {kFootprintCost, "footprint: cost"}, {kPath, "A* path"}, {kPathSearchEnd, "search end node"}, {kMindDestination, "mind destination"},
  };
  char counts[160];
  std::snprintf(counts, sizeof(counts), "nav debug: %u solid cells, %u barred cells, %u paths", snapshot.solidCells, snapshot.barredCells, snapshot.paths);
  char fences[160];
  std::snprintf(fences, sizeof(fences), "%u fence panels (grid %d x %d), %u of %u path objects on the graph", snapshot.panels, snapshot.panelColumns, snapshot.panelRows, snapshot.registeredObjects, snapshot.pathObjects);
  const float line = ImGui::GetTextLineHeight() + 2.0f;
  const float width = std::max(ImGui::CalcTextSize(counts).x, ImGui::CalcTextSize(fences).x) + 16.0f;
  const ImVec2 min(origin.x + 8.0f, origin.y + 48.0f);
  list.AddRectFilled(min, ImVec2(min.x + width, min.y + line * (2.0f + static_cast<float>(std::size(kEntries))) + 8.0f), kLabelBacking, 3.0f);
  list.AddText(ImVec2(min.x + 6.0f, min.y + 4.0f), kLabel, counts);
  list.AddText(ImVec2(min.x + 6.0f, min.y + 4.0f + line), kLabel, fences);
  float y = min.y + 4.0f + line * 2.0f;
  for (const Entry& entry : kEntries) {
    list.AddRectFilled(ImVec2(min.x + 6.0f, y + 3.0f), ImVec2(min.x + 18.0f, y + line - 5.0f), entry.colour | IM_COL32(0, 0, 0, 255));
    list.AddText(ImVec2(min.x + 24.0f, y), kLabel, entry.text);
    y += line;
  }
}

}  // namespace

bool debugNavEnabled() {
  return settings::settingsBool(settings::kNavDebug);
}

void debugNavTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain == nullptr || !debugNavEnabled()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetScene(gardenMain);
  if (scene == nullptr) {
    return;
  }
  NavState& state = State();
  Snapshot& snapshot = state.building;
  snapshot.Clear();
  const astar::aStarData_s* const data = scene->aStar.data;
  AddGraph(snapshot, data);
  AddFencePanels(snapshot, garden::gardenMainGetFencePanels(gardenMain), data);
  AddFootprints(snapshot, scene);
  AddActors(snapshot, scene, data);
  const std::lock_guard lock(state.mutex);
  std::swap(state.building, state.shown);
  state.drawsSinceTick = 0;
}

void debugNavDraw() {
  if (!debugNavEnabled()) {
    return;
  }
  NavState& state = State();
  const std::lock_guard lock(state.mutex);
  if (state.drawsSinceTick >= kStaleDraws) {
    return;
  }
  ++state.drawsSinceTick;
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  if (camera == nullptr) {
    return;
  }
  const ImGuiViewport* const viewport = ImGui::GetMainViewport();
  ImDrawList& list = *ImGui::GetBackgroundDrawList();
  const Projector projector(camera->viewMtx, camera->projMtx, viewport->Pos, viewport->Size);
  DrawSnapshot(state.shown, list, projector);
  DrawLegend(state.shown, list, viewport->Pos);
}

}  // namespace detip::native::debug
