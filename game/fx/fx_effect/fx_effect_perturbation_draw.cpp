// fx_effect_perturbation_draw, native: the perturbation family's draw (see the header and docs/native_device_draw.md):
// the device set up the flat effects share, their textures and shaders, the quads they are drawn with, and the draws of
// effectPerturbation and of an emitter's distortion particles. Everything goes through the game's device by hand
// (render_device_draw.h), which turns each draw into a record of the renderer's port of the flat distortion shaders.

#include "game/fx/fx_effect/fx_effect_perturbation_draw.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx.h"
#include "game/fx/fx_effect/fx_effect_predraw.h"
#include "game/fx/fx_pending.h"
#include "game/fx/fx_support.h"
#include "game/render/render_device.h"
#include "ml/ml_d3dx.h"
#include "ml/ml_mtx.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

using render::renderPos3UvColour2_s;

constexpr float kMinLength = 0.001f;        // 0x8204A4A0, below which a quad's axis keeps its length
constexpr float kScreenSizeShare = 0.1f;    // 0x8215C720, of the size, the screen space quad's half width
constexpr float kAlphaReference = 4.0f / 255.0f;  // 0.015686275

constexpr uint32_t kQuadList = render::kPrimitiveQuadList;
constexpr uint32_t kQuadVertices = 4;

// The Xbox 360's D3DBLEND and D3DBLENDOP numbers the set up writes.
constexpr uint32_t kBlendSrcAlpha = 6;
constexpr uint32_t kBlendInvSrcAlpha = 7;
constexpr uint32_t kBlendOpAdd = 0;

// The samplers: the distortion map, the scene's colour and the colour texture.
constexpr uint32_t kSamplerPerturbation = 0;
constexpr uint32_t kSamplerScene = 1;
constexpr uint32_t kSamplerColour = 2;

// The emitter flags choosing its particles' quads (the emitter's +32): a billboard each, or a quad along its velocity;
// with neither, each particle is the screen quad under its own scale, rotation and position.
constexpr uint32_t kEmitterDistortionBillboard = 0x800;
constexpr uint32_t kEmitterDistortionAlignVelocity = 0x1000;

// The static quads the flat effects copy (0x82BF1D40 on the screen, 0x82BF1DB0 on the ground): corners at plus and
// minus a half, the uv (0, 1), (1, 1), (1, 0), (0, 0); the colours written in before each draw.
constexpr renderPos3UvColour2_s kScreenQuad[kQuadVertices] = {
    {-0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0, 0},
    {0.5f, -0.5f, 0.0f, 1.0f, 1.0f, 0, 0},
    {0.5f, 0.5f, 0.0f, 1.0f, 0.0f, 0, 0},
    {-0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0, 0},
};
constexpr renderPos3UvColour2_s kGroundQuad[kQuadVertices] = {
    {-0.5f, 0.0f, -0.5f, 0.0f, 1.0f, 0, 0},
    {0.5f, 0.0f, -0.5f, 1.0f, 1.0f, 0, 0},
    {0.5f, 0.0f, 0.5f, 1.0f, 0.0f, 0, 0},
    {-0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 0, 0},
};

// What the last flat draw bound (g_flatEffectShaderCache 0x82C3AEE4, g_flatEffectTex0Cache 0x82C3ADFC and
// g_flatEffectTex2Cache 0x82C3ACCC), cleared by the set up.
enum class FlatShaders : uint32_t { kNone, kWorld, kScreen };
struct FlatCache {
  FlatShaders shaders = FlatShaders::kNone;
  db::dbTexture_s* perturbationTexture = nullptr;
  db::dbTexture_s* colourTexture = nullptr;
};

FlatCache& Cache() {
  static FlatCache cache;
  return cache;
}

// A quad's colours written into all four of its vertices.
void SetColours(renderPos3UvColour2_s (&quad)[kQuadVertices], uint32_t colour0, uint32_t colour1) {
  for (renderPos3UvColour2_s& vertex : quad) {
    vertex.colour0 = colour0;
    vertex.colour1 = colour1;
  }
}

// One vertex of a built quad.
void WriteVertex(renderPos3UvColour2_s* vertex, const ml::mlVec& at, float u, float v, uint32_t colour0, uint32_t colour1) {
  *vertex = {at.x, at.y, at.z, u, v, colour0, colour1};
}

// The main camera's position, the origin without one.
ml::mlVec CameraPos() {
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  return camera != nullptr ? camera->pos : ml::mlVec{0.0f, 0.0f, 0.0f};
}

// A float the original stores as a colour byte: toward zero, its low byte.
uint32_t ColourByte(float value) {
  return LowByteTowardZero(value);
}

// A particle's colour as a D3DCOLOR: its fade's first four channels are red, green, blue and alpha (0 to 255).
uint32_t ParticleColour(const fxNextGenParticle_s& particle) {
  const float* const channel = particle.fade.current;
  return (ColourByte(channel[3]) << 24) | (ColourByte(channel[0]) << 16) | (ColourByte(channel[1]) << 8) | ColourByte(channel[2]);
}

// A colour passed as r, g, b, a bytes, turned to a, r, g, b as the original does byte by byte.
uint32_t AlphaFirst(uint32_t rgba) {
  return (rgba >> 8) | (rgba << 24);
}

// PS c0: the distortion's strength in x.
void SetStrength(gpu::D3DDevice* device, float strength) {
  const float c0[4] = {strength, 0.0f, 0.0f, 0.0f};
  render::renderDeviceSetPixelShaderConstantF(device, 0, c0, 1);
}

// PS c5 for a draw across the whole screen: u less nothing, at most 1.
void SetWholeScreenClamp(gpu::D3DDevice* device) {
  const float c5[4] = {0.0f, 1.0f, 0.0f, 0.0f};
  render::renderDeviceSetPixelShaderConstantF(device, 5, c5, 1);
}

// The vertices drawn by hand: BeginVertices' space filled, then ended. Nothing with the screen effects option off (the
// effect's own state moved on as usual before it; render_device.h).
void DrawVertices(gpu::D3DDevice* device, uint32_t primitive, uint32_t count, const renderPos3UvColour2_s* vertices) {
  if (!render::renderDeviceScreenEffects()) {
    return;
  }
  void* const space = render::renderDeviceBeginVertices(device, primitive, count, sizeof(renderPos3UvColour2_s));
  if (space != nullptr) {
    std::memcpy(space, vertices, size_t{count} * sizeof(renderPos3UvColour2_s));
    render::renderDeviceEndVertices(device);
  }
}

}  // namespace

// effectPerturbation::generalSetup(isEmitter, device) (flatEffectBeginState): the stencil mode 0; blending on, source
// alpha and one less source alpha, added; the alpha test on above 4 / 255 (its compare left as it is); depth on, tested
// where there is a depth buffer, not written (an emitter's and a sprite's branches end the same); the scene's colour on
// s1, clamped and point sampled, s0 and s2 clamped and linear; the flat effects' vertex declaration; and the caches of
// what was bound cleared. The original sets up the game's device whatever it is handed.
void effectPerturbation__generalSetup([[maybe_unused]] uint32_t isEmitter, [[maybe_unused]] gpu::D3DDevice* passed) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  render::renderDeviceSetStencilMode(device, 0);
  render::renderDeviceSetBlendOp(device, kBlendOpAdd);
  render::renderDeviceSetSrcBlend(device, kBlendSrcAlpha);
  render::renderDeviceSetDestBlend(device, kBlendInvSrcAlpha);
  render::renderDeviceSetAlphaBlendEnable(device, 1);
  render::renderDeviceSetAlphaTestEnable(device, 1);
  render::renderDeviceSetAlphaRef(device, kAlphaReference);
  render::renderDeviceSetDepthEnable(device, 1);
  render::renderDeviceSetDepthTest(device, render::renderDeviceHasDepthBuffer(device));
  render::renderDeviceSetDepthWrite(device, 0);
  render::renderDeviceSetSceneColourTexture(device, kSamplerScene, render::kPointClamp);
  render::renderDeviceSetSampling(device, kSamplerPerturbation, render::kLinearClamp);
  render::renderDeviceSetSampling(device, kSamplerColour, render::kLinearClamp);
  Cache() = {};
  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kPos3UvColour2));
}
DETIP_NATIVE(sub_82217778, effectPerturbation__generalSetup);

void effectPerturbation__setTexturesAndShaders(db::dbTexture_s* perturbationTexture, db::dbTexture_s* colourTexture, uint32_t screen) {
  FlatCache& cache = Cache();
  if (cache.perturbationTexture != perturbationTexture) {
    db::dbTextureSetTextureAnimated(perturbationTexture, kSamplerPerturbation);
    cache.perturbationTexture = perturbationTexture;
  }
  if (colourTexture != nullptr && cache.colourTexture != colourTexture) {
    db::dbTextureSetTextureAnimated(colourTexture, kSamplerColour);
    cache.colourTexture = colourTexture;
  }
  gpu::D3DDevice* const device = render::renderGetDevice();
  const FlatShaders wanted = screen != 0 ? FlatShaders::kScreen : FlatShaders::kWorld;
  if (cache.shaders == wanted) {
    return;
  }
  const bool onScreen = wanted == FlatShaders::kScreen;
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(onScreen ? render::renderShaderId::kFlatDistortScreenVertexShader : render::renderShaderId::kFlatDistortWorldVertexShader));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(onScreen ? render::renderShaderId::kFlatDistortScreenPixelShader : render::renderShaderId::kFlatDistortWorldPixelShader));
  cache.shaders = wanted;
}
DETIP_NATIVE(sub_82218690, effectPerturbation__setTexturesAndShaders);

void effectPerturbation__drawWithPredication(uint32_t primitive, uint32_t count, const renderPos3UvColour2_s* vertices) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  SetWholeScreenClamp(device);
  DrawVertices(device, primitive, count, vertices);
}
DETIP_NATIVE(sub_822184B0, effectPerturbation__drawWithPredication);

// The billboard: `a` the view direction (from the camera to pos) crossed with the world's up; `b` a crossed with the
// view direction; each scaled to its half extent (a to size, b to size times scale), a length below 0.001 taken as
// 0.001. The vertices at pos less b less a (uv 1, 0), less b plus a (0, 0), plus b plus a (0, 1), plus b less a (1, 1).
void effectPerturbation__drawScreenAlignedWriteOne(renderPos3UvColour2_s** cursor, const ml::mlVec* pos, float size, float scale, uint32_t colour0, uint32_t colour1) {
  const ml::mlVec toPos = *pos - CameraPos();
  ml::mlVec a{toPos.z, 0.0f, -toPos.x};
  ml::mlVec b = Cross(a, toPos);
  a *= size / std::max(kMinLength, Length(a));
  b *= size / std::max(kMinLength, Length(b)) * scale;
  renderPos3UvColour2_s* const v = *cursor;
  WriteVertex(&v[0], *pos - b - a, 1.0f, 0.0f, colour0, colour1);
  WriteVertex(&v[1], *pos - b + a, 0.0f, 0.0f, colour0, colour1);
  WriteVertex(&v[2], *pos + b + a, 0.0f, 1.0f, colour0, colour1);
  WriteVertex(&v[3], *pos + b - a, 1.0f, 1.0f, colour0, colour1);
  *cursor = v + kQuadVertices;
}
DETIP_NATIVE(sub_82218110, effectPerturbation__drawScreenAlignedWriteOne);

// The quad along the velocity: the velocity made a unit (when longer than 0.001) and taken size times scale each way
// from pos; across it the normal of the plane through the camera and the quad's two ends, scaled to size (when longer
// than 0.001). The vertices at the far end plus and less the normal (uv 0, 1 and 1, 1), the near end less and plus it
// (1, 0 and 0, 0).
void effectPerturbation__drawAlignVelocityWriteOne(renderPos3UvColour2_s** cursor, const ml::mlVec* pos, const ml::mlVec* velocity, float size, float scale, uint32_t colour0, uint32_t colour1) {
  ml::mlVec along = *velocity;
  const float speed = Length(along);
  if (speed > kMinLength) {
    along *= 1.0f / speed;
  }
  const ml::mlVec reach = along * (size * scale);
  const ml::mlVec farEnd = *pos + reach;
  const ml::mlVec nearEnd = *pos - reach;
  ml::mlVec normal = Cross(nearEnd - farEnd, nearEnd - CameraPos());
  const float length = Length(normal);
  if (length > kMinLength) {
    normal *= size / length;
  }
  renderPos3UvColour2_s* const v = *cursor;
  WriteVertex(&v[0], farEnd + normal, 0.0f, 1.0f, colour0, colour1);
  WriteVertex(&v[1], farEnd - normal, 1.0f, 1.0f, colour0, colour1);
  WriteVertex(&v[2], nearEnd - normal, 1.0f, 0.0f, colour0, colour1);
  WriteVertex(&v[3], nearEnd + normal, 0.0f, 0.0f, colour0, colour1);
  *cursor = v + kQuadVertices;
}
DETIP_NATIVE(sub_82217D08, effectPerturbation__drawAlignVelocityWriteOne);

// effectPerturbation::draw(this): its strength in PS c0, its textures and shaders, colour0 its tint and colour1 its
// highlight tint (none without a colour texture). On the screen: the screen quad scaled to a tenth of its size across
// and that times the aspect ratio up, at its position, drawn straight on the device. In the world: a quad along its
// velocity, a billboard, or the ground quad scaled to its size across the ground at its position, through the last
// frame's camera, drawn with predication.
void effectPerturbation__draw(effectPerturbation* self) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  const uint32_t flags = self->perturbationFlags;
  const uint32_t screen = flags & kPerturbationScreenSpace;
  SetStrength(device, self->amount);
  effectPerturbation__setTexturesAndShaders(self->perturbationTexture, self->colourTexture, screen);
  const uint32_t colour1 = self->colourTexture != nullptr ? self->highlightTint : 0;
  const uint32_t colour0 = self->tint;
  if (screen != 0) {
    const float half = self->size * kScreenSizeShare;
    ml::mlMtx44 transform;
    d3dx::D3DXMatrixScaling(&transform, half, cam::camMainGetAspectRatio() * half, 1.0f);
    transform.m[3][0] = self->base.pos.x;
    transform.m[3][1] = self->base.pos.y;
    transform.m[3][2] = self->base.pos.z;
    d3dx::D3DXMatrixTranspose(&transform, &transform);
    render::renderDeviceSetVertexShaderConstantF(device, 0, &transform.m[0][0], 4);
    renderPos3UvColour2_s quad[kQuadVertices];
    std::copy(std::begin(kScreenQuad), std::end(kScreenQuad), quad);
    SetColours(quad, colour0, colour1);
    DrawVertices(device, kQuadList, kQuadVertices, quad);
    return;
  }
  renderPos3UvColour2_s quad[kQuadVertices];
  if ((flags & kPerturbationAlignVelocity) != 0) {
    render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, nullptr);
    renderPos3UvColour2_s* cursor = quad;
    effectPerturbation__drawAlignVelocityWriteOne(&cursor, &self->base.pos, &self->velocity, self->size, self->aspect, colour0, colour1);
  } else if ((flags & kPerturbationBillboard) != 0) {
    render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, nullptr);
    renderPos3UvColour2_s* cursor = quad;
    effectPerturbation__drawScreenAlignedWriteOne(&cursor, &self->base.pos, self->size, self->aspect, colour0, colour1);
  } else {
    ml::mlMtx44 world;
    d3dx::D3DXMatrixScaling(&world, self->size, 1.0f, self->size);
    world.m[3][0] = self->base.pos.x;
    world.m[3][1] = self->base.pos.y;
    world.m[3][2] = self->base.pos.z;
    render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, &world);
    std::copy(std::begin(kGroundQuad), std::end(kGroundQuad), quad);
    SetColours(quad, colour0, colour1);
  }
  effectPerturbation__drawWithPredication(kQuadList, kQuadVertices, quad);
}
DETIP_NATIVE(sub_82217AA0, effectPerturbation__draw);

// fxNextGenParticleDrawPerturbation(emitter): the emitter's textures and the world shaders, its distortion strength in
// PS c0; each live particle's colour from its fade, colour1 the emitter's distortion colour (none without its second
// texture). A billboard or velocity emitter draws every live particle's quad (its size times the emitter's size scale,
// the emitter's aspect as the scale) in one draw through the last frame's camera; otherwise each particle is the screen
// quad under its own scale, rotation and position, drawn with predication.
void fxNextGenParticleDrawPerturbation(fxNextGenEmitter_s* emitter) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device == nullptr) {
    return;
  }
  effectPerturbation__setTexturesAndShaders(emitter->texture, emitter->texture2, 0);
  SetStrength(device, emitter->distortionStrength);
  const int32_t particles = emitter->maxParticles;
  const uint32_t colour1 = emitter->texture2 != nullptr ? AlphaFirst(emitter->distortionColour) : 0;
  if ((emitter->flags & (kEmitterDistortionBillboard | kEmitterDistortionAlignVelocity)) == 0) {
    for (int32_t i = 0; i < particles; ++i) {
      const fxNextGenParticle_s& particle = *EmitterParticle(emitter, i);
      if (particle.state != kParticleAlive) {
        continue;
      }
      const float size = particle.dynamics.size * emitter->sizeScale;
      const ml::mlRot_s& rot = particle.dynamics.rot;
      const ml::mlVec& at = particle.dynamics.pos;
      ml::mlMtx44 world;
      ml::mlMtxScaleEulerTranslate(&world, size, size, size, rot.p, rot.y, rot.r, at.x, at.y, at.z);
      render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, &world);
      renderPos3UvColour2_s quad[kQuadVertices];
      std::copy(std::begin(kScreenQuad), std::end(kScreenQuad), quad);
      SetColours(quad, ParticleColour(particle), colour1);
      effectPerturbation__drawWithPredication(kQuadList, kQuadVertices, quad);
    }
    return;
  }
  uint32_t live = 0;
  for (int32_t i = 0; i < particles; ++i) {
    if (EmitterParticle(emitter, i)->state == kParticleAlive) {
      ++live;
    }
  }
  if (live == 0) {
    return;
  }
  if (!render::renderDeviceScreenEffects()) {
    return;
  }
  render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, nullptr);
  SetWholeScreenClamp(device);
  const uint32_t count = live * kQuadVertices;
  auto* const vertices = static_cast<renderPos3UvColour2_s*>(render::renderDeviceBeginVertices(device, kQuadList, count, sizeof(renderPos3UvColour2_s)));
  if (vertices == nullptr) {
    return;
  }
  renderPos3UvColour2_s* cursor = vertices;
  for (int32_t i = 0; i < particles; ++i) {
    const fxNextGenParticle_s& particle = *EmitterParticle(emitter, i);
    if (particle.state != kParticleAlive) {
      continue;
    }
    const float size = particle.dynamics.size * emitter->sizeScale;
    const uint32_t colour0 = ParticleColour(particle);
    if ((emitter->flags & kEmitterDistortionBillboard) != 0) {
      effectPerturbation__drawScreenAlignedWriteOne(&cursor, &particle.dynamics.pos, size, emitter->aspect, colour0, colour1);
    } else {
      effectPerturbation__drawAlignVelocityWriteOne(&cursor, &particle.dynamics.pos, &particle.dynamics.velocity, size, emitter->aspect, colour0, colour1);
    }
  }
  render::renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_8221DF58, fxNextGenParticleDrawPerturbation);

}  // namespace detip::native::fx
