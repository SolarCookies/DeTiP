// cursor_cookiecutter, native: the cookie cutter, the area shape a cursor stamps: its set up, its tick (the blend of its
// shapes counted down and its areas turned to the camera), turning its area by a yaw, the edge lengths and yaws of its
// area cached, a point and its facing at a share of the way round the area's perimeter, its shape set, the colour of
// its current cell and its cells moved along their paths, and taking the scene's cursor out of a shop. The retail link
// order also puts four couch social steps here (whether a second player's cursor may join, the host asked to let a
// player join, the player added to the running session and the second cursor spawned) and the cursor's locks (stage 1
// game/cursor/cursor_cookiecutter.cpp; the tick is stage 1 game/cursor/cursor_controls.cpp's).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_area.h"
#include "game/cursor/cursor_cookiecutter.h"
#include "game/cursor/cursor_cookiecutter_pending.h"
#include "game/cursor/cursor_couchsocial.h"
#include "game/cursor/cursor_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_colour_b1.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_spline.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;

constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0, 0.49999999
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);       // 0x821612B0, 2 pi from a float

// An angle given in turns wrapped into [0, 2pi): the whole turns (the turns less 0.49999999, rounded to the nearest)
// taken off and the rest times 2pi, in double as the original does.
float WrapTurns(float turns) {
  const double whole = static_cast<double>(static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf)));
  return static_cast<float>((static_cast<double>(turns) - whole) * kTwoPi);
}

// An angle given in turns wrapped into a turn about 0: the nearest whole turns taken off.
float WrapTurnsAboutZero(float turns) {
  const double whole = static_cast<double>(static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns))));
  return static_cast<float>((static_cast<double>(turns) - whole) * kTwoPi);
}

// A yaw eased towards a neighbouring edge's: half the turn between them, weighted, then wrapped.
float BlendYaw(float yaw, float neighbour, float weight) {
  const float turn = WrapTurnsAboutZero((neighbour - yaw) * ml::kInverseTwoPi);
  return WrapTurns((turn * weight * 0.5f + yaw) * ml::kInverseTwoPi);
}

}  // namespace

// meCacheAreaData(area): each edge's length added up round the area, and each edge's outward yaw (from the edge crossed
// with the up axis, its products with 0 kept as the original does).
void meCacheAreaData(cursorCookieCutterArea_s* area) {
  const int32_t count = static_cast<int32_t>(area->area.count);
  if (count < 1) {
    return;
  }
  for (int32_t index = 1; index <= count; ++index) {
    const ml::mlVec& from = area->area.vertices[index - 1].pos;
    const ml::mlVec& to = area->area.vertices[index % count].pos;
    const ml::mlVec edge = to - from;
    area->perimeter[index] = area->perimeter[index - 1] + Length(edge);
    const ml::mlVec normal{edge.z, 0.0f, -edge.x};
    ml::mlVecGetYaw(&normal, &area->edgeYaws[index - 1]);
  }
}
DETIP_NATIVE(sub_822C36A0, meCacheAreaData);

// meGetPointFromArea(cutter, origin, out, outYaw, current, share, scale): the point a share of the way round the area
// (the cutter's current shape's, or the previous shape's when current is 0) and the facing there. An area with no
// vertices gives the point the scale away from the origin at the cutter's yaw plus that share of a turn. The original
// takes two more arguments it never reads (the perimeter walk does not read the one it passes on); they are left out.
void meGetPointFromArea(cursorCookieCutter_s* cutter, const ml::mlVec* origin, ml::mlVec* out, float* outYaw, uint32_t current, float share, float scale) {
  cursorCookieCutterArea_s* area = current == 0 ? &cutter->previousArea : &cutter->area;
  if (area->area.count != 0) {
    meGetPointOnAreaPerimiter(cutter, area, origin, out, outYaw, share, scale);
    return;
  }
  const float yaw = WrapTurns((cutter->yaw + share * ml::kTwoPi) * ml::kInverseTwoPi);
  *outYaw = yaw;
  *out = *origin;
  ml::mlVecMeAddYawDist(out, yaw, scale);
}
DETIP_NATIVE(sub_822C3820, meGetPointFromArea);

// meGetPointOnAreaPerimiter(cutter, area, origin, out, outYaw, share, scale): out set to the point a share of the way
// round the area's perimeter (the turned area scaled, from origin) and outYaw to the facing there: the edge's outward
// yaw, eased towards the neighbouring edge's over the edge's first and last quarters, plus the cutter's yaw. The
// original takes two more arguments it never reads; they are left out.
void meGetPointOnAreaPerimiter(cursorCookieCutter_s* cutter, cursorCookieCutterArea_s* area, const ml::mlVec* origin, ml::mlVec* out, float* outYaw, float share, float scale) {
  const int32_t count = static_cast<int32_t>(area->area.count);
  const float distance = area->perimeter[count] * share;
  if (count <= 0) {
    return;
  }
  int32_t edge = 0;
  while (distance > area->perimeter[edge + 1]) {
    if (++edge >= count) {
      return;
    }
  }
  const float start = area->perimeter[edge];
  const float end = area->perimeter[edge + 1];
  const float along = (distance - start) / (end - start);
  const int32_t next = edge == count - 1 ? 0 : edge + 1;
  const ml::mlVec& to = area->turned.vertices[next].pos;
  const ml::mlVec& from = area->turned.vertices[edge].pos;
  const float rest = 1.0f - along;
  const ml::mlVec place = from * scale * rest + to * scale * along;
  *out = place;
  // Each coordinate of the origin is read after the point is stored, as the original does (origin may be out).
  *out = place + *origin;
  const float edgeYaw = area->edgeYaws[edge];
  if (along < 0.25f) {
    const int32_t previous = edge == 0 ? count - 1 : edge - 1;
    *outYaw = BlendYaw(edgeYaw, area->edgeYaws[previous], 1.0f - along * 4.0f);
  } else if (along > 0.75f) {
    *outYaw = BlendYaw(edgeYaw, area->edgeYaws[next], 1.0f - rest * 4.0f);
  } else {
    *outYaw = edgeYaw;
  }
  *outYaw = WrapTurns((cutter->yaw + *outYaw) * ml::kInverseTwoPi);
}
DETIP_NATIVE(sub_822C38B8, meGetPointOnAreaPerimiter);

// meRotateAreaForGivenYaw(area, yaw): each vertex turned by yaw into the turned area.
void meRotateAreaForGivenYaw(cursorCookieCutterArea_s* area, float yaw) {
  const int32_t count = static_cast<int32_t>(area->area.count);
  if (count <= 0) {
    return;
  }
  for (int32_t index = 0; index < count; ++index) {
    ml::mlVecRotateYaw(&area->turned.vertices[index].pos, &area->area.vertices[index].pos, yaw);
  }
}
DETIP_NATIVE(sub_822C37B8, meRotateAreaForGivenYaw);

namespace {

// The service word a shop is left with.
constexpr uint32_t kServiceNone = 0xFFFFFFFEu;

// The players' box keys (nine of them).
constexpr uint32_t kPlayerKeys = 9;

// The original tests the player found against 12, which an index of the nine keys never is.
constexpr uint32_t kPlayerNotAShop = 12;

}  // namespace

// cursorCookieCutterRemoveSceneCursor(scene) (name proposed): the scene's couch cursor taken out of any shop its player
// uses (its marks undone, the shop left, the service freed), its player's synced flag cleared and the cursor removed
// from the scene.
void cursorCookieCutterRemoveSceneCursor(app::appScene_s* scene) {
  if (scene == nullptr) {
    return;
  }
  cursorMain_s* cursors = util::SceneCursors(scene);
  if (cursors == nullptr) {
    return;
  }
  cursorInst_s* cursor = cursors->couch;
  if (cursor == nullptr) {
    return;
  }
  const int8_t key = cursor->sessionKey;
  const uint8_t user = static_cast<uint8_t>(cursor->playerKey);
  const int8_t* keys = player::playerMainGetKeys();
  for (uint32_t player = 0; player < kPlayerKeys; ++player) {
    if (keys[player] != key) {
      continue;
    }
    if (player != kPlayerNotAShop) {
      cursorMarkerShopUndoAll(cursor->marker, cursor->target->info.avatar);
      cursorMarkerShopExit(cursor->marker, 0);
      support::supportPinataServiceSetServiceInUse(player, player, kServiceNone);
    }
    break;
  }
  player::playerInst_s* owner = player::playerInstGetFromKey(user);
  if (owner != nullptr) {
    owner->syncedFlag = 0;
  }
  scene::sceneControlRemoveInst(&cursor->base);
}
DETIP_NATIVE(sub_822C3F80, cursorCookieCutterRemoveSceneCursor);

// cursorCookieCutterInit(cursor): the cutter's state cleared (with the word after it); a couch cursor also gets its
// state from its parameters, its cells and its two assets.
void cursorCookieCutterInit(cursorInst_s* cursor) {
  cursor->cutterCellsLeft = 0;
  cursor->cutterState = 0;
  cursor->playerSlot = 0;
  if (cursor->couch == 0) {
    cursor->cutterCells = nullptr;
    cursor->cutterOutlineData = nullptr;
    return;
  }
  const cursorCookieCutterParams_s* params = CookieCutterParamsOf(cursor);
  cursor->cutterState = static_cast<int32_t>(cursor->params.playerSlot);
  cursor->cutterCells = gl::glMemAllocCleared(static_cast<uint32_t>(params->cellCount) * static_cast<uint32_t>(sizeof(cursorCookieCutterCell_s)));
  cursor->cutterShapeData = asset::assetManOpen(params->shapeAid);
  cursor->cutterOutlineData = asset::assetManOpen(params->outlineAid);
}
DETIP_NATIVE(sub_822C47A0, cursorCookieCutterInit);

namespace {

// Marker modes whose wedges keep the fixed alpha.
bool FixedAlphaMode(int32_t mode) {
  return mode == 4 || mode == 13 || mode == 14 || mode == 19;
}

// The marker's wedge avatars that show the cells' colours: the first while more than half the cells are left to land,
// else the second.
constexpr uint32_t kWedgeFirstHalf = 0;
constexpr uint32_t kWedgeSecondHalf = 1;

// A packed RGBA colour as a colour's bytes, and back.
ml::mlColour_s Unpack(uint32_t word) {
  return {static_cast<uint8_t>(word >> 24), static_cast<uint8_t>(word >> 16), static_cast<uint8_t>(word >> 8), static_cast<uint8_t>(word)};
}

// The cookie cutter's shape asset: a player's cursor appearance, its words the cells' colours.
const cursorAppearanceAsset_s* CellColours(const cursorInst_s* cursor) {
  return static_cast<const cursorAppearanceAsset_s*>(cursor->cutterShapeData.get());
}

}  // namespace

// cursorCookieCutterUpdateCellColour(cursor) (name proposed): the current cell's colour blended by how far through the
// cells the cutter is (the first half from one table, the second from the other) and stored with its alpha in the
// marker's wedge for that half.
void cursorCookieCutterUpdateCellColour(cursorInst_s* cursor) {
  const cursorCookieCutterParams_s* params = CookieCutterParamsOf(cursor);
  const float cells = static_cast<float>(params->cellCount);
  const float progress = static_cast<float>(cursor->cutterCellsLeft);
  float left = 1.0f - progress / cells;
  const uint32_t cell = static_cast<uint32_t>(cursor->cutterState);
  const bool firstHalf = left > 0.5f;
  uint32_t colour = 0;
  if (firstHalf) {
    colour = CellColours(cursor)->Word(cell);
    left -= 0.5f;
  } else {
    colour = CellColours(cursor)->Word(cell + kCursorCookieCutterHalfColours);
  }
  const uint32_t blended = ml::mlColourBlendPacked(colour, params->blendColour, left * 2.0f);
  cursorMarker_s* marker = cursor->marker;
  const bool fixedMode = FixedAlphaMode(cursorMarkerGetMode(marker));
  entity::entityAvatarPinataCursorInst_s* set = entity::CursorAvatarOf(cursorMarkerGetWedge(marker, firstHalf ? kWedgeFirstHalf : kWedgeSecondHalf));
  entity::entityAvatarPinataCursorWedge_s& wedge = set->wedges[cell];
  wedge.target.colour = Unpack(blended);
  float alpha = 0.0f;
  if (!fixedMode && set->target.inst == nullptr) {
    // The alpha byte over 255 in whole numbers: 1 only for a full alpha, then held in [least, 1] with fsel.
    const float whole = static_cast<float>(static_cast<int32_t>(wedge.target.colour.a) / 255);
    const float least = set->alpha.min;
    alpha = std::min(std::max(least, whole), 1.0f);
  } else {
    alpha = set->alpha.max;
  }
  wedge.target.alpha = alpha;
  wedge.current.colour = Unpack(blended);
  wedge.current.alpha = alpha;
}
DETIP_NATIVE(sub_822C4EA0, cursorCookieCutterUpdateCellColour);

namespace {

// The blend a new shape starts at.
constexpr float kShapeBlendStart = 0.5f;  // 0x820CC70C

// The shape assets by the cutter's shape (128 byte names at 0x820E8A18): the cursor shapes first, then the cookie
// cutter textures the table runs on into.
constexpr const char* kShapeAids[] = {
    "aid_misc_pinata_cursor_shape_circle",
    "aid_misc_pinata_cursor_shape_square",
    "aid_misc_pinata_cursor_shape_triangle",
    "aid_texture_pinata_ui_cookiecutter_circle",
    "aid_texture_pinata_ui_cookiecutter_square",
    "aid_texture_pinata_ui_cookiecutter_triangle",
};

// The entries of kShapeAids that are shape assets (the rest are textures).
constexpr uint32_t kShapeAssets = 3;

// The default origin of a point in the shape (0x820EB760).
constexpr ml::mlVec kDefaultOrigin{0.0f, 0.0f, 0.0f};

}  // namespace

// cursorCookieCutterSetShape(cutter, shape): the cutter takes the shape (when not blending): its area becomes the
// previous one, the area is rebuilt from the shape asset's vertices (and turned by the cutter's yaw), the turned copy
// kept without spades and the blend started at 0.5.
void cursorCookieCutterSetShape(cursorCookieCutter_s* cutter, uint32_t shape) {
  if (!(cutter->blend == 0.0f)) {
    return;
  }
  cutter->blend = kShapeBlendStart;
  cutter->previousArea = cutter->area;
  cutter->area = cursorCookieCutterArea_s{};
  cutter->shape = shape;
  if (shape == 0) {
    return;
  }
  cursorArea_s* area = &cutter->area.area;
  cursorAreaClear(area);
  // The table's texture entries (3 on) were read as shape records on the console too; natively they give no vertices.
  const void* asset = asset::assetManOpen(kShapeAids[shape]);
  if (shape < kShapeAssets) {
    for (const cursorCookieCutterShapeRecord_s& record : static_cast<const cursorCookieCutterShape_s*>(asset)->records) {
      if (record.kind != kCursorCookieCutterRecordVertex) {
        continue;
      }
      ml::mlVec vertex{record.x, 0.0f, record.z};
      cursorAreaPushVertex(area, &vertex, 0.0f);
    }
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
  cursorArea_s* turned = &cutter->area.turned;
  if (area->count == 0) {
    cursorAreaClear(turned);
  } else {
    *turned = *area;
    if (area->showsSpades != 0) {
      turned->showsSpades = 0;
      for (uint32_t index = 0; index < turned->count; ++index) {
        turned->vertices[index].yaw = 0.0f;
        turned->vertices[index].spade = nullptr;
      }
    }
  }
  meCacheAreaData(&cutter->area);
  const float yaw = cutter->yaw;
  if (!(yaw == 0.0f)) {
    meRotateAreaForGivenYaw(&cutter->area, yaw);
  }
}
DETIP_NATIVE(sub_822C3328, cursorCookieCutterSetShape);

// cursorCookieCutterGetPointInShape(cutter, share, scale, origin, out, outYaw): the point a share of the way round the
// cutter's shape and its facing. While the cutter blends from its previous shape to its current one, the point and
// facing on each are mixed (the previous one's weighted by twice the blend, the turn between the facings wrapped
// first). A null origin is the default one. The original takes two more arguments it only passes on to a function
// that does not read them; they are left out.
void cursorCookieCutterGetPointInShape(cursorCookieCutter_s* cutter, float share, float scale, const ml::mlVec* origin, ml::mlVec* out, float* outYaw) {
  const ml::mlVec* from = origin != nullptr ? origin : &kDefaultOrigin;
  if (cutter->blend == 0.0f) {
    meGetPointFromArea(cutter, from, out, outYaw, 1, share, scale);
    return;
  }
  ml::mlVec currentPoint;
  float currentYaw = 0.0f;
  ml::mlVec previousPoint;
  float previousYaw = 0.0f;
  meGetPointFromArea(cutter, from, &currentPoint, &currentYaw, 1, share, scale);
  meGetPointFromArea(cutter, from, &previousPoint, &previousYaw, 0, share, scale);
  const float yawPrevious = previousYaw;
  const float weight = cutter->blend * 2.0f;
  const float turns = (currentYaw - yawPrevious) * ml::kInverseTwoPi;
  const float rest = 1.0f - weight;
  const float previousX = previousPoint.x * weight;
  const float previousZ = previousPoint.z * weight;
  const float currentY = currentPoint.y * rest;
  *out = {previousX + currentPoint.x * rest, currentY + previousPoint.y * weight, previousZ + currentPoint.z * rest};
  const float turn = WrapTurnsAboutZero(turns);
  *outYaw = WrapTurns((yawPrevious + turn * weight) * ml::kInverseTwoPi);
}
DETIP_NATIVE(sub_822C34F0, cursorCookieCutterGetPointInShape);

// cursorCookieCutterTick(cutter, turn) (name proposed): the cutter's blend counted down by the scene's time scale (none
// while it is paused) and kept at zero or more; when asked, its two areas turned to the main camera's yaw once it
// changes.
void cursorCookieCutterTick(cursorCookieCutter_s* cutter, uint32_t turn) {
  const float timer = cutter->blend;
  if (!(timer == 0.0f)) {
    const app::appScene_s* scene = cutter->cursor->base.scene;
    float step = 0.0f;
    if (!(scene->timer.pauseTimer > 0.0f)) {
      step = scene->timer.scale * app::appGetDeltaTick();
    }
    const float left = timer - step;
    cutter->blend = left;
    if (left < 0.0f) {
      cutter->blend = 0.0f;
    }
  }
  if (turn == 0) {
    return;
  }
  const ml::mlVec direction = cam::camMainGetWorkspace()->dirVec;
  float yaw = 0.0f;
  ml::mlVecGetYaw(&direction, &yaw);
  if (yaw == cutter->yaw) {
    return;
  }
  cutter->yaw = yaw;
  meRotateAreaForGivenYaw(&cutter->previousArea, yaw);
  meRotateAreaForGivenYaw(&cutter->area, yaw);
}
DETIP_NATIVE(sub_822C3240, cursorCookieCutterTick);

namespace {

// The cutter's states: 8 after the last, which ticks as the last (7).
constexpr int32_t kStateDone = 8;
constexpr int32_t kStateLast = 7;

// A random time drawn from a range: the offset plus the spread from it to the end times a random share, plus the least.
float RandomTime(const cursorCookieCutterTimeRange_s& range) {
  const float offset = range.offset;
  const float spread = range.end - offset;
  const float unit = ml::RandomUnit();
  return range.least + spread * unit + offset;
}

// A cell moved to its next kind with a random time from the range, starting from where it is.
void StartCellPhase(cursorCookieCutterCell_s* cell, uint32_t kind, const cursorCookieCutterTimeRange_s& range) {
  cell->kind = kind;
  const float time = RandomTime(range);
  cell->time = time;
  cell->left = time;
  cell->start = cell->pos;
}

}  // namespace

// cursorCookieCutterTickCells(cursor, dt) (stage 1 cursorCookieCutterTick, named apart from the cutter's own tick): the
// cutter's cells moved on by dt toward the position of the marker's wedge for the cutter's state (from its second wedge
// while more than half the cells are left to land, else its first). A cell whose time runs out moves to its next kind
// with a random time (rising to flying, flying to landing); a landed cell is counted off, its colour updated, and the
// last one steps the cutter's state.
void cursorCookieCutterTickCells(cursorInst_s* cursor, float dt) {
  if (cursor->cutterCells == nullptr || !(dt > 0.0f)) {
    return;
  }
  int32_t state = cursor->cutterState;
  const cursorCookieCutterParams_s* params = CookieCutterParamsOf(cursor);
  if (state == kStateDone) {
    state = kStateLast;
  }
  const int32_t count = params->cellCount;
  const int32_t left = cursor->cutterCellsLeft;
  cursorMarker_s* marker = cursor->marker;
  const float ratio = static_cast<float>(left) / static_cast<float>(count);
  avatar::avatarInst_s* set = ratio > 0.5f ? cursorMarkerGetWedge(marker, kWedgeSecondHalf) : cursorMarkerGetWedge(marker, kWedgeFirstHalf);
  const ml::mlVec goal = entity::CursorAvatarOf(set)->wedges[state].pos;
  if (!(count > 0)) {
    return;
  }
  auto* cells = static_cast<cursorCookieCutterCell_s*>(cursor->cutterCells.get());
  for (int32_t index = 0; index < params->cellCount; ++index) {
    cursorCookieCutterCell_s* cell = &cells[index];
    const uint32_t kind = cell->kind;
    if (kind == kCursorCookieCutterCellNone) {
      continue;
    }
    const float timeLeft = cell->left - dt;
    cell->left = timeLeft;
    if (!(timeLeft < 0.0f)) {
      cursorCookieCutter_meTickSparkle(cursor, params, cell, &goal);
      continue;
    }
    if (kind == kCursorCookieCutterCellRising) {
      StartCellPhase(cell, kCursorCookieCutterCellFlying, params->flyingTime);
    } else if (kind == kCursorCookieCutterCellFlying) {
      StartCellPhase(cell, kCursorCookieCutterCellLanding, params->landingTime);
    } else if (kind == kCursorCookieCutterCellLanding) {
      --cursor->cutterCellsLeft;
      cell->time = 0.0f;
      cell->kind = kCursorCookieCutterCellNone;
      cell->left = 0.0f;
      if (cursor->cutterState != kStateDone) {
        cursorCookieCutterUpdateCellColour(cursor);
      }
      if (cursor->cutterCellsLeft == 0) {
        cursorCookieCutterStepState(cursor, 1);
      }
    }
  }
}
DETIP_NATIVE(sub_822C4830, cursorCookieCutterTickCells);

namespace {

// The range the flying hop's eased share maps from.
constexpr float kHopRange = 2.0f;  // 0x820E6F80
constexpr uint32_t kSplineKeys = kCursorCookieCutterSplineKeys;

}  // namespace

// cursorCookieCutter_meTickSparkle(cursor, params, cell, goal): a cell moved along its kind's path. A rising cell climbs
// out from where it started along its yaw (reach and lift eased by the rising spline). A flying cell eases toward the
// goal (its height on a hop from the flying spline) and lands, with a new random time, once within the params'
// closeness of it. A landing cell eases from where it started onto the goal. The original is also handed the tick's
// step, which it does not read.
void cursorCookieCutter_meTickSparkle(cursorInst_s* cursor, const cursorCookieCutterParams_s* params, cursorCookieCutterCell_s* cell, const ml::mlVec* goal) {
  const uint32_t kind = cell->kind;
  if (kind == kCursorCookieCutterCellRising) {
    const float done = 1.0f - cell->left / cell->time;
    const float eased = ml::mlSplineCatmullRom(kSplineKeys, done, params->risingKeys, 0);
    ml::mlVec offset{};
    ml::mlVecMeAddYawDist(&offset, cell->yaw, eased * cell->reach);
    offset.y += cell->lift * done;
    cell->pos = cell->start + offset;
    return;
  }
  if (kind == kCursorCookieCutterCellFlying) {
    const float distance = DistanceXZ(*goal, cell->pos);
    if (params->flightClose > distance) {
      // The landing time is the cursor's own copy of the parameters, which params points at.
      StartCellPhase(cell, kCursorCookieCutterCellLanding, CookieCutterParamsOf(cursor)->landingTime);
      return;
    }
    const float share = 1.0f - cell->left / cell->time;
    const float remaining = 1.0f - share;
    const float hop = params->flightReach * share;
    const float eased = ml::mlSplineCatmullRom(kSplineKeys, remaining, params->flyingKeys, 0);
    const float height = ml::mlMap(eased, 0.0f, kHopRange, -hop, hop);
    cell->pos = Lerp(cell->start, *goal, share);
    cell->pos.y = cell->start.y + height;
    return;
  }
  if (kind == kCursorCookieCutterCellLanding) {
    const float share = cell->left / cell->time;
    const float eased = ml::mlSplineCatmullRom(kSplineKeys, 1.0f - share, params->landingKeys, 0);
    cell->pos = Lerp(cell->start, *goal, eased);
  }
}
DETIP_NATIVE(sub_822C4BC8, cursorCookieCutter_meTickSparkle);

// ---------------------------------------------------------------------------------------------------------------------
// Couch social (the retail link order puts these among the cookie cutter's functions)
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The running session (key 0) and the user the ui system gives the controller.
constexpr uint32_t kRunningSession = 0;

// The session states in which no join request is sent: ending, ended and gone.
constexpr int32_t kSessionEnding = 5;
constexpr int32_t kSessionEnded = 6;
constexpr int32_t kSessionGone = 7;

// The main cursor's player activity that lets a second cursor join while it is busy.
constexpr int32_t kActivityIdle = 3;

// The join request sent to the host (message 58 of kind 4): 0, then 1, the live session's kind, the NAT type, the
// user's xuid, the gamertag (16 wide characters), the user, a free slot, 0 and 1, and the title's address. Packed, as
// the guest builds it in its frame; the rest of the frame is left as it was (cleared here).
constexpr uint32_t kMsgJoinRequest = 58;
constexpr uint32_t kJoinRequestKind = 4;
constexpr uint32_t kGamertagChars = 16;

#pragma pack(push, 1)
struct JoinRequest_s {
  uint8_t unknown_00;                   // +0x00 0
  uint32_t unknown_01;                  // +0x01 1
  uint32_t kind;                        // +0x05
  int32_t natType;                      // +0x09
  uint64_t xuid;                        // +0x0D
  uint8_t unknown_15;                   // +0x15
  char16_t gamertag[kGamertagChars];    // +0x16
  uint32_t user;                        // +0x36
  int32_t slot;                         // +0x3A
  uint32_t unknown_3E;                  // +0x3E 0
  uint32_t unknown_42;                  // +0x42 1
  uint8_t unknown_46[4];                // +0x46
  platform::online::XnAddr_s address;   // +0x4A
};
#pragma pack(pop)

static_assert(sizeof(JoinRequest_s) == 110 && offsetof(JoinRequest_s, gamertag) == 22 && offsetof(JoinRequest_s, address) == 74);

// wcsncpy_s(dst, 16, src, 15) as the request fills its gamertag: at most 15 characters, then the end.
void CopyGamertag(char16_t* dst, const char16_t* src) {
  uint32_t index = 0;
  while (index < kGamertagChars - 1 && src[index] != u'\0') {
    dst[index] = src[index];
    ++index;
  }
  dst[index] = u'\0';
}

// The box's title address, asked for until it is found.
void WaitForTitleAddress(platform::online::XnAddr_s* address) {
  while (platform::online::GetTitleXnAddr(address) == 0) {
  }
}

}  // namespace

// cursorCouchSocialAskHost(user) (name proposed): unless the running session is ending, the host sent a request to let
// the user join on this console (the user's xuid, gamertag, a free slot and the title's address).
void cursorCouchSocialAskHost(uint32_t user) {
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kRunningSession);
  const int32_t state = live::liveSessionInstGetState(session);
  if (state == kSessionEnding || state == kSessionGone || state == kSessionEnded) {
    return;
  }
  JoinRequest_s request{};
  request.unknown_00 = 0;
  live::liveMsgAddress_s* address = live::liveSessionInstGetHostAddress(session);
  const uint32_t kind = game::gameLiveSessionGetKind(game::gameLiveSessionGet(0));
  request.unknown_01 = 1;
  request.kind = kind;
  request.natType = live::liveSessionGetNatType();
  request.user = user;
  request.slot = live::liveSessionGroupFindFreeSlotId(live::liveSessionInstGetMembers(session));
  request.unknown_3E = 0;
  request.unknown_42 = 1;
  const uint32_t local = ui::uiSystemInstGetUserIndex();
  request.xuid = live::liveUserGroupGetXuid(local);
  char16_t gamertag[kGamertagChars];
  CopyGamertag(gamertag, live::liveUserGroupGetName(local));
  for (uint32_t index = 0; index < kGamertagChars; ++index) {
    request.gamertag[index] = gamertag[index];
  }
  platform::online::XnAddr_s title;
  WaitForTitleAddress(&title);
  request.address = title;
  live::liveMsgsOutboxSendEx(0, 0, 1, kMsgJoinRequest, kJoinRequestKind, &request, nullptr, 0, address, 0, 1, 0, 0);
}
DETIP_NATIVE(sub_822C3B68, cursorCouchSocialAskHost);

// cursorCouchSocialCanJoin(scene, invited) (name proposed): 0 when a second player's cursor may join the scene, else why
// not: the tutorial holding the game frozen, a couch cursor already there, joining not allowed (unless invited), no
// main cursor, or the main cursor busy while its player does something.
int32_t cursorCouchSocialCanJoin(app::appScene_s* scene, uint32_t invited) {
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0 && ui::uiTutorialGetReleased() == 0) {
    return kCouchSocialJoinNotAccepted;
  }
  cursorMain_s* cursors = util::SceneCursors(scene);
  if (scene != nullptr && cursors != nullptr && cursors->couch != nullptr) {
    return kCouchSocialAlreadyJoined;
  }
  if (ui::uiGameCanDoCreateSecondCursor() == 0 && invited == 0) {
    return kCouchSocialJoinNotAllowed;
  }
  if (scene == nullptr || cursors == nullptr) {
    return kCouchSocialNoMainCursor;
  }
  cursorInst_s* main = cursors->main;
  if (main == nullptr) {
    return kCouchSocialNoMainCursor;
  }
  if (main->busyCount != 0 && support::supportPinataMsg_Send_QueryPlayerActivity() != kActivityIdle) {
    return kCouchSocialMainBusy;
  }
  return 0;
}
DETIP_NATIVE(sub_822C4158, cursorCouchSocialCanJoin);

namespace {

// The member kind and key a new player joins the session's group with.
constexpr uint32_t kAnyKey = 0xFFFFFFFFu;
constexpr uint32_t kMemberKind = 2;

}  // namespace

// cursorCouchSocialAddToSession(user) (name proposed): the controller's local user added to the running session's group
// in a free slot (private unless the session has public places, or a live session of kind 1 that this box does not
// host), once the title's network address is ready. Returns the add's result, 1 when no session runs.
uint32_t cursorCouchSocialAddToSession(uint32_t user) {
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kRunningSession);
  if (session == nullptr) {
    return 1;
  }
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
  const int32_t slot = live::liveSessionGroupFindFreeSlotId(members);
  uint32_t isPrivate = 0;
  bool checkPublic = true;
  if (live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
    checkPublic = static_cast<int32_t>(game::gameLiveSessionGetKind(game::gameLiveSessionGet(0))) == 1;
  }
  if (checkPublic && live::liveSessionInstGetPublicPlaces(session) == 0) {
    isPrivate = 1;
  }
  const uint32_t local = ui::uiSystemInstGetUserIndex();
  const char16_t* gamertag = live::liveUserGroupGetName(local);
  const uint64_t xuid = live::liveUserGroupGetXuid(local);
  platform::online::XnAddr_s title;
  WaitForTitleAddress(&title);
  return live::liveSessionGroupAdd(reinterpret_cast<live::liveSessionGroup_s*>(members), kAnyKey, kMemberKind, &xuid, gamertag, user, static_cast<uint32_t>(slot), &title, 0, 0, isPrivate, nullptr, 0);
}
DETIP_NATIVE(sub_822C4048, cursorCouchSocialAddToSession);

namespace {

// The tool the new cursor keeps from the main cursor's parameters, and the player slot that takes the main cursor's.
constexpr uint32_t kToolKeep = 8;
constexpr int32_t kPlayerSlotOfMain = -1;

// The controls a couch cursor gets: the advanced or basic couch scheme as its player's profile says (its word at +12,
// 1 for basic), or the basic couch one without a player.
constexpr uint32_t kCouchControlsNoPlayer = kCursorControlsBasicCouch;

// The message the other boxes of a running session are told a cursor joined by (60, kind 6, to the session's game key),
// and the session states it is sent in (starting, running, ending).
constexpr uint32_t kMsgCursorJoined = 60;
constexpr uint32_t kMsgCursorJoinedKind = 6;
constexpr uint32_t kSessionKeyGame = 101;

// The player stat a couch join sets.
constexpr uint32_t kStatCouchJoined = 9296;

bool SessionSends(int32_t state) {
  return state == 2 || state == 4 || state == 3;
}

}  // namespace

// cursorInstCreateForJoiningPlayer(scene, user, key, playerSlot, tool, toolSub, userData, invited, toExit, toEntrance)
// (stage 1 cursorCouchSocialSpawnCursor): a second player's cursor made from the scene's main cursor's parameters
// (once the couch allows the join): a couch cursor of the user, in the main cursor's player slot unless one is given,
// opening the tool given (8 keeps the main cursor's), the main cursor's controls set by whether its player's profile
// asks for the basic couch scheme, placed at the sub garden's exit, and the other boxes of a running session told
// (message 60). Returns the cursor, or null.
cursorInst_s* cursorInstCreateForJoiningPlayer(app::appScene_s* scene, uint8_t user, uint8_t key, uint32_t playerSlot, uint32_t tool, uint32_t toolSub, uint32_t userData, uint32_t invited, uint32_t toExit, uint32_t toEntrance) {
  if (cursorCouchSocialCanJoin(scene, invited) < 0) {
    return nullptr;
  }
  cursorInst_s* host = nullptr;
  if (scene != nullptr) {
    cursorMain_s* cursors = util::SceneCursors(scene);
    if (cursors != nullptr) {
      host = cursors->main;
    }
  }
  cursorParams_s params = host->params;
  params.base.__objParameters.scene = scene;
  params.inGarden = (toExit != 0 || toEntrance != 0) ? 1u : 0u;
  params.user = static_cast<int8_t>(user);
  params.userData = static_cast<int32_t>(userData);
  params.couch = 1;
  params.playerSlot = static_cast<int32_t>(playerSlot) == kPlayerSlotOfMain ? static_cast<uint32_t>(host->playerSlot) : playerSlot;
  if (tool != kToolKeep) {
    params.defaultTool = tool;
    params.defaultToolSub = toolSub;
  }
  player::playerInst_s* owner = player::playerInstGetFromKey(static_cast<uint8_t>(host->sessionKey));
  uint32_t controls = kCouchControlsNoPlayer;
  if (owner != nullptr) {
    controls = (owner->profile->unknown_0C - 1 == 0 ? 1u : 0u) + kCursorControlsAdvancedCouch;
  }
  cursorControlsSetType(host->controls, controls);
  auto* cursor = reinterpret_cast<cursorInst_s*>(obj::objFactoryNewInstX(&params.base.__objParameters));
  if (cursor == nullptr) {
    return nullptr;
  }
  cursor->playerKey = host->sessionKey;
  cursorInstSetOwner(cursor, scene, key);
  cursorInstInitParts(cursor, scene);
  ml::mlVec pos;
  support::meGetSubGardenExitPos(host, &pos, toExit, toEntrance);
  cursor->position = pos;
  cursor->destination = pos;
  if (owner != nullptr) {
    owner->syncedFlag = 1;
  }
  if (live::liveSessionInstIsHosting(0) != 0) {
    live::liveSessionInst_s* session = live::liveSessionsGetByKey(kRunningSession);
    if (session != nullptr && SessionSends(live::liveSessionInstGetState(session))) {
      const int32_t count = live::liveSessionInstGetMemberCount(session);
      live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
      for (int32_t index = 0; index < count; ++index) {
        const uint8_t member = live::liveSessionInstGetMemberKey(session, index);
        live::liveSessionUser_s* memberUser = live::liveSessionGroupGetUser(members, static_cast<int8_t>(member));
        if (memberUser == nullptr || (*live::liveSessionUserGetFlags(memberUser) & 1u) == 0) {
          continue;
        }
        auto* address = reinterpret_cast<live::liveMsgAddress_s*>(live::liveSessionGroupGetAddress(members, member));  // the outbox's view of the address
        if (address != nullptr) {
          live::liveMsgsOutboxSendEx(0, kSessionKeyGame, 1, kMsgCursorJoined, kMsgCursorJoinedKind, nullptr, nullptr, 0, address, 0, 1, 0, 0);
        }
      }
    }
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatCouchJoined);
  return cursor;
}
DETIP_NATIVE(sub_822C3CD8, cursorInstCreateForJoiningPlayer);

// ---------------------------------------------------------------------------------------------------------------------
// The cursor's locks
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The locks each mask bit tests, as cursorLocks_s members.
using LockField = int32_t cursorLocks_s::*;

constexpr LockField kMask1Locks[] = {&cursorLocks_s::feed, &cursorLocks_s::talk, &cursorLocks_s::watch, &cursorLocks_s::position, &cursorLocks_s::menu, &cursorLocks_s::hijack, &cursorLocks_s::locked, &cursorLocks_s::unpacking, &cursorLocks_s::unknown_373C, &cursorLocks_s::unknown_3738, &cursorLocks_s::unknown_372C, &cursorLocks_s::unknown_3730, &cursorLocks_s::unknown_3734, &cursorLocks_s::unknown_3740, &cursorLocks_s::screen, &cursorLocks_s::unknown_3764, &cursorLocks_s::wateredAnimal, &cursorLocks_s::animal, &cursorLocks_s::unknown_3784, &cursorLocks_s::bag};
constexpr LockField kMask2Locks[] = {&cursorLocks_s::menu, &cursorLocks_s::locked, &cursorLocks_s::targetTalk, &cursorLocks_s::unknown_3788, &cursorLocks_s::unknown_373C, &cursorLocks_s::unknown_3738};
constexpr LockField kMask10Locks[] = {&cursorLocks_s::menu, &cursorLocks_s::unknown_372C, &cursorLocks_s::unknown_3788, &cursorLocks_s::unknown_3792};
constexpr LockField kMask20Locks[] = {&cursorLocks_s::talk, &cursorLocks_s::watch, &cursorLocks_s::position, &cursorLocks_s::camera, &cursorLocks_s::hijack, &cursorLocks_s::unknown_3730, &cursorLocks_s::cameraLock};
constexpr LockField kMask40Locks[] = {&cursorLocks_s::talk, &cursorLocks_s::watch, &cursorLocks_s::camera, &cursorLocks_s::hijack, &cursorLocks_s::unknown_3730, &cursorLocks_s::cameraLock};
constexpr LockField kMask80Locks[] = {&cursorLocks_s::talk, &cursorLocks_s::watch, &cursorLocks_s::camera, &cursorLocks_s::hijack, &cursorLocks_s::unknown_3730};
constexpr LockField kMask200Locks[] = {&cursorLocks_s::unknown_373C, &cursorLocks_s::unknown_3738, &cursorLocks_s::unknown_372C, &cursorLocks_s::unknown_3730, &cursorLocks_s::hijack};
constexpr LockField kMask400Locks[] = {&cursorLocks_s::unknown_3730, &cursorLocks_s::unknown_3828};
constexpr LockField kMask1000Locks[] = {&cursorLocks_s::unknown_373C, &cursorLocks_s::unknown_3738, &cursorLocks_s::unknown_3730, &cursorLocks_s::unknown_372C, &cursorLocks_s::unknown_3734};

template <size_t N>
bool AnyLockSet(const cursorInst_s* cursor, const LockField (&locks)[N]) {
  for (const LockField lock : locks) {
    if (cursor->locks.*lock != 0) {
      return true;
    }
  }
  return false;
}

// Neither the cursor nor its partner (when it has one) is busy.
bool PartnerIdle(cursorInst_s* cursor) {
  cursorInst_s* partner = cursorInstGetPartnerCursor(cursor);
  if (cursor->locks.busy != 0) {
    return false;
  }
  return partner == nullptr || partner->locks.busy == 0;
}

// The counts of the ui game's can do set in use that lock the cursor: its holds (+0), its couch hold (+20, unless
// forced at +72), and two more holds (+152, +220).
constexpr uint32_t kCanDoHold = 0;
constexpr uint32_t kCanDoCouch = 20;
constexpr uint32_t kCanDoForced = 72;
constexpr uint32_t kCanDoHoldB = 152;
constexpr uint32_t kCanDoHoldC = 220;

int32_t CanDo(uint32_t offset) {
  return *ui::uiGameCanDoGetCount(ui::uiGameCanDoGetCurrentSet(), offset);
}

}  // namespace

// cursorInstLocksIsLockSet(cursor, mask) (stage 1 rex_cursorInstLocksIsLockSet): whether any lock the mask's bits name
// holds the cursor: nonzero (1, or the lock word itself for the single lock bits 4, 0x400 and 0x800) when one does, else
// the cursor's own lock mask and the mask. Some bits also count the ui game's can do set while the cursor and its
// partner are idle.
uint32_t cursorInstLocksIsLockSet(cursorInst_s* cursor, uint32_t mask) {
  if ((mask & 0x1u) != 0) {
    if (AnyLockSet(cursor, kMask1Locks)) {
      return 1;
    }
    if (PartnerIdle(cursor)) {
      if (CanDo(kCanDoCouch) > 0 && CanDo(kCanDoForced) == 0) {
        return 1;
      }
      if (CanDo(kCanDoHoldC) > 0) {
        return 1;
      }
    }
  }
  if ((mask & 0x2u) != 0) {
    if (AnyLockSet(cursor, kMask2Locks)) {
      return 1;
    }
    if (PartnerIdle(cursor) && CanDo(kCanDoHoldC) > 0) {
      return 1;
    }
  }
  if ((mask & 0x4u) != 0) {
    if (const int32_t lock = cursor->locks.position; lock != 0) {
      return static_cast<uint32_t>(lock);
    }
  }
  if ((mask & 0x10u) != 0) {
    if (AnyLockSet(cursor, kMask10Locks)) {
      return 1;
    }
    if (PartnerIdle(cursor) && CanDo(kCanDoHoldC) > 0) {
      return 1;
    }
  }
  if ((mask & 0x20u) != 0 && AnyLockSet(cursor, kMask20Locks)) {
    return 1;
  }
  if ((mask & 0x40u) != 0 && AnyLockSet(cursor, kMask40Locks)) {
    return 1;
  }
  if ((mask & 0x80u) != 0 && AnyLockSet(cursor, kMask80Locks)) {
    return 1;
  }
  if ((mask & 0x200u) != 0 && AnyLockSet(cursor, kMask200Locks)) {
    return 1;
  }
  if ((mask & 0x400u) != 0) {
    if (AnyLockSet(cursor, kMask400Locks)) {
      return 1;
    }
    cursorInst_s* partner = cursorInstGetPartnerCursor(cursor);
    const bool idle = cursor->locks.busy == 0 && (partner == nullptr || partner->locks.busy == 0);
    if (idle) {
      if (CanDo(kCanDoCouch) > 0 && CanDo(kCanDoForced) == 0) {
        return 1;
      }
      if (CanDo(kCanDoHoldB) > 0 || CanDo(kCanDoHoldC) > 0) {
        return 1;
      }
    }
    if (CanDo(kCanDoHold) == 0) {
      if (const int32_t lock = cursor->locks.hijack; lock != 0) {
        return static_cast<uint32_t>(lock);
      }
    }
  }
  if ((mask & 0x800u) != 0) {
    if (const int32_t lock = cursor->locks.unknown_3728; lock != 0) {
      return static_cast<uint32_t>(lock);
    }
  }
  if ((mask & 0x1000u) != 0 && AnyLockSet(cursor, kMask1000Locks)) {
    return 1;
  }
  return cursor->lockMask & mask;
}
DETIP_NATIVE(sub_822C4260, cursorInstLocksIsLockSet);

}  // namespace detip::native::cursor
