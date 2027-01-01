// fx_effect_pinata_reform, native: the shafts and particles of a pinata reforming (its constructor, tick, particles,
// destructor, stages and the shafts' draw), and the rainbow's fade hour the source map puts here. The shafts are drawn
// by hand on the game's device (docs/native_device_draw.md): the light pillar shaders over the shafts' vertex buffer,
// once a bit, added onto the scene.

#include <algorithm>
#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_d3dx.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 16;
constexpr int32_t kLastStage = 5;

constexpr float kRadius = 100.0f;                                  // 0x8215C72C
constexpr float kFactorARange = std::bit_cast<float>(0x3F333334u); // 0.70000005, 0x82161C2C
constexpr float kFactorALeast = 2.5f;                              // 0x820E75DC
constexpr float kFactorBRange = std::bit_cast<float>(0x3E99999Au); // 0.3, 0x8210AA10
constexpr float kSlow = std::bit_cast<float>(0x3F4CCCCDu);         // 0.8, 0x8204CCD0: the second factor's least, the shafts' shrink and the second phase's rate
constexpr float kSpreadMost = 800.0f;                              // 0x8210A9F0: also the spread's shrink a second
constexpr float kSpreadLeast = 300.0f;                             // 0x821614D4
constexpr float kSpreadGrow = 400.0f;                              // 0x8210AA04, a second

// The time of day of the scene's clock, as the rainbow's fade hour reads it.
constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);  // 1 / 86400, 0x82161198
constexpr float kHoursPerDay = 24.0f;                                // 0x821611D8
constexpr float kEvening = 18.0f;                                    // 0x8212B3E0
constexpr float kEveningEnd = std::bit_cast<float>(0x4199999Au);     // 19.2, 0x821611D4
constexpr float kMorningLead = std::bit_cast<float>(0x3DCCCCCDu);    // 0.1, 0x8215C720

// The shafts' mesh: two rings of nine points around the avatar (the ninth closes the ring), each point a pair of
// vertices (a position, texture coordinates and a colour, 24 bytes) one above the other: the lower ring from 15 below the
// ground (clear) to the ground (white), the upper from the ground (white) to 80 above it (clear). The texture runs half a
// repeat a point around, and -0.6 to 0, then 0 to 3.2, up.
constexpr uint32_t kShaftPoints = 9;
constexpr uint32_t kShaftRings = 2;
constexpr uint32_t kShaftUsage = 8;
constexpr float kShaftTurn = 0.125f;                                 // 0x821611F4, of a turn a point
constexpr float kShaftRepeat = 0.5f;                                 // 0x820CC70C, of the texture a point
constexpr float kShaftBelow = -15.0f;                                // 0x82161AB8
constexpr float kShaftAbove = 80.0f;                                 // 0x821616C8
constexpr float kShaftBelowV = std::bit_cast<float>(0xBF19999Au);    // -0.6, 0x82161ABC
constexpr float kShaftAboveV = std::bit_cast<float>(0x404CCCCDu);    // 3.2, 0x82161AB4
constexpr uint32_t kShaftWhite = 0xFFFFFFFFu;
constexpr uint32_t kShaftClear = 0x00FFFFFFu;

// A shaft vertex: g_declPos3UvColor's (the colour's alpha in the high byte).
using ShaftVertex = render::renderPos3UvColour_s;

// The shafts' draw: their render state (additive, the alpha test above 5 / 255, no Z writes, the texture repeating), the
// primitive and its vertices a bit (both rings' pairs, as one strip).
constexpr float kShaftAlphaReference = std::bit_cast<float>(0x3CA0A0A1u);  // 5 / 255, 0x82161A68
constexpr uint32_t kBlendOne = 1;                                         // D3DBLEND_ONE
constexpr uint32_t kBlendSrcAlpha = 6;                                    // D3DBLEND_SRCALPHA
constexpr uint32_t kBlendOpAdd = 0;
constexpr uint32_t kBlendOpRevSubtract = 4;                               // the alpha's (with separate alpha on)
constexpr uint32_t kShaftStencilMode = 2;                                 // +10568's low bits
constexpr uint32_t kShaftStride = sizeof(ShaftVertex);
constexpr uint32_t kShaftVertices = kShaftRings * kShaftPoints * 2;

// The avatar's scenegraph instance, which holds its bits.
scenegraph::scenegraphInst_s* Scenegraph(avatar::avatarInst_s* avatar) {
  return gl::glModelGetScenegraphInst(avatar::avatarInstGetModel(avatar));
}

void PreDrawSetupSlot([[maybe_unused]] effectBase* effect, [[maybe_unused]] gpu::D3DDevice* device) {
  effectPinataReform__preDrawSetup();
}

// The message slot: the evolve effect's sendMsg (sub_824C4390) on the reform's avatar.
void ForgetAvatarSlot(effectBase* effect, const obj::objMsg_s* msg) {
  ForgetRemovedAvatar(&EffectAs<effectPinataReform>(effect)->avatar, msg);
}

}  // namespace

// effectPinataReform's vtable (0x821376D4): its draw set up and draw, and the evolve effect's sendMsg.
const effectFuncs_s* effectPinataReformGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataReform__scalar_deleting_dtor>, TickSlot<effectPinataReform__tick>, PreDrawSetupSlot, DrawSlot<effectPinataReform__draw>, ForgetAvatarSlot});
  return table;
}

// effectPinataReform::preDrawSetup() (lightPillarEffectBegin): the shafts' render state on the game's device: no Z
// writes, blending on and additive (source alpha onto the scene; the alpha one and one by reverse subtraction, which
// counts only with separate alpha on), the alpha test on above 5 / 255, the stencil mode word 2, and s0 repeating both
// ways (its address fields cleared).
void effectPinataReform__preDrawSetup() {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  render::renderDeviceSetDepthWrite(device, 0);
  render::renderDeviceSetAlphaBlendEnable(device, 1);
  render::renderDeviceSetAlphaTestEnable(device, 1);
  render::renderDeviceSetAlphaRef(device, kShaftAlphaReference);
  render::renderDeviceSetBlendOp(device, kBlendOpAdd);
  render::renderDeviceSetSrcBlend(device, kBlendSrcAlpha);
  render::renderDeviceSetDestBlend(device, kBlendOne);
  render::renderDeviceSetSrcBlendAlpha(device, kBlendOne);
  render::renderDeviceSetDestBlendAlpha(device, kBlendOne);
  render::renderDeviceSetBlendOpAlpha(device, kBlendOpRevSubtract);
  render::renderDeviceSetStencilMode(device, kShaftStencilMode);
  render::renderDeviceSetSampling(device, 0, render::kLinearWrap);
}
DETIP_NATIVE(sub_824C5BC0, effectPinataReform__preDrawSetup);

// effectPinataReform::draw(this) (lightPillarEffectDraw): while the shafts show, the light pillar shaders and
// declaration, PS c0 the two scrolling phases and the shafts' scale (the texture's move and the alpha's), the second
// texture on s0 and the shafts' vertex buffer as stream 0; then for each bit the mesh scaled by its two factors (the
// first across, the second up) at its position and drawn as one strip, through the last frame's camera.
void effectPinataReform__draw(effectPinataReform* self) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr || self->shafts == 0) {
    return;
  }
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kLightPillarVertexShader));
  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kPos3UvColour));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kLightPillarPixelShader));
  const float c0[4] = {self->phaseA, self->phaseB, self->shaftScale, 0.0f};
  render::renderDeviceSetPixelShaderConstantF(device, 0, c0, 1);
  db::dbTextureSetTextureAnimated(self->textureB, 0);
  render::renderDeviceSetStreamSource(device, 0, self->vertexBuffer, 0, kShaftStride);
  for (int32_t i = 0; i < self->bitCount; ++i) {
    const effectPinataReformBit_s& bit = self->bits[i];
    ml::mlMtx44 world;
    d3dx::D3DXMatrixScaling(&world, bit.factorA, bit.factorB, bit.factorA);
    world.m[3][0] = bit.position.x;
    world.m[3][1] = bit.position.y;
    world.m[3][2] = bit.position.z;
    render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, &world);
    render::renderDeviceDrawVertices(device, render::kPrimitiveTriangleStrip, 0, kShaftVertices);
  }
}
DETIP_NATIVE(sub_824C5CF8, effectPinataReform__draw);

// effectPinataReform::`scalar deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectPinataReform* effectPinataReform__scalar_deleting_dtor(effectPinataReform* self, uint32_t flags) {
  return DeletingDestructor(effectPinataReform__dtor, self, flags);
}
DETIP_NATIVE(sub_824C58D0, effectPinataReform__scalar_deleting_dtor);

// effectPinataReform::~effectPinataReform(this): its bits and particles freed, its two textures closed and its vertex
// buffer released, then the base.
void effectPinataReform__dtor(effectPinataReform* self) {
  effectPinataReformBit_s* bits = self->bits;
  self->base.vtable = effectPinataReformGetFuncs();
  if (bits != nullptr) {
    gl::glMemFree(bits);
  }
  CloseAsset(self->textureA);
  CloseAsset(self->textureB);
  ReleaseResource(self->vertexBuffer.get());
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C5920, effectPinataReform__dtor);

// effectPinataReform::setStage(this, stage): the particles made on the first call, then a new stage starts the shafts
// over: stages 1, 2 and 4 show them without growth at scale 0, stages 3 and 5 grow them at scale 1. Returns 1 without
// an avatar (nothing done), else 0.
int32_t effectPinataReform__setStage(effectPinataReform* self, int32_t stage) {
  if (self->avatar == nullptr) {
    return 1;
  }
  if (self->particlesMade == 0) {
    effectPinataReform__initParticles(self);
  }
  if (self->stage == stage) {
    return 0;
  }
  self->stage = stage;
  switch (stage) {
    case 1:
    case 2:
    case 4:
      self->shafts = 1;
      self->shaftsGrow = 0;
      self->shaftScale = 0.0f;
      break;
    case 3:
    case 5:
      self->shafts = 1;
      self->shaftsGrow = 1;
      self->shaftScale = 1.0f;
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_824C5E50, effectPinataReform__setStage);

// effectPinataRainbowSetFadeHour(rainbow) (name proposed; the source map lists it here, it is the rainbow's and the
// weather controller calls it): the hour the rainbow fades from the hour of the scene's clock: before 18 the hour plus
// what is left to 19.2, else the hour less 0.1.
void effectPinataRainbowSetFadeHour(effectPinataRainbow* rainbow) {
  const pinata::pinataClockState_s* clock = app::appSceneGetClockState(rainbow->base.scene);
  const float days = pinata::pinataClockStateGetSecondsOfDay(clock) * kSecondsToDays;
  const float hour = days * kHoursPerDay;
  if (hour < kEvening) {
    const float left = kEveningEnd - days * kHoursPerDay;
    rainbow->endHour = left + hour;
    return;
  }
  rainbow->endHour = days * kHoursPerDay - kMorningLead;
}
DETIP_NATIVE(sub_824C5688, effectPinataRainbowSetFadeHour);

// effectPinataReform_meCreateShaftVertices() (sub_824C61F0): the shafts' mesh (above) in a new vertex buffer of 864
// bytes, written and unlocked.
gpu::D3DVertexBuffer* effectPinataReformCreateVertexBuffer() {
  gpu::D3DVertexBuffer* buffer = render::renderCreateVertexBuffer(kShaftRings * kShaftPoints * 2 * sizeof(ShaftVertex), kShaftUsage, 0);
  auto* out = static_cast<uint8_t*>(render::renderLockVertexBuffer(buffer));
  struct Ring {
    float lowY, highY, lowV, highV;
    uint32_t lowColour, highColour;
  };
  constexpr Ring kRings[kShaftRings] = {{kShaftBelow, 0.0f, kShaftBelowV, 0.0f, kShaftClear, kShaftWhite}, {0.0f, kShaftAbove, 0.0f, kShaftAboveV, kShaftWhite, kShaftClear}};
  for (const Ring& ring : kRings) {
    for (uint32_t point = 0; point < kShaftPoints; ++point) {
      const float step = static_cast<float>(point);
      const float angle = step * kShaftTurn * ml::kTwoPi;
      const float sine = math::mathSin(angle);
      const float cosine = math::mathCos(angle);
      const float u = step * kShaftRepeat;
      const ShaftVertex pair[2] = {{sine, ring.lowY, -cosine, u, ring.lowV, ring.lowColour}, {sine, ring.highY, -cosine, u, ring.highV, ring.highColour}};
      std::memcpy(out, pair, sizeof(pair));
      out += sizeof(pair);
    }
  }
  render::renderUnlockVertexBuffer(buffer);
  return buffer;
}
DETIP_NATIVE(sub_824C61F0, effectPinataReformCreateVertexBuffer);

// effectPinataReform::effectPinataReform(this, scene, avatar, aid, aidB): the reform effect of an avatar, with its two
// textures opened (aidB's first), an entry for each of the avatar's scenegraph bits with two random factors (2.5 to
// 3.2 and 0.8 to 1.1) and room for 32 particles each, and its vertex buffer. It starts at no stage, without
// particles or shafts, radius 100 and any distance. Returns this.
effectPinataReform* effectPinataReform__effectPinataReform(effectPinataReform* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* aid, const char* aidB) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->avatar = avatar;
  self->base.vtable = effectPinataReformGetFuncs();
  self->textureA = static_cast<db::dbTexture_s*>(asset::assetManOpen(aidB));
  self->textureB = static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
  const int32_t count = Scenegraph(avatar)->bitParamsSize;
  self->bitCount = count;
  const uint32_t bitBytes = sizeof(effectPinataReformBit_s) + kReformBitParticles * sizeof(effectPinataReformParticle_s);
  effectPinataReformBit_s* bits = static_cast<effectPinataReformBit_s*>(gl::glMemAlloc(static_cast<uint32_t>(count) * bitBytes));
  self->bits = bits;
  const int32_t entries = self->bitCount;
  effectPinataReformParticle_s* particles = reinterpret_cast<effectPinataReformParticle_s*>(bits + entries);
  if (entries > 0) {
    for (int32_t bit = 0; bit < self->bitCount; ++bit) {
      self->bits[bit].particles = particles;
      const float a = RandomUnit();
      self->bits[bit].factorA = a * kFactorARange + kFactorALeast;
      const float b = RandomUnit();
      particles += kReformBitParticles;
      self->bits[bit].factorB = b * kFactorBRange + kSlow;
    }
  }
  gpu::D3DVertexBuffer* vertexBuffer = effectPinataReformCreateVertexBuffer();
  self->vertexBuffer = vertexBuffer;
  const uint32_t flags = self->base.flags | kEffectAnyDistance;
  self->stage = 0;
  self->particlesMade = 0;
  self->shafts = 0;
  self->shaftsGrow = 0;
  self->spread = 0.0f;
  self->base.flags = flags;
  self->shaftScale = 0.0f;
  self->phaseA = 0.0f;
  self->phaseB = 0.0f;
  self->base.radius = kRadius;
  return self;
}
DETIP_NATIVE(sub_824C56F0, effectPinataReform__effectPinataReform);

// effectPinataReform::tick(this, dt): over (1) without an avatar. With particles, each bit's position is read again
// from the avatar's scenegraph while the shafts do not grow, and the spread closes at 800 a second down to 300 while
// they grow, else opens at 400 a second up to 800. With shafts, a growing shaft shrinks at 0.8 a second; once it is
// gone the effect is over (1) at the last stage, else the shafts go; shafts not growing fade in at 0.5 a second up to
// 1. Then two phases scroll at 0.5 and 0.8 a second, wrapping past 0. The effect follows the avatar. Returns 0 while it
// lasts.
int32_t effectPinataReform__tick(effectPinataReform* self, float dt) {
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr) {
    return 1;
  }
  if (self->particlesMade != 0) {
    const scenegraph::scenegraphInst_s* scenegraph = Scenegraph(avatar);
    const ml::mlMtx44* matrix = avatar::avatarInstGetMtx(avatar);
    ml::mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    for (int32_t bit = 0; bit < self->bitCount; ++bit) {
      if (self->shaftsGrow == 0) {
        scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, bit, matrix, &self->bits[bit].position);
      }
    }
  }
  if (self->particlesMade != 0) {
    const float spread = self->spread;
    float next;
    if (self->shaftsGrow != 0) {
      const float closed = spread - dt * kSpreadMost;
      next = std::max(closed, kSpreadLeast);
    } else {
      const float opened = spread + dt * kSpreadGrow;
      next = std::min(kSpreadMost, opened);
    }
    self->spread = next;
  }
  if (self->shafts != 0) {
    const float scale = self->shaftScale;
    if (self->shaftsGrow != 0) {
      const float shrunk = scale - dt * kSlow;
      self->shaftScale = shrunk;
      if (!(shrunk > 0.0f)) {
        if (self->stage == kLastStage) {
          return 1;
        }
        self->shaftScale = 0.0f;
        self->shafts = 0;
      }
    } else {
      const float grown = dt * 0.5f + scale;
      self->shaftScale = std::min(1.0f, grown);
    }
    const float phaseA = dt * 0.5f + self->phaseA;
    const float phaseB = self->phaseB + dt * kSlow;
    self->phaseA = phaseA;
    self->phaseB = phaseB;
    if (!(phaseA <= 0.0f)) {
      self->phaseA = phaseA - 1.0f;
    }
    if (!(phaseB <= 0.0f)) {
      self->phaseB = phaseB - 1.0f;
    }
  }
  avatar::avatarPosGet(self->avatar, &self->base.pos);
  return 0;
}
DETIP_NATIVE(sub_824C59E8, effectPinataReform__tick);

// effectPinataReform::initParticles(this): each bit's 32 particles placed at the bit's position (from the avatar's
// scenegraph) moved by a random 2 across, 6 up and down and 2 deep, each with a random drift of up to 3 a way on every
// axis. The particles are made.
void effectPinataReform__initParticles(effectPinataReform* self) {
  avatar::avatarInst_s* avatar = self->avatar;
  const int32_t count = self->bitCount;
  const ml::mlMtx44* matrix = avatar::avatarInstGetMtx(avatar);
  const scenegraph::scenegraphInst_s* scenegraph = Scenegraph(avatar);
  if (count > 0) {
    ml::mlVec position;
    for (int32_t bit = 0; bit < self->bitCount; ++bit) {
      scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, bit, matrix, &position);
      for (uint32_t index = 0; index < kReformBitParticles; ++index) {
        effectPinataReformParticle_s& particle = self->bits[bit].particles[index];
        particle.pos = position;
        particle.pos.x = RandomUnit() * 4.0f + particle.pos.x - 2.0f;
        particle.pos.y = particle.pos.y + RandomUnit() * 12.0f - 6.0f;
        particle.pos.z = RandomUnit() * 4.0f + particle.pos.z - 2.0f;
        particle.drift.x = RandomUnit() * 6.0f - 3.0f;
        particle.drift.y = RandomUnit() * 6.0f - 3.0f;
        particle.drift.z = RandomUnit() * 6.0f - 3.0f;
      }
    }
  }
  self->particlesMade = 1;
}
DETIP_NATIVE(sub_824C5F30, effectPinataReform__initParticles);

}  // namespace detip::native::fx
