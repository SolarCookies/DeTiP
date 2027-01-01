// entity_avatar_pinata_cursor_ring, native: the cursor avatar's ring: its size, its circling effect and light, its
// eight wedges and their colours, the bumpiness of the ground under it, its draw and the state it hands the render
// thread.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor_colours.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/support/support_pinata_avatar.h"
#include "math/math_trig.h"
#include "ml/ml_colour_b1.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "render/render_quality.h"

namespace detip::native::entity {

using namespace cursor_avatar;
namespace fpu = ml::fpu;

namespace {

constexpr float kWedgeTurn = std::bit_cast<float>(0x3F490FDBu);       // 0x821613E4: pi/4, between wedges
constexpr float kHalfWedgeTurn = std::bit_cast<float>(0x3EC90FDBu);   // 0x82161504: pi/8
constexpr float kFxSpin = 3.0f;                                       // 0x8212B3DC, also the wedges' fade
constexpr float kLowestWedge = -3.0f;                                 // 0x821611BC
constexpr float kLightGrowth = 2.0f;                                  // 0x820E6F80
constexpr float kLightRadius = 40.0f;                                 // 0x820E6E9C
constexpr float kSmallestWaist = std::bit_cast<float>(0x3DCCCCCDu);   // 0x8215C720: 0.1
constexpr float kSizeBlendOn = 0.25f;                                 // 0x8212F904
constexpr float kBumpLow = -100.0f;                                   // 0x8215C71C
constexpr float kBumpHigh = 100.0f;                                   // 0x8215C72C
constexpr float kBumpStep = std::bit_cast<float>(0x3FA0D97Cu);        // 0x82161728: 2 pi / 5
constexpr int32_t kBumpPoints = 5;
constexpr float kClipPlaneX = -0.0f;                                  // 0x82161514
constexpr float kClipPlaneD = 3.0f;                                   // 0x8212B3DC
constexpr float kWedgeOpaqueAlpha = std::bit_cast<float>(0x3E4CCCCDu);  // 0x820C92DC: 0.2
constexpr float kAlphaToByte = 255.0f;                                // 0x82161110
constexpr float kWedgeHeightScale = 3.75f;                            // 0x821615C4
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                     // mlVecConstOrigin, 0x820EB760

constexpr uint32_t kDirtyWaist = 0x10000;  // the dirty flag a new ring size sets
constexpr int32_t kModeLit = 1;            // the effect circles the other way
constexpr int32_t kModeOffset = 0;         // the wedges sit half a wedge round
constexpr int32_t kMarkerModeInteract = 3;
constexpr int32_t kDrawModeOpaque = 2;     // a wedge brighter than kWedgeOpaqueAlpha draws opaque

// A packed colour as the guest keeps it (its bytes in memory order, read as a big endian word) and back.
uint32_t Pack(const ml::mlColour_s& colour) {
  return (static_cast<uint32_t>(colour.r) << 24) | (static_cast<uint32_t>(colour.g) << 16) | (static_cast<uint32_t>(colour.b) << 8) | colour.a;
}

ml::mlColour_s Unpack(uint32_t word) {
  return {static_cast<uint8_t>(word >> 24), static_cast<uint8_t>(word >> 16), static_cast<uint8_t>(word >> 8), static_cast<uint8_t>(word)};
}

// The alpha a wedge aims for: with a target or when set at once, the target alpha; else its colour's alpha byte over
// 255, held between the low alpha and 1. Retail quirk: the division is an integer one, so the byte gives 1 only at 255
// and 0 below it.
float WedgeTargetAlpha(const entityAvatarPinataCursorInst_s* part, uint8_t alphaByte, int32_t immediate) {
  if (immediate != 0 || part->target.inst != nullptr) {
    return part->alpha.max;
  }
  const float low = part->alpha.min;
  const float alpha = static_cast<float>(static_cast<int32_t>(alphaByte) / 255);
  return std::min(std::max(low, alpha), 1.0f);
}

// Frame rate fix: the original moves the ring's size by a share of what is left to its target each frame, so above 30 fps
// the ring grew and shrank faster. `change`, the step of one console frame, taken over the frame's console frames.
float RingSizeChange(float change, float left) {
  if (left == 0.0f) {
    return change;
  }
  const float share = change / left;
  const float taken = frame_rate::ShareOver(share, frame_rate::FrameSeconds());
  return taken == share ? change : left * taken;
}

// The packed colour's alpha byte from a wedge's alpha: 255 in draw mode 2 above kWedgeOpaqueAlpha, else alpha times
// 255 converted toward zero (its low byte).
uint8_t WedgeAlphaByte(int32_t drawMode, float alpha, float opaqueAlpha, float toByte) {
  if (drawMode == kDrawModeOpaque && alpha > opaqueAlpha) {
    return 255;
  }
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(alpha * toByte)));
}

}  // namespace

// entityAvatarPinataCursor_meTickFx(inst, step): the effect circles the ring (3 radians a second; the other way while the
// cursor is lit), and the effect light grows toward full while it is on (shrinks while off) by 2 a second, its radius 40
// times that.
void entityAvatarPinataCursor_meTickFx(avatarInst_s* inst, float step) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  if (part->fx.handle != -1) {
    const float turn = WrapTurns((part->fx.yaw + step * kFxSpin) * ml::kInverseTwoPi);
    part->fx.yaw = turn;
    float yaw = turn;
    if (part->mode == kModeLit) {
      yaw = ml::kPi - yaw;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(inst, &pos);
    ml::mlVecMeAddYawDist(&pos, yaw, part->size.current);
    fx::fxNextGenEmitter_s* unit = part->fx.emitter;
    unit->basePos = pos;
  }
  const float target = part->lightOn != 0 ? 1.0f : 0.0f;
  const float size = StepToward(part->lightScale, target, step * kLightGrowth);
  part->lightScale = size;
  // The original reads the lights of a missing scene at guest address 488 on; natively there are none.
  light::lightMainPointLight_s* light = FindPointLight(inst->scene != nullptr ? &inst->scene->light : nullptr, part->lightId);
  if (light != nullptr) {
    light->radius = size * kLightRadius;
  }
}
DETIP_NATIVE(sub_8232FDA0, entityAvatarPinataCursor_meTickFx);

// entityAvatarPinataCursor_meTickSize(inst): the ring's size eased toward what it wants: for a cursor whose player is
// this box's and blending (above 0.25), or one not held to its default, the interact radius of what it carries or
// targets (stepping by at most the ring speed's share of the gap, mapped by how far it is from it), else its wanted or
// default size. The model is scaled with it, and the avatar marked dirty when the projected texture's size changed.
void entityAvatarPinataCursor_meTickSize(avatarInst_s* inst) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  pinatajuice::pinatajuiceInst_s* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get());
  const float oldSize = part->texture->size;
  avatarInst_s* target = juice->pickup.pickedUpBy.id.id != 0 ? pinatajuice::pinatajuiceGetPickedUp(juice) : part->target.inst.get();
  cursor::cursorInst_s* player = part->player;
  bool follow = true;
  const bool owns = IsLocal(reinterpret_cast<const obj::objInst_s*>(player));
  if (!owns || !(cursor::cursorInstGetSizeBlend(player) > kSizeBlendOn)) {
    follow = part->sizeToDefault == 0;
  }
  float wanted = part->size.defaultSize;
  bool ease = !follow;
  if (follow) {
    if (part->size.smartSize != 0 && target != nullptr) {
      ml::mlVec pos;
      ml::mlVec other;
      float radius = 0.0f;
      avatar::avatarPosGet(inst, &pos);
      const int32_t mode = cursor::cursorMarkerGetMode(cursor::cursorInstGetMarker(part->player));
      support::supportPinataAvatarGetInteractPosAndRadius(target, &other, &radius, mode == kMarkerModeInteract ? 1u : 0u);
      part->size.target = radius;
      if (part->size.current < kSmallestWaist) {
        part->size.current = kSmallestWaist;
      }
      const float gap = DistanceXZ(pos, other) - radius;
      const float size = part->size.current;
      const float speed = part->size.rate;
      const float mapped = ml::mlMap((size - gap) / size, 0.0f, speed, size, radius);
      const float limit = (radius - size) * speed;
      float change = mapped - size;
      if (std::fabs(change) > std::fabs(limit)) {
        change = limit;
      }
      part->size.current = size + RingSizeChange(change, radius - size);
    } else {
      wanted = part->size.target;
      ease = true;
    }
  }
  if (ease) {
    const float size = part->size.current;
    // Frame rate fix: the same share a frame, taken over the frame's console frames.
    part->size.current = size + (wanted - size) * frame_rate::ShareOver(part->size.rate, frame_rate::FrameSeconds());
  }
  part->texture->size = part->size.current;
  const float ratio = part->size.current / part->size.defaultSize;
  part->scale.current = part->scale.defaultModel * ratio;
  avatar::avatarScaleSetVec(inst, &part->scale.current);
  if (!(oldSize == part->texture->size)) {
    inst->objectInstance._netsync.actualDirtyFlags |= kDirtyWaist;
  }
}
DETIP_NATIVE(sub_82330940, entityAvatarPinataCursor_meTickSize);

// entityAvatarPinataCursor_meTickWedges(inst, step): with the user's garden cursor active, the eight wedges are laid
// round the ring (from the cursor's yaw when it turns with the avatar, plus the spin, an eighth of a turn apart), each
// set on the surface (no lower than -3), its colour blended toward its target, its alpha stepped toward the target's
// (or faded out while the projected texture is hidden), and its height eased toward its target.
void entityAvatarPinataCursor_meTickWedges(avatarInst_s* inst, float step) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  cursor::cursorInst_s* cursor = UserCursor(inst);
  if (cursor == nullptr || cursor::cursorInstGetPlayer(cursor) == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  float yaw = 0.0f;
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(inst, &rot);  // the avatar avatarPosGet returns: the cursor avatar itself
    yaw = rot.y;
  }
  float angle = (yaw + ml::kPi) + part->rot.yaw;
  if (part->mode == kModeOffset) {
    angle -= kHalfWedgeTurn;
  }
  cursor::cursorCookieCutter_s* shape = cursor::cursorInstGetShape(cursor);
  for (entityAvatarPinataCursorWedge_s& wedge : part->wedges) {
    const float turn = WrapTurns(angle * ml::kInverseTwoPi) * ml::kInverseTwoPi;
    cursor::cursorCookieCutterGetPointInShape(shape, turn, part->size.current, &pos, &wedge.pos, &wedge.turn);
    cursor::cursorSurfaceMonitor_s* monitor = part->surfaceMonitor;
    if (monitor != nullptr) {
      wedge.pos.y = cursor::cursorSurfaceMonitorGetHeightAtPos(monitor, &wedge.pos, &wedge.target.height);
    } else {
      wedge.pos.y = 0.0f;
      wedge.target.height = 0.0f;
    }
    wedge.pos.y = std::max(wedge.pos.y, kLowestWedge);
    const float blend = part->alpha.blendRate * step;
    wedge.current.colour = Unpack(ml::mlColourBlendPacked(Pack(wedge.target.colour), Pack(wedge.current.colour), blend));
    if (part->texture->shown != 0) {
      const bool targeted = part->target.inst != nullptr || part->alpha.forceMax != 0;
      const float target = targeted ? part->alpha.max : wedge.target.alpha;
      const float rate = part->alpha.blendRate * step;
      wedge.current.alpha = StepToward(wedge.current.alpha, target, rate);
    } else {
      wedge.current.alpha = StepToZero(wedge.current.alpha, step * kFxSpin);
    }
    angle -= kWedgeTurn;
    wedge.current.alpha *= part->alpha.delta;
    wedge.target.height += part->height.defaultHeight;
    const float current = wedge.current.height;
    wedge.current.height = current + part->height.rate * step * (wedge.target.height - current);
  }
}
DETIP_NATIVE(sub_82330B40, entityAvatarPinataCursor_meTickWedges);

// entityAvatarPinataCursorCalcBumpiness(inst): the lowest and highest surface heights under five points round the
// cursor at its ring size (starting from 100 and -100).
void entityAvatarPinataCursorCalcBumpiness(avatarInst_s* inst) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  part->bumpHighest = kBumpLow;
  part->bumpLowest = kBumpHigh;
  for (int32_t i = 0; i < kBumpPoints; ++i) {
    const float radius = part->size.current;
    const float angle = static_cast<float>(i) * kBumpStep;
    const ml::mlVec point{pos.x + math::mathSin(angle) * radius, pos.y, pos.z + math::mathCos(angle) * radius};
    const float height = cursor::cursorSurfaceMonitorGetHeightAtPos(part->surfaceMonitor, &point, nullptr);
    const float high = part->bumpHighest;
    part->bumpLowest = std::min(height, part->bumpLowest);
    part->bumpHighest = std::max(height, high);
  }
}
DETIP_NATIVE(sub_82330DB0, entityAvatarPinataCursorCalcBumpiness);

// entityAvatarPinataCursorSetWedgeColour(inst, colour, immediate) (name proposed): every wedge aims for one packed
// colour, and for its alpha (WedgeTargetAlpha).
void entityAvatarPinataCursorSetWedgeColour(avatarInst_s* inst, uint32_t colour, int32_t immediate) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  for (entityAvatarPinataCursorWedge_s& wedge : part->wedges) {
    wedge.target.colour = Unpack(colour);
    wedge.target.alpha = WedgeTargetAlpha(part, wedge.target.colour.a, immediate);
  }
}
DETIP_NATIVE(sub_823318A0, entityAvatarPinataCursorSetWedgeColour);

// entityAvatarPinataCursorSetWedgeColours(inst, appearance, immediate) (name proposed): each wedge aims for its own
// packed colour of the eight the appearance starts with (copied byte by byte), and for its alpha (WedgeTargetAlpha).
void entityAvatarPinataCursorSetWedgeColours(avatarInst_s* wedge, const cursor::cursorCookieCutterAppearance_s* appearance, uint32_t carrying) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(wedge);
  const auto* colours = reinterpret_cast<const uint8_t*>(appearance);
  for (uint32_t i = 0; i < kCursorWedges; ++i) {
    entityAvatarPinataCursorWedge_s& target = part->wedges[i];
    target.target.colour.r = colours[i * 4 + 0];
    target.target.colour.g = colours[i * 4 + 1];
    target.target.colour.b = colours[i * 4 + 2];
    target.target.colour.a = colours[i * 4 + 3];
    target.target.alpha = WedgeTargetAlpha(part, target.target.colour.a, static_cast<int32_t>(carrying));
  }
}
DETIP_NATIVE(sub_82331A18, entityAvatarPinataCursorSetWedgeColours);

// The improved lighting's wedge lights (native only): how far above a wedge its light sits and how far it reaches.
constexpr float kWedgeLightHeight = 4.0f;
constexpr float kWedgeLightReach = 16.0f;
// Each wedge's share of its top's colour: sixteen wedges overlap round the ring, so together they make one soft ring of
// colour rather than a flood.
constexpr float kWedgeLightShare = 0.12f;

// entityAvatarPinataCursor_meInstDraw(inst, params): a cursor of this box with a ring above 0 draws its eight wedges:
// both its models made visible from the view's position, a clip plane set 3 above the ground (y = 3), and for each wedge
// with alpha above 0 both models drawn at the wedge in its colour and alpha, turned by its angle and stretched in y by
// its height over the height step (times 3.75). The clip planes are cleared afterwards. Returns 1.
int32_t entityAvatarPinataCursor_meInstDraw(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  if (!IsLocal(AsObj(inst))) {
    return 1;
  }
  if (!(part->size.current > 0.0f)) {
    return 1;
  }
  // The draw's light is the thread state the cursor captured for this frame (scene_obj_draw_params.h).
  const auto* state = reinterpret_cast<const entityAvatarPinataCursorThreadState_s*>(params->light.get());
  ml::mlRot_s rotation{0.0f, 0.0f, 0.0f};
  const scene::sceneObjDrawView_s* view = params->state;
  ml::mlVec scale = state->avatar.scale;
  const ml::mlVec* eye = &kOrigin;
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  if (view != nullptr) {
    eye = scene::sceneObjDrawViewGetCameraPos(view);
  } else if (camera->virtCam != nullptr) {
    eye = &camera->virtCam->pos;
  }
  gl::glModelSetAllVisible(part->modelSource, nullptr, 0u, eye);
  gl::glModelSetAllVisible(part->model, nullptr, 0u, eye);

  float* plane = render::UserClipPlane();
  *render::UserClipPlaneEnabled() = 1;
  plane[0] = kClipPlaneX;
  plane[1] = 1.0f;
  plane[2] = kClipPlaneX;
  plane[3] = kClipPlaneD;
  const ml::mlMtx44* matrices = view != nullptr ? scene::sceneObjDrawViewGetMatrices(view) : &camera->viewMtx;
  // The guest passes the draw's device as the clip argument; natively the planes go to the thread's model device.
  render::SetUserClipPlanes(matrices, matrices + 1, 0u);

  ml::mlColour_s colour = part->drawColour;
  float opaqueAlpha = kWedgeOpaqueAlpha;
  colour.a = WedgeAlphaByte(params->mode, state->wedges[0].current.alpha, opaqueAlpha, kAlphaToByte);
  model::modelInstSetOwnColour(part->model, Pack(colour));
  // Native only: the player's cursor colours give each wedge's base a colour of its own (cursor_colours.h), put in as
  // each is drawn, keeping the player colour's alpha.
  const std::optional<std::array<uint32_t, cursor::kCursorColourWedges>> bases = cursor::cursorColoursTokenBases(inst);
  ml::mlColour_s base = colour;
  uint32_t index = 0;
  for (const entityAvatarPinataCursorWedge_s& wedge : state->wedges) {
    const uint32_t wedgeIndex = index++;
    const float alpha = wedge.current.alpha;
    if (!(alpha > 0.0f)) {
      continue;
    }
    colour.r = wedge.current.colour.r;
    colour.g = wedge.current.colour.g;
    colour.b = wedge.current.colour.b;
    colour.a = WedgeAlphaByte(params->mode, alpha, opaqueAlpha, kAlphaToByte);
    model::modelInstSetOwnColour(part->modelSource, Pack(colour));
    const float height = wedge.current.height / state->wedgeHeightStep;
    rotation.y = wedge.turn;
    scale.y = height * kWedgeHeightScale;
    // Native only: the deferred renderer's improved lighting (Garden Lights) gives each wedge a small light in its top's
    // colour, so the ring colours the ground round it at night (docs/native_deferred.md 11.10), while Cursor Colour Glow is
    // on. Drawing only.
    const float wedgeLightAt[3] = {wedge.pos.x, wedge.pos.y + kWedgeLightHeight, wedge.pos.z};
    const float share = kWedgeLightShare * alpha / 255.0f;
    const float wedgeLightColour[3] = {colour.r * share, colour.g * share, colour.b * share};
    const bool colourGlow = render::quality::CursorColourGlow();
    if (colourGlow) {
      scenegraph::scenegraphDrawAddLight(wedgeLightAt, kWedgeLightReach, wedgeLightColour, true);
    }
    // Native only: the top glows in its colour under Ray Traced Lights (docs/native_sdl_raytracing.md 19). Drawing only.
    scenegraph::scenegraphDrawSetGlow(colourGlow);
    gl::glModelDrawPYRScaleVec(part->modelSource, &wedge.pos, &rotation, &scale, params->pass, view);
    scenegraph::scenegraphDrawSetGlow(false);
    if (bases) {
      const uint32_t own = (*bases)[wedgeIndex];
      base.r = static_cast<uint8_t>(own >> 24);
      base.g = static_cast<uint8_t>(own >> 16);
      base.b = static_cast<uint8_t>(own >> 8);
      model::modelInstSetOwnColour(part->model, Pack(base));
    }
    gl::glModelDrawPYRScaleVec(part->model, &wedge.pos, &rotation, &scale, params->pass, view);
    opaqueAlpha = kWedgeOpaqueAlpha;
  }
  render::DisableUserClipPlanes();
  return 1;
}
DETIP_NATIVE(sub_82331500, entityAvatarPinataCursor_meInstDraw);

// entityAvatarPinataCursor_meCursorThreadStateCapture(inst, state): the cursor's wedges, height step and spin copied for
// the render thread, then the avatar's state.
void entityAvatarPinataCursor_meCursorThreadStateCapture(const avatarInst_s* inst, avatar::avatarThreadState_s* state) {
  const entityAvatarPinataCursorInst_s* part = CursorAvatarOf(inst);
  auto* cursorState = reinterpret_cast<entityAvatarPinataCursorThreadState_s*>(state);
  cursorState->spin = part->rot.yaw;
  cursorState->wedgeHeightStep = part->height.defaultHeight;
  std::memcpy(cursorState->wedges, part->wedges, sizeof(part->wedges));
  avatar::_avatarThreadStateCapture(inst, state);
}
DETIP_NATIVE(sub_82331C18, entityAvatarPinataCursor_meCursorThreadStateCapture);

// entityAvatarPinataCursor_meCursorThreadStateSize(): the cursor's thread state's size (452 bytes on the guest).
int32_t entityAvatarPinataCursor_meCursorThreadStateSize() {
  return static_cast<int32_t>(sizeof(entityAvatarPinataCursorThreadState_s));
}
DETIP_NATIVE(sub_82331C98, entityAvatarPinataCursor_meCursorThreadStateSize);

}  // namespace detip::native::entity
