// fx_nextgen_particle_draw, native: the bookkeeping of drawing an emitter's particles (how many show each texture
// frame, the far first sort), a particle's frame animation set up, the sprite batches (plain and lit, which stage 1
// left generated; converted from the IDB) and the triangle and model particles' draws. The draws go into the main
// device's open effects record (game/render/render_effects.h), each with the state the console's device held for it.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_draw.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_model_types.h"
#include "game/light/light.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/render/render_effects.h"
#include "lib/crt/crt.h"
#include "ml/ml_colour.h"
#include "ml/ml_d3dx.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_vec_ops.h"
#include "render/effects/effect_work.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr float kNearer = 1.0f;    // 0x8215C734
constexpr float kFarther = -1.0f;  // 0x820F5ABC
constexpr uint32_t kFrameCounts = 32;
constexpr int32_t kSortsFrom = 3;  // fewer particles stay unsorted

// The frame animation modes a particle's texture frame runs in: once forward, forward and back, and the two random
// directions.
constexpr uint32_t kModeOnce = 1;
constexpr uint32_t kModeRandomForward = 5;
constexpr uint32_t kModeRandomBack = 6;
constexpr uint32_t kModeStopped = 3;  // the bits an empty range clears

// A frame animation's current frame set to `frame` clamped to its range (fsel each way, as the original selects).
void ClampFrame(ml::mlFloatPingPong_s* anim, float frame) {
  const float raised = std::max(anim->min, frame);
  anim->value = frame >= anim->max ? anim->max : raised;
}

}  // namespace

// The particle sort list (g_fxParticleSortList, 0x82C3AF10), made cleared on first use.
fxNextGenParticleSortList_s* fxNextGenGetParticleSortList() {
  static fxNextGenParticleSortList_s* const list = New<fxNextGenParticleSortList_s>();
  return list;
}

// meFindParticlesPerFrame(emitter, counts): counts[frame] is how many live particles show each texture frame (32
// frames); returns the highest frame shown, -1 for none.
int32_t meFindParticlesPerFrame(fxNextGenEmitter_s* emitter, uint8_t* counts) {
  int32_t highest = -1;
  gl::glMemClear1(counts, 0, kFrameCounts);
  for (int32_t i = 0; i < emitter->maxParticles; ++i) {
    const fxNextGenParticle_s* particle = EmitterParticle(emitter, i);
    if (particle->state != kParticleAlive) {
      continue;
    }
    const int32_t frame = fpu::ConvertToInt32TowardZero(particle->frameAnim.value);
    counts[frame] = static_cast<uint8_t>(counts[frame] + 1);
    highest = std::max(highest, frame);
  }
  return highest;
}
DETIP_NATIVE(sub_8221E950, meFindParticlesPerFrame);

// fxNextGenCompareParticleFarFirst(a, b): the qsort comparison of two sort entries, the farther first: -1 when a is at
// least as far, else 1 (also for a NaN).
int32_t fxNextGenCompareParticleFarFirst(const void* a, const void* b) {
  const float difference = static_cast<const fxNextGenSortEntry_s*>(a)->distanceSquared - static_cast<const fxNextGenSortEntry_s*>(b)->distanceSquared;
  return fpu::ConvertToInt32TowardZero(difference >= 0.0f ? kFarther : kNearer);
}
DETIP_NATIVE(sub_8221E9E8, fxNextGenCompareParticleFarFirst);

// meSortParticles(emitter): the emitter's live particles listed with their squared distance from the last frame's
// camera (as many as the list holds) and sorted, the farthest first; two or fewer stay unsorted. Returns how many were
// listed.
int32_t meSortParticles(fxNextGenEmitter_s* emitter) {
  int32_t count = 0;
  ml::mlVec eye;
  drawcommon::drawCommonGetPrevCamPos(&eye);
  if (emitter->maxParticles <= 0) {
    return 0;
  }
  fxNextGenParticleSortList_s* list = fxNextGenGetParticleSortList();
  uint32_t entry = 0;
  for (int32_t i = 0; i < emitter->maxParticles; ++i) {
    if (!(entry < kParticleSortEntries)) {
      break;
    }
    fxNextGenParticle_s* particle = EmitterParticle(emitter, i);
    if (particle->state != kParticleAlive) {
      continue;
    }
    ++count;
    list->entries[entry].item = particle;
    list->entries[entry].distanceSquared = DistanceSq(eye, particle->dynamics.pos);
    ++entry;
  }
  if (count >= kSortsFrom) {
    crt::qsort(list->entries, static_cast<uint32_t>(count), sizeof(fxNextGenSortEntry_s), fxNextGenCompareParticleFarFirst);
  }
  return count;
}
DETIP_NATIVE(sub_8221EA20, meSortParticles);

// fxNextGenParticleInitFrameAnim(emitter, particle): a new particle's texture frame animation over the texture's
// frames (two or more): a random start frame when the emitter asks, and with a frame rate range a random rate in it
// and a mode (1, or 9 with flag 4, or a random 5 or 6 with flag 8) unless the range is empty or flag 16 stops it.
void fxNextGenParticleInitFrameAnim(const fxNextGenEmitter_s* emitter, fxNextGenParticle_s* particle) {
  const bool hasRate = !(emitter->frameRateMin == 0.0f) || !(emitter->frameRateMax == 0.0f);
  const uint32_t frames = emitter->frameCount;
  if (frames <= 1) {
    return;
  }
  ml::mlFloatPingPong_s* anim = &particle->frameAnim;
  // mlFrameAnimSetRange(anim, 0, frames), inlined: an empty range also stops the animation.
  const float last = IntToFloat(static_cast<int64_t>(frames));
  if (!(last < 0.0f) && last > 0.0f) {
    anim->min = 0.0f;
    anim->max = last;
  } else {
    if (!(last < 0.0f)) {
      anim->flags &= ~kModeStopped;
    }
    anim->max = 0.0f;
    anim->min = last;
  }
  ClampFrame(anim, anim->value);
  ml::mlFrameAnimClampRate(anim);
  if ((emitter->frameFlags & kFrameRandomStart) != 0) {
    const uint32_t count = emitter->frameCount + 1;
    const float countF = IntToFloat(static_cast<int64_t>(count));
    const float random = RandomUnit();
    ClampFrame(anim, random * countF);
  }
  if (!hasRate || (emitter->frameFlags & kFrameStill) != 0) {
    return;
  }
  particle->flags = static_cast<uint16_t>(particle->flags | kParticleAnimates);
  const float low = emitter->frameRateMin;
  const float range = emitter->frameRateMax - low;
  anim->rate = low + range * RandomUnit();
  ml::mlFrameAnimClampRate(anim);
  const uint32_t flags = emitter->frameFlags;
  uint32_t mode;
  if ((flags & kFrameRandomWay) != 0) {
    mode = RandomUnit() > 0.5f ? kModeRandomForward : kModeRandomBack;
  } else {
    mode = ((flags << 1) & 8) | kModeOnce;
  }
  if (!(anim->min == anim->max)) {
    anim->flags = mode & 0xFF;
  }
}
DETIP_NATIVE(sub_8221D5E0, fxNextGenParticleInitFrameAnim);

namespace {

// The particle's colour (its fade's current red, green, blue and alpha, floats of 0 to 255) packed as bytes red,
// green, blue, alpha: the low byte of each channel's fctidz conversion.
uint32_t PackColour(const fxNextGenParticle_s* particle) {
  const auto channel = [particle](uint32_t index) {
    return static_cast<uint32_t>(static_cast<uint64_t>(fpu::ConvertToInt64TowardZero(particle->fade.current[index])) & 0xFF);
  };
  const uint32_t green = channel(1);
  const uint32_t alpha = channel(3);
  const uint32_t blue = channel(2);
  const uint32_t red = channel(0);
  return (red << 24) | (green << 16) | (blue << 8) | alpha;
}

// The particle's per axis scale (its wibble's value) and rock offsets (its rock's three values).
constexpr uint16_t kParticleScales = kParticleWibbles;

namespace rfx = render::effects;

constexpr float kInverseByte = 0.0039215689f;      // 1 / 255, as the batches scale a colour key
constexpr float kAlphaReference = 0.019607844f;     // 5 / 255, the ALPHAREF draw25dBegin and drawCommonBeginLitSprites set
constexpr float kVelocityLightShare = 0.4f;         // 0x820C9F6C: the share of the sun a particle lit by its velocity keeps
constexpr uint32_t kAlphaToMaskOffsets = 0x87;      // draw25dBegin's alpha to mask control byte
constexpr uint32_t kBlendAdditive = 1;              // an emitter's sprite blend modes (+296): 0 alpha blended,
constexpr uint32_t kBlendSubtractive = 2;           // 1 added, 2 taken away

// The device's blend op numbers (D3DBLENDOP on the Xbox 360: 0 add, 1 subtract, 2 min, 3 max, 4 reverse subtract) as
// the renderer's; another number adds.
render::BlendOp BlendOpOf(uint32_t op) {
  constexpr render::BlendOp kOps[] = {render::BlendOp::kAdd, render::BlendOp::kSubtract, render::BlendOp::kMin, render::BlendOp::kMax, render::BlendOp::kRevSubtract};
  return op < std::size(kOps) ? kOps[op] : render::BlendOp::kAdd;
}

// The samplers: s0 and the lit sprites' normal map clamped and linear; the mask clamped to its border, which is white.
constexpr render::Sampling kMaskSampling{render::Address::kClampToBorder, render::Address::kClampToBorder, render::Filter::kLinear, render::Filter::kLinear, render::Filter::kLinear, true};

// A quad's corners (times the half width and height) and uvs, vertex by vertex, as drawCommonWriteSprite24 and 32 write
// them.
constexpr float kCorners[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}};
constexpr float kUvs[4][2] = {{0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}};

// A point through the view (a row vector, the translation in the fourth row).
ml::mlVec ToView(const ml::mlMtx44& view, const ml::mlVec& p) {
  return TransformPoint(p, view);
}

// The draw every batch of an emitter shares: its program, the effect camera's projection as the vertex shader's rows
// (VS c4..c7, its transpose) and the device's Z mode.
rfx::EffectDraw BatchDraw(rfx::EffectProgram program, const render::EffectCamera& camera) {
  rfx::EffectDraw draw;
  draw.program = program;
  draw.topology = rfx::EffectTopology::kQuadList;
  draw.depth = render::drawCommonZModeDepth(render::renderGetDevice());
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      draw.constants.projection[row][column] = camera.projection->m[column][row];
    }
  }
  return draw;
}

// The sprite batches' state (draw25dBegin with the emitter's blend mode, mask, alpha subtraction and alpha to mask):
// SRCALPHA over INVSRCALPHA, the destination ONE when added and the op REVSUBTRACT when taken away; the alpha channel
// separate, ONE and ONE, subtracted when the emitter says so; the alpha test above 5 / 255, or with alpha to mask the
// test and the blending off and the coverage dithered by 0x87. With the mask the emitter's base in view space (VS c0).
rfx::EffectDraw SpriteBatchDraw(const fxNextGenEmitter_s* emitter, uint32_t oriented, const render::EffectCamera& camera) {
  const uint32_t flags = emitter->flags;
  const bool mask = (flags & kEmitterMask) != 0;
  rfx::EffectProgram program = oriented != 0 ? rfx::EffectProgram::kSpriteOriented : rfx::EffectProgram::kSprite;
  if (mask) {
    program = oriented != 0 ? rfx::EffectProgram::kSpriteOrientedMask : rfx::EffectProgram::kSpriteMask;
  }
  rfx::EffectDraw draw = BatchDraw(program, camera);
  draw.blend = render::kAlphaBlend;
  if (emitter->blend == kBlendAdditive || emitter->blend == kBlendSubtractive) {
    draw.blend.dst = render::Blend::kOne;
  }
  if (emitter->blend == kBlendSubtractive) {
    draw.blend.op = render::BlendOp::kRevSubtract;
  }
  draw.blend.separate_alpha = true;
  draw.blend.src_alpha = render::Blend::kOne;
  draw.blend.dst_alpha = render::Blend::kOne;
  draw.blend.op_alpha = (flags & kEmitterAlphaRevSubtract) != 0 ? render::BlendOp::kRevSubtract : render::BlendOp::kAdd;
  if ((flags & kEmitterAlphaToMask) != 0) {
    draw.blend.enable = false;
    draw.constants.flags[0] = rfx::kFlagAlphaToMask;
    draw.constants.flags[1] = kAlphaToMaskOffsets;
  } else {
    draw.constants.flags[0] = rfx::kFlagAlphaTest;
    draw.constants.alpha_reference[0] = kAlphaReference;
  }
  if (mask) {
    const ml::mlVec base = ToView(*camera.view, emitter->basePos);
    draw.constants.emitter_centre_view[0] = base.x;
    draw.constants.emitter_centre_view[1] = base.y;
    draw.constants.emitter_centre_view[2] = base.z;
  }
  return draw;
}

// The lit sprite batches' state (drawCommonBeginLitSprites and fxNextGenSetLitSpriteConstants, 0x8221E6C8): SRCALPHA over
// INVSRCALPHA with the emitter's blend word as the op, the alpha channel ONE and ONE as the group's reset left it, the
// alpha test above 5 / 255; PS c1 the sun turned into the effect camera's view, c2 its colour, c3 the ambient, c4 the
// half vector between the main camera's view direction (turned around) and that sun, c5 the specular colour (the
// emitter's word, its top three bytes) and power.
rfx::EffectDraw LitBatchDraw(const fxNextGenEmitter_s* emitter, uint32_t oriented, const render::EffectCamera& camera) {
  rfx::EffectDraw draw = BatchDraw(oriented != 0 ? rfx::EffectProgram::kSpriteOrientedLit : rfx::EffectProgram::kSpriteLit, camera);
  draw.blend = render::kAlphaBlend;
  draw.blend.op = BlendOpOf(emitter->blend);
  draw.blend.separate_alpha = true;
  draw.blend.src_alpha = render::Blend::kOne;
  draw.blend.dst_alpha = render::Blend::kOne;
  draw.constants.flags[0] = rfx::kFlagAlphaTest;
  draw.constants.alpha_reference[0] = kAlphaReference;
  rfx::EffectConstants& c = draw.constants;
  const light::lightMainWorkspace_s& light = *light::lightMainGetWorkspace();
  const ml::mlMtx44& view = *camera.view;
  const ml::mlVec& sun = light.dirLightDir;
  for (int k = 0; k < 3; ++k) {
    c.lit_sun_direction[k] = view.m[0][k] * sun.x + (view.m[1][k] * sun.y + view.m[2][k] * sun.z);
  }
  c.lit_sun_colour[0] = light.dirLightCol.x;
  c.lit_sun_colour[1] = light.dirLightCol.y;
  c.lit_sun_colour[2] = light.dirLightCol.z;
  c.lit_sun_colour[3] = light.dirLightCol.w;
  c.lit_ambient[0] = light.ambientCol.x;
  c.lit_ambient[1] = light.ambientCol.y;
  c.lit_ambient[2] = light.ambientCol.z;
  c.lit_ambient[3] = light.ambientCol.w;
  const ml::mlVec& looking = cam::camMainGetWorkspace()->dirVec;
  const float half[3] = {-looking.x - c.lit_sun_direction[0], -looking.y - c.lit_sun_direction[1], -looking.z - c.lit_sun_direction[2]};
  const float inverse = 1.0f / std::sqrt(half[0] * half[0] + (half[1] * half[1] + half[2] * half[2]));
  for (int k = 0; k < 3; ++k) {
    c.lit_half_vector[k] = half[k] * inverse;
  }
  const uint32_t specular = emitter->specularColour;
  c.lit_specular[0] = static_cast<float>(specular >> 24) * kInverseByte;
  c.lit_specular[1] = static_cast<float>((specular >> 16) & 0xFFu) * kInverseByte;
  c.lit_specular[2] = static_cast<float>((specular >> 8) & 0xFFu) * kInverseByte;
  c.lit_specular[3] = emitter->specularPower;
  return draw;
}

// A texture's frame for a batch as dbTextureSetTextureAnimated binds it: the batch's frame asked for when the texture
// has it, then the frame shown taken (an animated texture's by the clock when none was asked for).
render::TextureRef BatchFrame(db::dbTexture_s* texture, int32_t frame, const render::Sampling& sampling) {
  if (texture == nullptr) {
    return {};
  }
  if (frame != -1 && frame < static_cast<int32_t>(texture->numFrames)) {
    texture->requiredFrame = static_cast<uint8_t>(frame);
  }
  render::TextureRef ref = db::dbTextureGetCurrentFrameHeader(texture);
  ref.sampling = sampling;
  return ref;
}

// One sprite's four vertices: its half width and height, its colour bytes, and either its centre in view space with
// the billboard's roll (and the mask's scale), or for an oriented sprite its rotation and position through the view
// (drawCommonWriteSprite32: the rows of rotation * translation * view, the centre that matrix's fourth row).
struct SpriteShape {
  float width;
  float height;
  uint8_t colour[4];
  ml::mlRot_s rot;
  float maskScale;
};

void AddSprite(rfx::EffectWork& work, const SpriteShape& shape, const ml::mlVec& pos, uint32_t oriented, const ml::mlMtx44& view) {
  rfx::SpriteVertex vertex{};
  std::memcpy(vertex.colour, shape.colour, sizeof(vertex.colour));
  if (oriented != 0) {
    ml::mlMtx44 placed;
    ml::mlMtxRotationPYR(&placed, &shape.rot);
    placed.m[3][0] = pos.x;
    placed.m[3][1] = pos.y;
    placed.m[3][2] = pos.z;
    d3dx::D3DXMatrixMultiply(&placed, &placed, &view);
    for (int row = 0; row < 3; ++row) {
      for (int k = 0; k < 3; ++k) {
        vertex.rows[row][k] = placed.m[k][row];
      }
    }
    vertex.centre[0] = placed.m[3][0];
    vertex.centre[1] = placed.m[3][1];
    vertex.centre[2] = placed.m[3][2];
  } else {
    const ml::mlVec centre = ToView(view, pos);
    vertex.centre[0] = centre.x;
    vertex.centre[1] = centre.y;
    vertex.centre[2] = centre.z;
    vertex.centre[3] = shape.maskScale;
    vertex.angle = shape.rot.r;
  }
  for (int corner = 0; corner < 4; ++corner) {
    vertex.corner[0] = kCorners[corner][0] * shape.width;
    vertex.corner[1] = kCorners[corner][1] * shape.height;
    vertex.uv[0] = kUvs[corner][0];
    vertex.uv[1] = kUvs[corner][1];
    work.sprite_vertices.push_back(vertex);
  }
}

// The particle's half width and height (its size times the emitter's, the height by the emitter's aspect, each axis by
// its wibble when it has one) and its rotation (plus its rock).
void ShapeOf(const fxNextGenEmitter_s* emitter, const fxNextGenParticle_s* particle, SpriteShape* shape) {
  float width = emitter->sizeScale * particle->dynamics.size;
  float height = emitter->aspect * width;
  if ((particle->flags & kParticleScales) != 0) {
    width *= particle->wibble.value.x;
    height *= particle->wibble.value.y;
  }
  shape->width = width;
  shape->height = height;
  shape->rot = particle->dynamics.rot;
  if ((particle->flags & kParticleRocks) != 0) {
    shape->rot.p = particle->dynamics.rot.p + particle->rock.x.value;
    shape->rot.y = particle->dynamics.rot.y + particle->rock.y.value;
    shape->rot.r = particle->dynamics.rot.r + particle->rock.z.value;
  }
}

// A plain sprite's colour (fxNextGenDrawSprites): its colour keys over 255, lit on the CPU by the scene's lights
// (lightParticleColour): along its velocity with 0.4 of the sun kept when the emitter lights by velocity, else without
// a direction unless the emitter is unlit; then packed as bytes.
void SpriteColour(const fxNextGenEmitter_s* emitter, const fxNextGenParticle_s* particle, uint8_t* colour) {
  const uint32_t flags = emitter->flags;
  ml::mlVec4 value{particle->fade.current[0] * kInverseByte, particle->fade.current[1] * kInverseByte, particle->fade.current[2] * kInverseByte, particle->fade.current[3] * kInverseByte};
  const ml::mlVec& pos = particle->dynamics.pos;
  if ((flags & kEmitterVelocityNormal) != 0) {
    const ml::mlVec& v = particle->dynamics.velocity;
    const float length = Length(v);
    if (length > 0.0f) {
      const float inverse = 1.0f / length;
      const ml::mlVec normal = v * inverse;
      light::lightParticleColour(&pos, &normal, &value, &value, kVelocityLightShare);
    } else {
      light::lightParticleColour(&pos, nullptr, &value, &value, 0.0f);
    }
  } else if ((flags & kEmitterUnlit) == 0) {
    light::lightParticleColour(&pos, nullptr, &value, &value, 0.0f);
  }
  ml::mlColourPackFromV4(colour, &value.x);
}

// A lit sprite's colour (fxNextGenDrawLitSprites): its colour keys as bytes, each the low byte of its whole part; the
// pixel shader lights it.
void LitSpriteColour(const fxNextGenParticle_s* particle, uint8_t* colour) {
  for (int channel = 0; channel < 4; ++channel) {
    colour[channel] = static_cast<uint8_t>(static_cast<uint64_t>(fpu::ConvertToInt64TowardZero(particle->fade.current[channel])) & 0xFF);
  }
}

// An emitter's particles in batches by texture frame, as both sprite draws walk them: the frames shown counted, the
// particles sorted far first when the emitter asks (else walked in the emitter's order, the dead skipped), and for each
// frame with particles its texture frames bound and a quad written for each of its particles.
template <typename ColourOf>
void DrawBatches(fxNextGenEmitter_s* emitter, uint32_t oriented, rfx::EffectDraw draw, bool lit, ColourOf colourOf) {
  rfx::EffectWork* const work = render::renderEffectsOpen();
  uint8_t counts[kFrameCounts];
  const int32_t frames = meFindParticlesPerFrame(emitter, counts) + 1;
  const bool sorted = (emitter->flags & kEmitterSort) != 0;
  const int32_t walked = sorted ? meSortParticles(emitter) : emitter->maxParticles;
  if (work == nullptr) {
    return;
  }
  const render::EffectCamera camera = render::renderEffectCamera();
  const float maskScale = !lit && (emitter->flags & kEmitterMask) != 0 ? 1.0f / emitter->maskRadius : 0.0f;
  if (!lit && (emitter->flags & kEmitterMask) != 0) {
    draw.textures[1] = BatchFrame(emitter->texture2, 0, kMaskSampling);
  }
  const fxNextGenParticleSortList_s* list = fxNextGenGetParticleSortList();
  for (int32_t frame = 0; frame < frames; ++frame) {
    if (counts[frame] == 0) {
      continue;
    }
    draw.textures[0] = BatchFrame(emitter->texture, frame, render::kLinearClamp);
    if (lit) {
      draw.textures[1] = BatchFrame(emitter->texture2, frame, render::kLinearClamp);
    }
    draw.first_vertex = static_cast<uint32_t>(work->sprite_vertices.size());
    for (int32_t i = 0; i < walked; ++i) {
      const fxNextGenParticle_s* particle = sorted ? static_cast<const fxNextGenParticle_s*>(list->entries[i].item.get()) : EmitterParticle(emitter, i);
      if (particle->state != kParticleAlive || fpu::ConvertToInt32TowardZero(particle->frameAnim.value) != frame) {
        continue;
      }
      SpriteShape shape;
      ShapeOf(emitter, particle, &shape);
      colourOf(particle, shape.colour);
      shape.maskScale = maskScale;
      AddSprite(*work, shape, particle->dynamics.pos, oriented, *camera.view);
    }
    draw.vertex_count = static_cast<uint32_t>(work->sprite_vertices.size()) - draw.first_vertex;
    if (draw.vertex_count != 0) {
      work->draws.push_back(draw);
    }
  }
}

}  // namespace

// fxNextGenDrawSprites(emitter, oriented) (sub_8221D838): the emitter's particles as camera facing sprites (render
// type 0), or with oriented as sprites turned by their own rotation (type 2), a batch per texture frame, each sprite
// lit on the CPU (docs/re/effects.md 3.4 to 3.6).
void fxNextGenDrawSprites(fxNextGenEmitter_s* emitter, uint32_t oriented) {
  const rfx::EffectDraw draw = SpriteBatchDraw(emitter, oriented, render::renderEffectCamera());
  DrawBatches(emitter, oriented, draw, false, [emitter](const fxNextGenParticle_s* particle, uint8_t* colour) { SpriteColour(emitter, particle, colour); });
}
DETIP_NATIVE(sub_8221D838, fxNextGenDrawSprites);

// fxNextGenDrawLitSprites(emitter, oriented) (sub_8221DCB0): the emitter's particles as normal mapped sprites (render
// types 1 and 3), the second texture's same frame the normal map, lit by the pixel shader (docs/re/effects.md 3.6).
void fxNextGenDrawLitSprites(fxNextGenEmitter_s* emitter, uint32_t oriented) {
  const rfx::EffectDraw draw = LitBatchDraw(emitter, oriented, render::renderEffectCamera());
  DrawBatches(emitter, oriented, draw, true, [](const fxNextGenParticle_s* particle, uint8_t* colour) { LitSpriteColour(particle, colour); });
}
DETIP_NATIVE(sub_8221DCB0, fxNextGenDrawLitSprites);

// fxNextGenDrawTriangleParticle(particle): a triangle particle (render type 6) drawn: its size times the emitter's (per
// axis when it scales so), its rotation (plus the rock offsets), placed by a fresh matrix stack, in its colour. Nothing
// is drawn at size 0 or for another render type.
void fxNextGenDrawTriangleParticle(fxNextGenParticle_s* particle) {
  constexpr uint32_t kAxisX = 'x';
  constexpr uint32_t kAxisY = 'y';
  constexpr uint32_t kAxisZ = 'z';
  const fxNextGenEmitter_s* emitter = particle->emitter;
  const uint32_t colour = PackColour(particle);
  float sizeY = emitter->sizeScale * particle->dynamics.size;
  float sizeX = sizeY;
  if (sizeY == 0.0f) {
    return;
  }
  const uint16_t flags = particle->flags;
  if ((flags & kParticleScales) != 0) {
    sizeX = particle->wibble.value.x * sizeY;
    sizeY *= particle->wibble.value.y;
  }
  float pitch = particle->dynamics.rot.p;
  float yaw = particle->dynamics.rot.y;
  float roll = particle->dynamics.rot.r;
  if ((flags & kParticleRocks) != 0) {
    pitch += particle->rock.x.value;
    yaw += particle->rock.y.value;
    roll += particle->rock.z.value;
  }
  if (emitter->renderType != kRenderTriangle) {
    return;
  }
  // The second colour is the first without its alpha.
  const uint32_t rgb = colour & 0xFFFFFF00u;
  ml::mlMtxStackReset();  // inlined by the original
  ml::mlMtxStackTranslate(particle->dynamics.pos.x, particle->dynamics.pos.y, particle->dynamics.pos.z);
  ml::mlMtxStackRotRad(kAxisY, yaw);
  ml::mlMtxStackRotRad(kAxisX, pitch);
  ml::mlMtxStackRotRad(kAxisZ, roll);
  ml::mlMtxStackScale(sizeX, 1.0f, sizeY);
  render::drawCommonDrawTriangle(colour, rgb);
}
DETIP_NATIVE(sub_8221E358, fxNextGenDrawTriangleParticle);

// fxNextGenDrawModelParticle(particle, view): a model particle (render type 7) drawn: the emitter's model tinted with
// the particle's colour, set visible from the camera, and drawn in three passes (8, 1, 2) at the particle's position,
// rotation (plus the rock offsets) and size. Nothing is drawn at size 0.
void fxNextGenDrawModelParticle(fxNextGenParticle_s* particle, uint32_t view) {
  static constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin
  const fxNextGenEmitter_s* emitter = particle->emitter;
  const float size = emitter->sizeScale * particle->dynamics.size;
  ml::mlVec scale{size, size, size};
  if (size == 0.0f) {
    return;
  }
  const uint16_t flags = particle->flags;
  if ((flags & kParticleScales) != 0) {
    scale = particle->wibble.value * size;
  }
  ml::mlRot_s rot = particle->dynamics.rot;
  if ((flags & kParticleRocks) != 0) {
    rot.p = particle->dynamics.rot.p + particle->rock.x.value;
    rot.y = particle->dynamics.rot.y + particle->rock.y.value;
    rot.r = particle->dynamics.rot.r + particle->rock.z.value;
  }
  model::modelInst_s* model = emitter->model;
  const uint32_t colour = PackColour(particle);
  model->solidColourEnabled = 1;
  model->sgInst.solidColourEnabled = 1;
  model->solidColour = colour;
  model->sgInst.solidColour = colour;
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  const ml::mlVec* eye = camera != nullptr ? &camera->pos : &kOrigin;
  gl::glModelSetAllVisible(particle->emitter->model, nullptr, view, eye);
  for (uint32_t pass = 0; pass < 3; ++pass) {
    const uint32_t order = pass == 0 ? 8u : pass;
    gl::glModelDrawPYRScaleVec(particle->emitter->model, &particle->dynamics.pos, &rot, &scale, order, nullptr);
  }
}
DETIP_NATIVE(sub_8221E4F0, fxNextGenDrawModelParticle);

}  // namespace detip::native::fx
