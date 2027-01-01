// cursor_inst_move, native: placing and moving the cursor instance (stage 1 game/cursor/cursor_inst.cpp, its second
// part): the cursor placed and turned, its movement each tick, the step toward its destination (kept clear of the
// partner cursor in a couch game), the destination worked out from the sticks and the target, the frontend cursor
// stepped between the menu's items, the bundles of its levelled tools, and its menus.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/app/app.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/modding/avatars/interact.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_avatar.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// The lowest the cursor is put on the surface (0x821611BC).
constexpr float kSurfaceFloor = std::bit_cast<float>(0xC0400000u);  // -3

// The most the movement time counts to (0x8210AA00).
constexpr float kMovementTimeCap = std::bit_cast<float>(0x497423FEu);

// The marker's help mode in which the cursor takes the larger interact radius (talking).
constexpr int32_t kHelpModeTalking = 3;

// The levelled tools' bundle units (by tool kind; meLoadLevelBasedToolBundle loads kinds 1 to 3 by the profile's spade
// levels and kinds 0 and 4 by its tool levels) and the tag each level's stats come from: unit 2 by the second spade
// level from 1133, unit 3 by the third from 1155, and unit 4 by the tool level of kind 5 from 2206.
constexpr uint32_t kBundleSecondSpadeLevel = 2;
constexpr uint32_t kBundleThirdSpadeLevel = 3;
constexpr uint32_t kBundleToolLevel = 4;
constexpr int32_t kAllBundles = 5;
constexpr uint32_t kTagSecondSpadeLevel = 1133;
constexpr uint32_t kTagThirdSpadeLevel = 1155;
constexpr uint32_t kTagToolLevel = 2206;
constexpr uint32_t kToolLevelKind = 5;

// The menus: the info lock that keeps the main cursor from pausing, the back button, the info buttons, the info scene
// and the pause mode the back button asks for.
constexpr uint32_t kLockInfo = 1024;
constexpr uint32_t kButtonBack = 0x10;
constexpr uint32_t kButtonsInfo = 0x300;
constexpr uint32_t kInfoScene = 6;
constexpr int32_t kPausePaused = 2;
constexpr uint32_t kNoUser = 0xFFFFFFFFu;

// The locks the movement tests: the stick held (1), the suck kept off while the stick is still (2), the suck on (4) and
// the target kept (4096).
constexpr uint32_t kLockMove = 1;
constexpr uint32_t kLockSnap = 2;
constexpr uint32_t kLockHold = 4;
constexpr uint32_t kLockTargetKeep = 4096;

// The marker modes in which what it carries is no target (picked up, crate).
constexpr int32_t kMarkerModePickedUp = 12;
constexpr int32_t kMarkerModeCrate = 14;

// The marker's shop modes, which a dragged partner leaves.
constexpr int32_t kMarkerModeSell = 10;
constexpr int32_t kMarkerModeBuyCallout = 16;

// The garden region whose box a dragged partner has to stay in.
constexpr uint32_t kShopRegion = 3;

// A stick pushed past this share of its range moves fast (0x82048198), the tolerance of "already at the target"
// (0x82161288) and of the frontend's (0x820E62A4).
constexpr float kFastShare = std::bit_cast<float>(0x3F666666u);
constexpr float kSamePoint = std::bit_cast<float>(0x3456BF95u);
constexpr float kFrontendSamePoint = std::bit_cast<float>(0x3C23D70Au);

// The partner avoidance: the ring's scale (1.17, 0x820E8A10), the overlap's slack (0x82161288), and the angles the
// triangle's sine rule falls back to (0x82161234, 0x82161230) and pi (0x8216123C).
constexpr float kRingScale = std::bit_cast<float>(0x3F95C28Fu);
constexpr float kOverlapSlack = std::bit_cast<float>(0x3456BF95u);

// The frontend's pad directions (entitySceneControlPinataFrontendNotifyNavigation's) and the pad bits that ask for
// them, and the stick's angle in degrees: 180 / pi (0x821614C4), a turn (0x82161460), its inverse and a turn as doubles
// (0x821612A8, 0x821612A0), just under a half (0x821611A0) and the quarter turns' edges (0x820E74E4, 0x821616F0,
// 0x821616EC, 0x821616E8).
constexpr uint32_t kNavigateUp = 24;
constexpr uint32_t kNavigateRight = 25;
constexpr uint32_t kNavigateDown = 26;
constexpr uint32_t kNavigateLeft = 27;
constexpr uint32_t kPadUp = 0x1;
constexpr uint32_t kPadRight = 0x2;
constexpr uint32_t kPadDown = 0x4;
constexpr uint32_t kPadLeft = 0x8;
constexpr float kDegreesPerRadian = std::bit_cast<float>(0x42652EE0u);
constexpr float kFullTurnDegrees = 360.0f;
constexpr double kInverseFullTurn = std::bit_cast<double>(0x3F66C16C16C16C17ull);
constexpr double kAlmostHalfTurn = std::bit_cast<double>(0x3FDFFFFFF543388Full);
constexpr double kFullTurnDouble = 360.0;
constexpr float kQuarterFirst = 45.0f;
constexpr float kQuarterSecond = 135.0f;
constexpr float kQuarterThird = 225.0f;
constexpr float kQuarterFourth = 315.0f;

// The cursor put on the surface under its position: on the monitor's height, at least the floor; at 0 without a
// monitor.
void PutOnSurface(cursorInst_s* cursor, ml::mlVec* pos) {
  cursorSurfaceMonitor_s* monitor = cursor->surfaceMonitor;
  if (monitor == nullptr) {
    pos->y = 0.0f;
    return;
  }
  const float height = cursorSurfaceMonitorGetHeightAtPos(monitor, pos, nullptr);
  if (height > kSurfaceFloor) {
    pos->y = cursorSurfaceMonitorGetHeightAtPos(cursor->surfaceMonitor, pos, nullptr);
  } else {
    pos->y = kSurfaceFloor;
  }
}

// The player's tool level bundles loaded into a unit: the level's stats aid from its tag, then the bundles.
void LoadLevelBundles(asset::assetDbPackageManagerLoadUnit_s* unit, uint32_t tag) {
  char name[kCursorAidTextSize];
  uint8_t aid[asset::kAidSize];
  stats::statsCommonGetStatsAidFromTag(static_cast<int32_t>(tag), name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 0, 0);
}

// The profile of the cursor's player, null without a player or a profile.
player::profileInst_s* ProfileOf(player::playerInst_s* player) {
  return player != nullptr ? player->profile.get() : nullptr;
}

// The length of (x, z).
float Magnitude(float x, float z) {
  return std::sqrt(x * x + z * z);
}

// A value kept within -limit..limit by the original's two fsels: at least -limit, then at most limit.
float ClampToLimit(float value, float limit) {
  const float negative = -limit;
  return std::min(std::max(negative, value), limit);
}

// The controls' scene's step this frame (none while it is paused), as the stick delta takes it.
float ControlsStep(const cursorControls_s* controls, float tick) {
  const app::appScene_s* scene = controls->cursor->base.scene;
  if (scene->timer.pauseTimer > 0.0f) {
    return 0.0f;
  }
  return scene->timer.scale * tick;
}

float DeltaValue(cursorControls_s* controls, uint32_t input, float value, float tick) {
  return cursorControlsGetDeltaValue(controls, input, value, ControlsStep(controls, tick));
}

bool LockSet(cursorInst_s* cursor, uint32_t mask) {
  return cursorInstLocksIsLockSet(cursor, mask) != 0;
}

// Whether the game is in its frontend (the tutorial frozen and not released).
bool InFrontend() {
  return ui::uiTutorialGetFrozen() != 0 && ui::uiTutorialGetReleased() == 0;
}

// Whether the suck applies to this step: with the stick still unless lock 2 is set, or with lock 4 or 4096 set.
bool SuckApplies(cursorInst_s* cursor, uint32_t moved) {
  if (moved == 0 && !LockSet(cursor, kLockSnap)) {
    return true;
  }
  return LockSet(cursor, kLockHold) || LockSet(cursor, kLockTargetKeep);
}

// How wide a marker token's ring is.
float TokenSize(avatarInst_s* token) {
  return entity::CursorAvatarOf(token)->size.current;
}

// The ring a cursor keeps clear around itself: 1.17 times its marker's active token's size, with the spade out the
// larger of the two tokens'.
float RingSize(cursorMarker_s* marker) {
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  const cursorTool_s* tool = cursorMarkerGetCursor(marker)->tool;
  float size;
  if (tool != nullptr && tool->type == kCursorToolSpade) {
    const float first = TokenSize(cursorMarkerGetWedge(marker, 0));
    const float second = TokenSize(cursorMarkerGetWedge(marker, 1));
    size = std::max(second, first);
  } else {
    size = TokenSize(token);
  }
  return size * kRingScale;
}

// A garden half width as the float the original converts it to (through a 64 bit integer).
float WidthToFloat(int32_t width) {
  return static_cast<float>(width);
}

// cursorInstGetGardenLimit(cursor, 0) inlined: the cursor limit width with the default cursor or an open spade on the
// garden's surface, else the garden's half width less the active token's size.
float GardenLimit(cursorInst_s* cursor, cursorMarker_s* marker) {
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  const float size = TokenSize(token);
  const garden::gardenMain_s* garden = cursor->base.scene->game->garden;
  if (meIsDefaultCursorOpen(cursor) != 0) {
    return WidthToFloat(garden->cursorLimitHalfWidth);
  }
  const cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->type == kCursorToolSpade) {
    avatarInst_s* avatar = tool->avatar;
    if (avatar != nullptr && entity::meIsAvatarGardenSurface(avatar) != 0) {
      return WidthToFloat(garden->cursorLimitHalfWidth);
    }
  }
  return WidthToFloat(garden->gardenHalfWidth) - size;
}

// meGetDeflectionPriority (beta name): 1 for the main cursor, 2 more with the deflection flag.
int32_t DeflectionPriority(const cursorInst_s* cursor) {
  int32_t priority = cursor->couch == 0 ? 1 : 0;
  if (cursor->deflectionFlag != 0) {
    priority += 2;
  }
  return priority;
}

// Whether a cursor cannot give way: pinned against the garden's edge in both x and z, or held by a talking animal, a
// held screen or a reacting animal.
bool CannotGiveWay(const cursorInst_s* cursor) {
  if (cursor->clipX != 0 && cursor->clipZ != 0) {
    return true;
  }
  return cursor->locks.talk != 0 || cursor->locks.screen != 0 || cursor->locks.wateredAnimal != 0 || cursor->locks.animal != 0;
}

// The partner avoidance's state: this cursor's step vector (shared with the caller, as the original keeps it in its
// frame) and where it takes the cursor (x and z kept inside the garden), the ring it keeps clear, both garden limits,
// and the partner marker's two points (where the partner is and where it heads) and their sizes once fetched.
struct Approach {
  cursorInst_s* cursor;
  cursorInst_s* partner;
  ml::mlVec& step;
  float stepX = 0;
  float stepY = 0;
  float stepZ = 0;
  float x = 0;
  float y = 0;
  float z = 0;
  float ring = 0;
  float limit = 0;
  float partnerLimit = 0;
  bool fetched = false;
  bool partnerStill = true;
  ml::mlVec points[2] = {};
  float sizes[2] = {};
};

// The partner marker's points and its tokens' sizes, the points' x and z kept inside the partner's garden.
void FetchPartnerPoints(Approach& a) {
  a.partnerStill = cursorMarkerGetEverythingBrentNeedsForCursorDeflection(a.partner->marker, &a.points[0], &a.points[1], &a.sizes[0], &a.sizes[1]) != 0;
  for (ml::mlVec& point : a.points) {
    point.x = ClampToLimit(point.x, a.partnerLimit);
    point.z = ClampToLimit(point.z, a.partnerLimit);
  }
}

// The cursor pushed out of the partner's ring around point `index`: the way out from the point to where the step takes
// it (from its position when that is the point itself), as long as the two rings, inside the garden. Whatever the
// garden's edge cuts off in one axis goes to the other.
void PushOutOfPoint(Approach& a, uint32_t index) {
  const ml::mlVec& point = a.points[index];
  ml::mlVec* position = &a.cursor->position;
  ml::mlVec away{};
  const float dx = a.x - point.x;
  bool apart = dx < 0.0f || dx > 0.0f;
  if (!apart) {
    const float dz = a.z - point.z;
    apart = dz < 0.0f || dz > 0.0f;
  }
  if (apart) {
    away.x = a.x - point.x;
    away.z = a.z - point.z;
  } else {
    away.x = position->x - point.x;
    away.z = position->z - point.z;
  }
  away.y = 0.0f;
  ml::mlVecMeSetLength(&away, a.sizes[index] + a.ring);
  const float pushedX = away.x + point.x;
  const float pushedY = point.y + away.y;
  const float pushedZ = point.z + away.z;
  float x = ClampToLimit(pushedX, a.limit);
  float z = ClampToLimit(pushedZ, a.limit);
  const float cutX = pushedX - x;
  if (cutX == 0.0f) {
    const float cutZ = pushedZ - z;
    if (cutZ != 0.0f) {
      x += cutZ;
    }
  } else {
    z += cutX;
  }
  *position = {x, pushedY, z};
}

// The cursor slid into the gap between the partner's two rings when it would overlap both: the triangle of the two
// points and the cursor (the rings as its sides) solved by the cosine and sine rules, and the cursor put at its ring's
// distance from the point on its side of the line between them, turned by the triangle's angle there.
void SlideBetweenPoints(Approach& a) {
  const ml::mlVec& first = a.points[0];
  const ml::mlVec& second = a.points[1];
  const float edgeX = second.x - first.x;
  const float edgeZ = second.z - first.z;
  // Which side of the line between the points the cursor is on: the dot product of the line's normal with the way to
  // the cursor, the y terms included as the original computes them.
  const float normalTerm = edgeZ * 0.0f - edgeX * 0.0f;
  const float flatSide = (a.z - first.z) * edgeX + (a.x - first.x) * -edgeZ;
  const float side = flatSide + a.y * normalTerm;
  const uint32_t anchorIndex = !(side <= 0.0f) ? 1u : 0u;
  const uint32_t otherIndex = 1u - anchorIndex;
  const ml::mlVec& anchor = a.points[anchorIndex];
  const ml::mlVec& other = a.points[otherIndex];
  float sides[3];
  const float apartX = anchor.x - other.x;
  const float apartZ = anchor.z - other.z;
  sides[1] = a.sizes[anchorIndex] + a.ring;
  sides[2] = a.sizes[otherIndex] + a.ring;
  sides[0] = Magnitude(apartZ, apartX);
  uint32_t longest = 0;
  for (uint32_t i = 1; i < 3; ++i) {
    if (!(sides[longest] >= sides[i])) {
      longest = i;
    }
  }
  const uint32_t next = (longest + 1) % 3;
  const uint32_t last = (longest + 2) % 3;
  float angles[3];
  const float lastSide = sides[last];
  const float longSide = sides[longest];
  const float nextSide = sides[next];
  const float cosine = (nextSide * nextSide + lastSide * lastSide - longSide * longSide) / (nextSide * lastSide * 2.0f);
  angles[longest] = math::mlTrigACos(cosine);
  const float sine = math::mathSin(static_cast<double>(angles[longest]));
  const float nextSine = sine * nextSide / longSide;
  float nextAngle;
  if (!(nextSine < 1.0f)) {
    nextAngle = ml::kHalfPi;
  } else if (!(nextSine > -1.0f)) {
    nextAngle = -ml::kHalfPi;
  } else {
    nextAngle = math::mlTrigASin(nextSine);
  }
  ml::mlVec& step = a.step;
  step = other - anchor;
  angles[next] = nextAngle;
  angles[last] = ml::kPi - (angles[longest] + nextAngle);
  ml::mlVecMeSetLength(&step, sides[1]);
  ml::mlVecRotateYaw(&step, &step, angles[2]);
  ml::mlVec* position = &a.cursor->position;
  *position = step + anchor;
}

// The deflection, for the cursor that gives way: the partner's points fetched with their sizes grown to rings (1.17
// times) and on the ground; a cursor overlapping one ring is pushed out of it, one overlapping both (only when the
// partner moves) slides between them. Returns whether the cursor was placed.
bool Deflect(Approach& a) {
  FetchPartnerPoints(a);
  a.fetched = true;
  const float firstSize = a.sizes[0] * kRingScale;
  const float secondSize = a.sizes[1] * kRingScale;
  a.sizes[0] = firstSize;
  a.sizes[1] = secondSize;
  a.points[0].y = 0.0f;
  a.points[1].y = 0.0f;
  const ml::mlVec& first = a.points[0];
  const ml::mlVec& second = a.points[1];
  bool overlaps[2];
  uint32_t index;
  if (a.partnerStill) {
    overlaps[0] = false;
    overlaps[1] = Magnitude(a.z - second.z, a.x - second.x) < secondSize + a.ring - kOverlapSlack;
    index = 1;
  } else {
    overlaps[0] = Magnitude(a.z - first.z, a.x - first.x) < firstSize + a.ring - kOverlapSlack;
    overlaps[1] = Magnitude(a.z - second.z, a.x - second.x) < secondSize + a.ring - kOverlapSlack;
    if (overlaps[0] && overlaps[1]) {
      SlideBetweenPoints(a);
      return true;
    }
    index = overlaps[0] ? 0u : 1u;
  }
  if (!overlaps[index]) {
    return false;
  }
  PushOutOfPoint(a, index);
  return true;
}

// The tether, for a cursor that still steps: once the step takes it the tether's length or more from the partner's
// point (where it is when it stays put, else where it heads), a couch cursor is held at that length from it; the main
// cursor drags its partner along by its step instead. A partner dragged out of the shop region's box leaves the shop
// and has its tool closed (or its marker recoils), and it is shown the help and placed. Returns whether the cursor was
// placed (only the couch cursor is).
bool KeepWithinTether(Approach& a, float distance) {
  if (!(distance > 0.0f)) {
    return false;
  }
  if (!a.fetched) {
    FetchPartnerPoints(a);
  }
  ml::mlVec& point = a.partnerStill ? a.points[0] : a.points[1];
  const float pointX = point.x;
  const float pointZ = point.z;
  const float tether = a.cursor->params.tether;
  if (tether > Magnitude(a.z - pointZ, a.x - pointX)) {
    return false;
  }
  if (a.cursor->couch != 0) {
    const float pointY = point.y;
    ml::mlVec pull{};
    ml::mlVec* position = &a.cursor->position;
    pull = {position->x - pointX + a.stepX, position->y - pointY + a.stepY, position->z - pointZ + a.stepZ};
    ml::mlVecMeSetLength(&pull, tether);
    *position = {pointX + pull.x, pointY + pull.y, pointZ + pull.z};
    return true;
  }
  ml::mlVec low{};
  ml::mlVec high{};
  scene::sceneRegionGetBoundingBoxXZ(&a.cursor->base.scene->game->garden->scene->region, kShopRegion, &low, &high);
  ml::mlVecMeSetLength(&a.step, distance);
  const float draggedX = a.step.x + pointX;
  const float draggedY = a.step.y + point.y;
  const float draggedZ = pointZ + a.step.z;
  point = {draggedX, draggedY, draggedZ};
  const bool inside = !(draggedX >= high.x) && !(draggedX <= low.x) && !(draggedZ >= high.z) && draggedZ > low.z;
  cursorInst_s* partner = a.partner;
  if (!inside) {
    cursorTool_s* tool = partner->tool;
    if (tool != nullptr && ui::uiTutorialGetReleased() == 0) {
      cursorMarker_s* marker = partner->marker;
      const int32_t mode = cursorMarkerGetMode(marker);
      if (mode == kMarkerModeSell || mode == kMarkerModeBuyCallout) {
        cursorMarkerShopExit(marker, 0);
      }
      if (tool->type != kCursorToolCursor && tool->level != 1) {
        cursorInstOpenToolEx(partner, static_cast<uint32_t>(kCursorToolCursor), 1, 1, nullptr, 0);
      } else {
        cursorMarkerRecoil(partner->marker, 1, 0);
      }
    }
  }
  partner->destination = {point.x, draggedY, point.z};
  // cursorInstSetHelp(partner, 1) inlined by the original.
  cursorInstSetHelp(partner, 1);
  cursorInstSetPosAndRot(partner, &point, nullptr, 0);
  return false;
}

// The partner avoidance: the step set to the distance, where it takes the cursor kept inside the garden, then the
// cursor of lower deflection priority (or the other when it cannot give way) deflects off the partner's rings, and a
// cursor still stepping keeps within the tether. Returns whether the cursor was placed; the distance left to step is 0
// then.
bool AvoidPartner(cursorInst_s* cursor, cursorInst_s* partner, ml::mlVec& step, float& distance) {
  Approach a{cursor, partner, step};
  ml::mlVecMeSetLength(&a.step, distance);
  cursorMarker_s* marker = cursor->marker;
  a.stepX = a.step.x;
  a.stepY = a.step.y;
  a.stepZ = a.step.z;
  const ml::mlVec* position = &cursor->position;
  a.x = position->x + a.stepX;
  a.y = position->y + a.stepY;
  a.z = position->z + a.stepZ;
  a.ring = RingSize(marker);
  a.limit = GardenLimit(cursor, marker);
  a.x = ClampToLimit(a.x, a.limit);
  a.z = ClampToLimit(a.z, a.limit);
  a.partnerLimit = GardenLimit(partner, partner->marker);
  const bool deflects = DeflectionPriority(cursor) < DeflectionPriority(partner) ? !CannotGiveWay(cursor) : CannotGiveWay(partner);
  if ((deflects && Deflect(a)) || KeepWithinTether(a, distance)) {
    distance = 0.0f;
    return true;
  }
  return false;
}

// The direction the stick points, by its angle in degrees (wrapped to a turn): up from 45, down from 135, left from
// 225 and right from 315 (left again past that).
uint32_t StickDirection(float stickA, float stickB) {
  const float angle = math::mathATan2(stickA, stickB);
  const float degrees = angle * kDegreesPerRadian + kFullTurnDegrees;
  const double turns = static_cast<double>(degrees) * kInverseFullTurn;
  const float whole = static_cast<float>(fpu::ConvertToInt64(turns - kAlmostHalfTurn));
  const float wrapped = static_cast<float>((turns - static_cast<double>(whole)) * kFullTurnDouble);
  if (!(wrapped < kQuarterFirst) && wrapped < kQuarterSecond) {
    return kNavigateUp;
  }
  if (!(wrapped < kQuarterSecond) && wrapped < kQuarterThird) {
    return kNavigateDown;
  }
  if (wrapped < kQuarterThird) {
    return kNavigateLeft;
  }
  return wrapped < kQuarterFourth ? kNavigateRight : kNavigateLeft;
}

// The direction the pad asks for with the stick at rest: left, down, up, then right.
uint32_t PadDirection(uint32_t bits) {
  if ((bits & kPadLeft) != 0) {
    return kNavigateLeft;
  }
  if ((bits & kPadDown) != 0) {
    return kNavigateDown;
  }
  if ((bits & kPadUp) != 0) {
    return kNavigateUp;
  }
  if ((bits & kPadRight) != 0) {
    return kNavigateRight;
  }
  return 0;
}

}  // namespace

// cursorInstSetPosAndRot(cursor, pos, rot, clamp): the cursor placed (kept in the garden when asked, put on the
// surface, its controller's rumble placed there) and turned (the couch cursor turned with it); the camera, marker,
// offset and tool follow.
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t clamp) {
  if (pos != nullptr) {
    ml::mlVec* position = &cursor->position;
    *position = *pos;
    if (clamp != 0) {
      cursorInstClampToGarden(cursor, 0);
    }
    PutOnSurface(cursor, position);
    cursorControls_s* controls = cursor->controls;
    if (controls != nullptr && util::IsLocal(cursor)) {
      const uint32_t controller = pad::padInfoGetUser(controls->pad);
      *pad::padHardwareRumbleGetControllerPos(controller) = *position;
    }
  }
  if (rot != nullptr) {
    cursor->rotation = *rot;
  }
  if (cursor->camera != nullptr) {
    app::appScene_s* scene = cursor->base.scene;
    if (rot != nullptr && scene != nullptr) {
      cursorInst_s* couch = util::SceneCursors(scene)->couch;
      if (couch != nullptr) {
        cursorInstSetPosAndRot(couch, nullptr, &cursor->rotation, 0);
      }
    }
    cursorCameraTick(cursor->camera, cursor->controls, &cursor->position, &cursor->rotation);
  }
  if (cursorMarker_s* marker = cursor->marker; marker != nullptr) {
    cursorMarkerSetPosRot(marker, &cursor->position, &cursor->rotation);
    meTickOffset(cursor);
  }
  if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
    tool->funcs.setPosRot(tool, &cursor->position, &cursor->rotation, &cursor->offset, &cursor->offsetRot);
  }
}
DETIP_NATIVE(sub_822C9F98, cursorInstSetPosAndRot);

// meTickMovement(cursor): the cursor's movement time counted up (to its cap); a cursor attached to an avatar follows
// it (let go once it leaves the garden, the star menu closed), in the tutorial's frontend it moves its own way, else
// the stick moves the destination, the marker may change it, and the cursor moves toward it inside the garden.
void meTickMovement(cursorInst_s* cursor) {
  const float time = cursor->movementTime;
  if (time < kMovementTimeCap) {
    const float counted = app::appGetDeltaTick() + time;
    cursor->movementTime = counted;
    if (!(counted < kMovementTimeCap)) {
      cursor->movementTime = kMovementTimeCap;
    }
  }
  if (cursor->attached != nullptr) {
    if (cursor_meClampToGardenAttached(cursor) != 0) {
      cursorMarker_s* marker = cursor->marker;
      cursor->attached = nullptr;
      if (cursorMarkerGetStarMenuScene(marker) != -1) {
        cursorMarkerCloseStarMenu(marker);
      }
      return;
    }
    cursorMarker_s* marker = cursor->marker;
    avatarInst_s* attached = cursor->attached;
    if (cursorMarkerGetAttachedToAvatar(marker) != 0) {
      avatar::avatarPosGet(attached, &cursor->destination);
    } else {
      ml::mlVec pos{};
      float radius = 0.0f;
      const uint32_t talking = cursorMarkerGetHelpMode(marker) == kHelpModeTalking ? 1u : 0u;
      support::supportPinataAvatarGetInteractPosAndRadius(attached, &pos, &radius, talking);
      cursor->destination = pos;
    }
    avatar::avatarRotGetPYR(cursor->attached, &cursor->destRotation);
    cursor_meMoveTowardsDestination(cursor, 0);
    return;
  }
  if (InFrontend()) {
    cursor_meUpdateFrontendPosition(cursor);
    return;
  }
  cursor->destination = cursor->position;
  cursor->destRotation = cursor->rotation;
  const uint32_t moved = cursor_meUpdatePosition(cursor, nullptr);
  ml::mlVec dest = cursor->destination;
  ml::mlRot_s rot = cursor->destRotation;
  cursorMarkerMove(cursor->marker, &cursor->destination, &cursor->destRotation, &dest, &rot, moved);
  cursor->destination = dest;
  cursor->destRotation = rot;
  cursor_meMoveTowardsDestination(cursor, moved);
  cursorInstClampToGarden(cursor, 0);
}
DETIP_NATIVE(sub_822C7C90, meTickMovement);

// cursorInstLoadLevelBasedToolBundles(cursor, kind): the bundles of one levelled tool, or of all five for kind 5 and
// up (the last three as meLoadLevelBasedToolBundle does them, inlined).
void cursorInstLoadLevelBasedToolBundles(cursorInst_s* cursor, uint32_t kind) {
  if (static_cast<int32_t>(kind) < kAllBundles) {
    meLoadLevelBasedToolBundle(cursor, kind);
    return;
  }
  meLoadLevelBasedToolBundle(cursor, 0);
  meLoadLevelBasedToolBundle(cursor, 1);
  const uint32_t remote = static_cast<uint32_t>(cursor->couch);
  {
    asset::assetDbPackageManagerLoadUnit_s* unit = &cursor->toolBundles[kBundleSecondSpadeLevel].unit;
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    player::profileInst_s* profile = ProfileOf(player);
    if (profile != nullptr) {
      uint32_t first = 0;
      uint32_t second = 0;
      uint32_t third = 0;
      player::playerProfileGetSpadeLevels(profile, player, &first, &second, &third, remote);
      if (second != 0) {
        LoadLevelBundles(unit, second + kTagSecondSpadeLevel);
      }
    }
  }
  {
    asset::assetDbPackageManagerLoadUnit_s* unit = &cursor->toolBundles[kBundleThirdSpadeLevel].unit;
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    player::profileInst_s* profile = ProfileOf(player);
    if (profile != nullptr) {
      uint32_t first = 0;
      uint32_t second = 0;
      uint32_t third = 0;
      player::playerProfileGetSpadeLevels(profile, player, &first, &second, &third, remote);
      if (third != 0) {
        LoadLevelBundles(unit, third + kTagThirdSpadeLevel);
      }
    }
  }
  asset::assetDbPackageManagerLoadUnit_s* unit = &cursor->toolBundles[kBundleToolLevel].unit;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (player == nullptr) {
    return;
  }
  player::profileInst_s* profile = player->profile;
  if (profile == nullptr) {
    return;
  }
  // The spade levels are asked for and not used, as the original does.
  uint32_t first = 0;
  uint32_t second = 0;
  uint32_t third = 0;
  player::playerProfileGetSpadeLevels(profile, player, &first, &second, &third, static_cast<uint32_t>(cursor->couch));
  const uint32_t level = player::playerProfileGetToolIsUseable(profile, player, 0, kToolLevelKind);
  if (level != 0) {
    LoadLevelBundles(unit, level + kTagToolLevel);
  }
}
DETIP_NATIVE(sub_822CB4C0, cursorInstLoadLevelBasedToolBundles);

// cursorInstTickMenus(cursor) (name proposed): for the main cursor (the info lock off) the back button pauses the
// game when the app allows it; outside the marker's carrying and shop modes the info buttons open the target's info
// scene (6) while it may show, else an open info scene is closed.
void cursorInstTickMenus(cursorInst_s* cursor) {
  pad::padInfo_s* pad = cursor->controls->pad;
  if (cursorInstLocksIsLockSet(cursor, kLockInfo) == 0 && cursor->couch == 0 && (pad::padInfoGetCurrentFrameButtonsPressed(pad) & kButtonBack) != 0) {
    if (app::appMainGetPauseEnabled() != 0 && app::appMainGetPauseMode() != kPausePaused && *app::appMainGetPauseDisable() == 0) {
      app::meAppMainPauseSetMode(static_cast<uint32_t>(kPausePaused));
    }
  }
  bool open;
  switch (cursorMarkerGetMode(cursor->marker)) {
    case 2:
    case 3:
    case 5:
    case 6:
    case 9:
    case 12:
    case 14:
    case 15:
    case 18:
      open = false;
      break;
    default:
      open = ui::uiGameIsFreeForFirstCursor() != 0;
      break;
  }
  if (open) {
    if (cursor->infoScene != -1 || (pad::padInfoGetCurrentFramePressed(pad) & kButtonsInfo) == 0) {
      return;
    }
    // The info scene is given the target avatar (a word in the original's frame).
    Ptr<avatarInst_s> data = cursor->target->info.avatar;
    const uint32_t handle = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kInfoScene, &data, ui::uiSystemInstGetUserIndex(), cursor, 0, kNoUser, 0, 0, 0, 0);
    cursor->infoScene = static_cast<int32_t>(handle);
    return;
  }
  if (cursor->infoScene == -1) {
    return;
  }
  // The original also passes the cursor in r5, which the close does not read.
  ui::uiXuiSystemSceneClose(ui::uiSystemInstGetXuiSystem(), reinterpret_cast<uint32_t*>(&cursor->infoScene));
  cursor->infoScene = -1;
}
DETIP_NATIVE(sub_822C8328, cursorInstTickMenus);

// cursor_meMoveTowardsDestination(cursor, moved): a cursor of another box jumps to its destination. A local one steps
// toward it by its speed (the tutorial's and the turbo's scales too) times the stick's delta for the frame, a step
// sucked in near the destination where the locks say so. With a partner cursor it keeps clear of the partner's rings
// and within the tether, and shows the help when it was placed that way; else it takes the step.
void cursor_meMoveTowardsDestination(cursorInst_s* cursor, uint32_t moved) {
  ml::mlVec* position = &cursor->position;
  const ml::mlVec* destination = &cursor->destination;
  if (!util::IsLocal(cursor)) {
    *position = *destination;
    return;
  }
  float speed = cursor->speedScale * cursor->speed;
  ml::mlVec step{};
  step = {};
  if (InFrontend()) {
    speed *= cursor->params.tutorialSpeed;
  }
  if (cursor->boosted != 0) {
    speed *= cursor->boostScale;
  }
  cursorControls_s* controls = cursor->controls;
  const app::appScene_s* scene = controls->cursor->base.scene;
  // The scene's step this frame, none while it is paused (a NaN pause counts as paused here).
  const float sceneStep = !(scene->timer.pauseTimer <= 0.0f) ? 0.0f : scene->timer.scale * app::appGetDeltaTick();
  const float delta = cursorControlsGetDeltaValue(controls, 0, 1.0f, sceneStep);
  float distance = 0.0f;
  const bool there = position->x == destination->x && position->y == destination->y && position->z == destination->z;
  if (!there) {
    const float dx = destination->x - position->x;
    const float dz = destination->z - position->z;
    step = {dx, 0.0f, dz};
    distance = Magnitude(dx, dz);
    const bool sucks = SuckApplies(cursor, moved);
    if (sucks && !(cursor->suckDistance >= distance)) {
      distance *= cursor->suck;
    }
    const float most = delta * speed;
    distance = std::min(most, distance);
  }
  cursorInst_s* partner = cursorInstGetPartnerCursor(cursor);
  if (partner != nullptr) {
    const bool placed = AvoidPartner(cursor, partner, step, distance);
    cursorInstSetHelp(cursor, placed ? 1u : 0u);
  }
  if (distance == 0.0f) {
    return;
  }
  ml::mlVecMeSetLength(&step, distance);
  *position += step;
}
DETIP_NATIVE(sub_822C6740, cursor_meMoveTowardsDestination);

// cursor_meUpdatePosition(cursor, out): the cursor's destination worked out for this frame. A remote cursor's comes
// from its dead reckoning. A local one moves by its sticks (unless locked), fast when the stick is pushed past 0.9 of
// its range. Then, unless moving fast or helped, a cursor not held and allowed to snap is pulled onto its target when
// the move points within the snap angle of it, the target kept, or the target forgotten. The destination (its height on
// the surface, at least -3) and the move go on the cursor, or the destination into out when given. Returns whether the
// cursor moved.
uint32_t cursor_meUpdatePosition(cursorInst_s* cursor, ml::mlVec* out) {
  ml::mlVec place = cursor->destination;
  float moveX = 0.0f;
  float moveZ = 0.0f;
  uint32_t moved = 0;
  uint32_t fast = 0;
  ml::mlVec point = place;
  ml::mlVec2 move{moveX, moveZ};
  bool checkTarget = true;
  if (!util::IsLocal(cursor)) {
    if (out == nullptr) {
      moved = static_cast<uint32_t>(net::netDeadReckoningGenerateNewPos(reinterpret_cast<net::netDeadReckoningInst_s*>(&cursor->start), &cursor->position, &point));
      place = point;
    }
  } else {
    cursorControls_s* controls = cursor->controls;
    if (controls->active != 0 && !LockSet(cursor, kLockMove)) {
      const float tick = app::appGetDeltaTick();
      const float stickA = DeltaValue(controls, 0, controls->inputs[kCursorInputMoveA].value, tick);
      const float stickB = DeltaValue(controls, 1, controls->inputs[kCursorInputMoveB].value, tick);
      if (!(stickA == 0.0f) || !(stickB == 0.0f)) {
        const float sizeA = std::fabs(stickA);
        const float sizeB = std::fabs(stickB);
        float share;
        if (sizeA > sizeB) {
          share = sizeA / DeltaValue(controls, 0, 1.0f, tick);
        } else {
          share = sizeB / DeltaValue(controls, 1, 1.0f, tick);
        }
        fast = share > kFastShare ? 1u : 0u;
      }
      moved = cursorInstCalculateMovementFromStick(cursor, stickB, stickA, &move);
      moveZ = move.y;
      moveX = move.x;
      if (moved != 0) {
        place.x += moveX;
        place.y = 0.0f;
        place.z += moveZ;
      }
      if (fast != 0) {
        checkTarget = false;
      }
    }
  }
  // What happens to the cursor's target: kept, forgotten or left alone.
  enum class TargetUse { kNone, kForget, kKeep };
  TargetUse use = TargetUse::kNone;
  avatarInst_s* target = nullptr;
  bool snapped = false;
  if (checkTarget && util::IsLocal(cursor) && cursor->help == 0 && (LockSet(cursor, kLockHold) || !LockSet(cursor, kLockSnap) || LockSet(cursor, kLockTargetKeep))) {
    cursorTargetInfo_s info{};
    cursorTargetGetTargetInfo(cursor->target, &info);
    target = info.avatar;
    bool valid = target != nullptr;
    if (valid) {
      cursorMarker_s* marker = cursor->marker;
      const int32_t mode = cursorMarkerGetMode(marker);
      if (mode == kMarkerModePickedUp || mode == kMarkerModeCrate) {
        valid = cursorMarkerGetPickedUp(marker) != info.avatar;
        target = info.avatar;
      }
    }
    if (!valid) {
      use = TargetUse::kForget;
      modding::avatars::DrawToPlace(cursor, moved != 0, &place.x, &place.z);  // native only: a mod's avatar it's on
    } else if (moved != 0) {
      if (out == nullptr) {
        cursor->targetAvatar = target;
      }
      const float posX = cursor->position.x;
      const float posZ = cursor->position.z;
      point = {posX, 0.0f, posZ};
      info.pos.y = 0.0f;
      if (!ml::mlVecIsNearlyEqual(&info.pos, &point, kSamePoint)) {
        ml::mlVec heading{};
        heading = {place.x - posX, 0.0f, place.z - posZ};
        const float toX = info.pos.x - posX;
        const float toZ = info.pos.z - posZ;
        point = {toX, 0.0f, toZ};
        ml::mlVecMeNormalize(&heading);
        ml::mlVecMeNormalize(&point);
        const float angle = ml::mlVecAngleBetween(&heading, &point);
        if (cursor->snapAngle > angle) {
          snapped = true;
          place = info.pos;
        }
      }
      if (out == nullptr && !snapped) {
        cursorCamera_s* camera = cursor->camera;
        if (camera != nullptr && camera->follow != nullptr) {
          camera->follow = camera->target;
        }
      }
    } else if (cursor->targetAvatar != nullptr || LockSet(cursor, kLockTargetKeep)) {
      place = info.pos;
      use = TargetUse::kKeep;
    }
  }
  if (out != nullptr) {
    *out = place;
    return moved;
  }
  if (use == TargetUse::kKeep) {
    cursor->targetAvatar = target;
  } else if (use == TargetUse::kForget) {
    cursor->targetAvatar = nullptr;
  }
  ml::mlVec* destination = &cursor->destination;
  *destination = place;
  cursor->stickX = moveX;
  cursor->stickZ = moveZ;
  cursor->moved = static_cast<int32_t>(moved);
  cursor->fast = static_cast<int32_t>(fast);
  if (moved == 0) {
    cursor->ease = 0.0f;
  }
  PutOnSurface(cursor, destination);
  return moved;
}
DETIP_NATIVE(sub_822C6240, cursor_meUpdatePosition);

// cursor_meUpdateFrontendPosition(cursor): the frontend cursor stepped between the menu's items. While it rests at its
// destination and its repeat delay has run out, the stick's direction (or the pad's, with the stick at rest) asks the
// frontend for the next item's position, which becomes the destination with the delay restarted. The delay is cleared
// with the stick at rest, and the cursor moves on toward its destination.
void cursor_meUpdateFrontendPosition(cursorInst_s* cursor) {
  cursorControls_s* controls = cursor->controls;
  const float tick = app::appGetDeltaTick();
  const float stickB = DeltaValue(controls, 1, controls->inputs[kCursorInputMoveB].value, tick);
  const float stickA = DeltaValue(controls, 0, controls->inputs[kCursorInputMoveA].value, tick);
  ml::mlVec here{};
  ml::mlVec there{};
  here = {cursor->position.x, 0.0f, cursor->position.z};
  there = {cursor->destination.x, 0.0f, cursor->destination.z};
  bool stepped = false;
  if (!ml::mlVecIsNearlyEqual(&here, &there, kFrontendSamePoint)) {
    stepped = true;
  } else {
    const float left = cursor->repeat - tick;
    cursor->repeat = left;
    if (!(left > 0.0f)) {
      cursor->moved = 0;
      uint32_t direction;
      if (stickB == 0.0f && stickA == 0.0f) {
        direction = PadDirection(pad::padInfoGetCurrentFramePressed(controls->pad));
      } else {
        direction = StickDirection(stickA, stickB);
      }
      if (direction != 0 && entity::scenecontrol::entitySceneControlPinataFrontendNotifyNavigation(cursorMarkerGetFrontend(cursor->marker), direction, &there) != 0) {
        cursor->destination = there;
        cursor->repeat = cursor->params.repeatDelay;
        stepped = true;
      }
    }
  }
  if (stepped) {
    cursor->moved = 1;
  }
  if (stickB == 0.0f && stickA == 0.0f) {
    cursor->repeat = 0.0f;
  }
  cursor_meMoveTowardsDestination(cursor, 0);
}
DETIP_NATIVE(sub_822C7EB0, cursor_meUpdateFrontendPosition);

}  // namespace detip::native::cursor
