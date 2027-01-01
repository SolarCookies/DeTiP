// fx_effect_pinata_wake, native: the wake a swimming pinata leaves: a perturbation effect fed a trail of sixteen points
// sampled behind the pinata, more often the faster it goes, each ring growing as it ages (its constructor, tick, draw set
// up and draw: a strip on the water through the flat effects' distortion, fx_effect_perturbation_draw.h).

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_effect/fx_effect_perturbation_draw.h"
#include "game/fx/fx_effect/fx_effect_predraw.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/render/render_device.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/actor/actor_support.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 7;
constexpr uint32_t kNoColour = 0xFFFFFFFFu;
constexpr uint32_t kWakeColour = 0xFF262626u;
constexpr uint32_t kBodyFlagMakesWake = 99;  // the pinata body's flag byte (+1139) set while it may leave a wake

constexpr float kBaseAmount = std::bit_cast<float>(0x3CF5C28Fu);    // 0.03, 0x82161830, the perturbation's own value
constexpr float kWakeAmount = std::bit_cast<float>(0x3C23D70Au);    // 0.01, 0x820E62A4
constexpr float kSpeedSampleTime = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC, seconds; also between points when still
constexpr float kFastSampleTime = std::bit_cast<float>(0x3DCCCCCDu);   // 0.1, 0x8215C720, seconds between points at full speed
constexpr float kWaterLevel = std::bit_cast<float>(0xC0333333u);    // -2.8, 0x821617F4, the height of every point
constexpr float kScrollRate = std::bit_cast<float>(0x3ECCCCCDu);    // 0.4, 0x820C9F6C, a second
constexpr float kGrowth = std::bit_cast<float>(0x3E99999Au);        // 0.3, 0x8210AA10, of the speed a second; also the scroll's step

constexpr ml::mlVec kZeroVector{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760

// The strip's draw: the least length of a segment that is pushed sideways by its ring's size (0x820E62A4), the alpha
// ramp over the points (its step 2 / 15 a point, 0x820E6F80 and 0x821614D8, at most 1), its byte (half of it times 255,
// 0x820CC70C and 0x82161110), and the texture's step along the strip (0.3 a point, kGrowth).
constexpr float kMinSegment = std::bit_cast<float>(0x3C23D70Au);  // 0.01
constexpr float kAlphaStep = 2.0f;
constexpr float kFifteenth = std::bit_cast<float>(0x3D888889u);   // 0.06666667
constexpr float kAlphaHalf = 0.5f;
constexpr float kByteMax = 255.0f;
constexpr uint32_t kWhite = 0x00FFFFFFu;
constexpr uint32_t kStripVertices = (kWakePointCount - 1) * 2;
constexpr uint32_t kTriangleStrip = render::kPrimitiveTriangleStrip;

// The wake's samplers: the distortion map and the colour texture repeat along the strip (v wraps) and clamp across it.
constexpr render::Sampling kStripSampling{render::Address::kClampToEdge, render::Address::kWrap};

// The box the trail's points span in x and z, grown by a point with fsel as the original does.
struct TrailBox {
  float minX;
  float minZ;
  float maxX;
  float maxZ;

  void Add(float x, float z) {
    minX = std::min(minX, x);
    minZ = std::min(minZ, z);
    maxX = std::max(x, maxX);
    maxZ = std::max(z, maxZ);
  }
};

// The pinata's speed measured over the last 0.2 seconds or more of horizontal travel.
void SampleSpeed(effectPinataWake* self, const ml::mlVec& pos, float dt) {
  const float total = dt + self->speedTime;
  self->speedTime = total;
  if (!(total > kSpeedSampleTime)) {
    return;
  }
  self->speed = DistanceXZ(self->lastPos, pos) / total;
  self->speedTime = 0.0f;
  self->lastPos = pos;
}

// A new trail point at the pinata (at the water's height), the older ones moved one on, the oldest dropped. It is
// marked when the pinata's body is under water (its hit's water test), moving fast enough and flagged to leave a wake; while any point is marked the effect is shown, its
// bounds the box of the trail and its texture's scroll steps on, else it is hidden.
void AddTrailPoint(effectPinataWake* self, float x, float z) {
  effectBase& base = self->perturbation.base;
  const auto* body = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(self->perturbation.actor)->body.get());
  TrailBox box{x, z, x, z};
  for (uint32_t index = kWakePointCount - 1; index > 0; --index) {
    self->points[index] = self->points[index - 1];
    box.Add(self->points[index].pos.x, self->points[index].pos.z);
  }
  effectPinataWakePoint_s& newest = self->points[0];
  const float speed = self->speed;
  newest.pos = {x, kWaterLevel, z};
  newest.size = 2.0f;
  bool shown = false;
  if (speed > 5.0f && body->actorBody._hit.water.isUnderWater != 0 && body->flags[kBodyFlagMakesWake] != 0) {
    newest.marked = 1;
    shown = true;
  } else {
    newest.marked = 0;
    for (const effectPinataWakePoint_s& point : self->points) {
      if (point.marked != 0) {
        shown = true;
        break;
      }
    }
  }
  if (!shown) {
    base.visible = 0;
    base.flags |= kEffectHidden;
    return;
  }
  self->scroll -= kGrowth;
  const ml::mlVec low{box.minX, kWaterLevel, box.minZ};
  const ml::mlVec high{box.maxX, kWaterLevel, box.maxZ};
  base.pos = (low + high) * 0.5f;
  base.radius = Distance(low, high);
  base.flags &= ~kEffectHidden;
}

void PreDrawSetupSlot(effectBase* effect, gpu::D3DDevice* device) {
  effectPinataWake__preDrawSetup(EffectAs<effectPinataWake>(effect), device);
}

}  // namespace

// effectPinataWake's vtable (0x82137724): the perturbation's deleting destructor and sendMsg.
const effectFuncs_s* effectPinataWakeGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPerturbation__scalar_deleting_dtor>, TickSlot<effectPinataWake__tick>, PreDrawSetupSlot, DrawSlot<effectPinataWake__draw>, SendMsgSlot<effectPerturbation__sendMsg>});
  return table;
}

// effectPinataWake::preDrawSetup(this, device) (distortionTrailEffectBegin): the flat effects' set up, then the
// distortion map and the colour texture repeating along the strip (their v wraps), the world vertex shader and the flat
// effects' declaration. The original sets up the game's device whatever it is handed.
void effectPinataWake__preDrawSetup([[maybe_unused]] effectPinataWake* self, gpu::D3DDevice* passed) {
  effectPerturbation__generalSetup(0, passed);
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  render::renderDeviceSetSampling(device, 0, kStripSampling);
  render::renderDeviceSetSampling(device, 2, kStripSampling);
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kFlatDistortWorldVertexShader));
  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kPos3UvColour2));
}
DETIP_NATIVE(sub_824C7F58, effectPinataWake__preDrawSetup);

// effectPinataWake::draw(this) (distortionTrailEffectDraw): its strength in PS c0, its distortion map on s0 and its
// colour texture (when it has one) on s2, the world pixel shader; then a strip of two vertices a trail point, the first
// fifteen points each pushed both ways across the segment to the next by its ring's size (a segment shorter than 0.01
// pushed by itself, clear). A marked point's alpha ramps from the tail (none) up to whole by the eighth point from it;
// an unmarked one is clear. colour1 the highlight tint (none without a colour texture); u 0 and 1 across, v the scroll
// and 0.3 a point along. Drawn through the last frame's camera with predication.
void effectPinataWake__draw(effectPinataWake* self) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  effectPerturbation& perturbation = self->perturbation;
  const float c0[4] = {perturbation.amount, 0.0f, 0.0f, 0.0f};
  render::renderDeviceSetPixelShaderConstantF(device, 0, c0, 1);
  db::dbTextureSetTextureAnimated(perturbation.perturbationTexture, 0);
  uint32_t colour1 = 0;
  if (perturbation.colourTexture != nullptr) {
    db::dbTextureSetTextureAnimated(perturbation.colourTexture, 2);
    colour1 = perturbation.highlightTint;
  }
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kFlatDistortWorldPixelShader));
  render::renderPos3UvColour2_s strip[kStripVertices];
  const float scroll = self->scroll;
  int32_t fromTail = static_cast<int32_t>(kWakePointCount) - 2;
  for (uint32_t i = 0; i + 1 < kWakePointCount; ++i, --fromTail) {
    const effectPinataWakePoint_s& point = self->points[i];
    const effectPinataWakePoint_s& next = self->points[i + 1];
    const ml::mlVec step = next.pos - point.pos;
    const float length = LengthXZ(step);
    float acrossX = step.z;
    float acrossZ = step.x;
    uint32_t colour0 = kWhite;
    if (length > kMinSegment) {
      const float share = point.size / length;
      acrossX *= share;
      acrossZ *= share;
      if (point.marked != 0) {
        const float ramp = (static_cast<float>(fromTail) * kAlphaStep) * kFifteenth;
        const float alpha = std::min(ramp, 1.0f);
        colour0 = (static_cast<uint32_t>(LowByteTowardZero((alpha * kAlphaHalf) * kByteMax)) << 24) | kWhite;
      }
    }
    const float v = scroll + static_cast<float>(i) * kGrowth;
    strip[i * 2] = {point.pos.x - acrossX, point.pos.y, point.pos.z + acrossZ, 0.0f, v, colour0, colour1};
    strip[i * 2 + 1] = {point.pos.x + acrossX, point.pos.y, point.pos.z - acrossZ, 1.0f, v, colour0, colour1};
  }
  render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, nullptr);
  effectPerturbation__drawWithPredication(kTriangleStrip, kStripVertices, strip);
}
DETIP_NATIVE(sub_824C8010, effectPinataWake__draw);

// effectPinataWake::effectPinataWake(this, scene, texture, texture2, avatar): the perturbation base set up (inlined),
// then the wake's own colour and every trail point at the avatar, unmarked with no ring, drawn at any distance.
// Returns this.
effectPinataWake* effectPinataWake__effectPinataWake(effectPinataWake* self, app::appScene_s* scene, db::dbTexture_s* texture, db::dbTexture_s* texture2, avatar::avatarInst_s* avatar) {
  effectPerturbation& perturbation = self->perturbation;
  effectBase__effectBase(&perturbation.base, scene, kEffectList);
  perturbation.base.vtable = effectPerturbationGetFuncs();
  perturbation.amount = kBaseAmount;
  perturbation.size = 1.0f;
  perturbation.actor = avatar;
  perturbation.startSize = 1.0f;
  perturbation.base.pos = kZeroVector;
  perturbation.sizeChange = 0.0f;
  perturbation.perturbationFlags = 0;
  perturbation.lifetime = -1.0f;
  perturbation.tint = kNoColour;
  perturbation.fadeStart = 0.0f;
  perturbation.highlightTint = kNoColour;
  perturbation.age = 0.0f;
  perturbation.gravity = 0.0f;
  perturbation.aspect = 1.0f;
  perturbation.velocity = {};
  perturbation.perturbationTexture = texture;
  perturbation.colourTexture = texture2;
  perturbation.base.vtable = effectPinataWakeGetFuncs();
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  self->sampleTime = 0.0f;
  self->scroll = 0.0f;
  self->speed = 0.0f;
  perturbation.highlightTint = kWakeColour;
  perturbation.amount = kWakeAmount;
  perturbation.base.flags |= kEffectAnyDistance;
  for (effectPinataWakePoint_s& point : self->points) {
    point.size = 0.0f;
    point.marked = 0;
    point.pos = pos;
  }
  return self;
}
DETIP_NATIVE(sub_824C78D0, effectPinataWake__effectPinataWake);

// effectPinataWake::tick(this, dt): ends (1) once its pinata has gone. Otherwise the pinata's speed is sampled, a new
// trail point is added every 0.2 to 0.1 seconds (by speed from 0 to 50), the texture scrolls back 0.4 a second
// (wrapping at -1), and every ring grows by 0.3 of the speed a second. Returns 0.
int32_t effectPinataWake__tick(effectPinataWake* self, float dt) {
  avatar::avatarInst_s* avatar = self->perturbation.actor;
  if (avatar == nullptr) {
    return 1;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  SampleSpeed(self, pos, dt);
  const float sinceLast = self->sampleTime + dt;
  self->sampleTime = sinceLast;
  const float every = ml::mlMap(self->speed, 0.0f, 50.0f, kSpeedSampleTime, kFastSampleTime);
  if (sinceLast > every) {
    self->sampleTime = sinceLast - every;
    AddTrailPoint(self, pos.x, pos.z);
  }
  const float scrolled = self->scroll - dt * kScrollRate;
  self->scroll = scrolled;
  if (!(scrolled > -1.0f)) {
    self->scroll = scrolled + 1.0f;
  }
  for (effectPinataWakePoint_s& point : self->points) {
    point.size += self->speed * dt * kGrowth;
  }
  return 0;
}
DETIP_NATIVE(sub_824C7A30, effectPinataWake__tick);

}  // namespace detip::native::fx
