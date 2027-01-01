// The depth of field, fog, darkness tint and light pools recorded on the frame (dof_work.h), ported from the old game's
// native renderer (dof_work_frame.cpp). The light pools and the far field are render passes of their own; the
// composite draws in the pass's own target (the post surface), resumed.

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <vector>

#include "render/deferred/deferred_lighting.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_states.h"
#include "render/models/model_coats.h"
#include "render/render_quality.h"
#include "render/frame/frame_target.h"
#include "render/frame/frame_targets.h"
#include "render/frame/frame_textures.h"
#include "render/post/dof_work.h"
#include "render/raytracing/ray_bounce.h"
#include "render/raytracing/ray_direct.h"
#include "render/render_log.h"

namespace detip::native::render::post {

namespace {

using frame::FrameTarget;

constexpr rhi::Format kTargetFormat = rhi::Format::kRGBA8;  // the game's A8R8G8B8 targets
constexpr Sampling kNoiseSampling{Address::kWrap, Address::kWrap, Filter::kLinear, Filter::kPoint, Filter::kPoint};
constexpr Target kFarField = Target::kDownsample;           // H1, half size (g_downsampleTex[0])
constexpr uint32_t kSlots = 8;                               // the game's s0..s7

// The improved lighting's glow (docs/native_deferred.md 11.9): the game makes its night mostly in this pass, darkening
// the lit scene toward a tinted grey, so the improved lights' light drawn before it is darkened away. Each light is drawn
// again here as a pool of the game's shape (fading from half its reach out, as the game's pools do from half their
// radius, game/draw/draw_postprocess_render.cpp) in its own colour into the glow target, which the composite adds after
// the darkness. Its colour is the light's, each channel at most 1 (the target is 8 bit).
constexpr float kPoolInnerRadius = 0.5f;

// A screen rectangle in the game's pixels covering a sphere, through the camera the game's light volume constants carry
// (the view to world rows, the ray's tangents, the near plane), as the game's own pools are placed; false when it is wholly
// off the screen or behind the camera. A sphere that reaches the camera covers the whole screen: its pool is still drawn
// round the light's place in the world (dropping it, as before, put a lamp's or a Sherbat's light out whenever the camera
// came within its reach: docs/native_deferred.md 11.22).
bool ImprovedPoolRect(const DofConstants& c, uint32_t width, uint32_t height, const float (&position)[3], float radius, float (&out)[4], float (&centre_uv)[2]) {
  float v[3];
  for (int j = 0; j < 3; ++j) {
    v[j] = 0.0f;
    for (int i = 0; i < 3; ++i) {
      v[j] += c.light_view_to_world[i][j] * (position[i] - c.light_view_to_world[i][3]);
    }
  }
  const float tan_x = c.light_ray[0];
  const float tan_y = -c.light_ray[1];
  const float far_plane = c.light_depth[2] != 0.0f ? 1.0f / c.light_depth[2] : 1.0f;
  const float near_plane = (1.0f - c.light_depth[3]) * far_plane;
  const float depth = -v[2];
  const float w = float(width);
  const float h = float(height);
  if (depth + radius <= near_plane || tan_x <= 0.0f || tan_y <= 0.0f) {
    return false;
  }
  centre_uv[0] = -1.0f;  // off the screen: a glowing model's colour cannot be read there
  centre_uv[1] = -1.0f;
  if (depth - radius <= near_plane) {
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = float(width);
    out[3] = float(height);
    return true;
  }
  const float x = (v[0] / depth / tan_x * 0.5f + 0.5f) * w;
  const float y = (0.5f - v[1] / depth / tan_y * 0.5f) * h;
  centre_uv[0] = x / w;
  centre_uv[1] = y / h;
  const float reach = radius / (depth - radius) * (h * 0.5f) / tan_y + 2.0f;
  out[0] = std::max(x - reach, 0.0f);
  out[1] = std::max(y - reach, 0.0f);
  out[2] = std::min(x + reach, w);
  out[3] = std::min(y + reach, h);
  return out[0] < out[2] && out[1] < out[3];
}

// shaders/render_post_bounce.hlsl's second block: the probes' grid (raytracing::BounceGrid), and x of `forward` 1 when the
// surfaces drawn forward read the probes at their own points.
struct BounceGlowGrid {
  int32_t cell[4];
  uint32_t size[4];
  float params[4];
  uint32_t forward[4];
};

// shaders/render_post_raylights.hlsl's second block: the camera the ray traced lights' result measured its distances from,
// and x, y its size, z 1 when the fills' depth is bound, w 1 for the test's view (DETIP_RAY_LIGHTS_VIEW).
struct RayLightsGlowExtra {
  float camera[4];
  uint32_t result[4];
};

// One improved light's glow pool: the falloff of a game pool of the light's reach (x, y), the light's colour in the
// falloff's z and w and the centre's w (shaders/render_post_dof.hlsl NativeImprovedGlowPS); for a glowing model also where
// it shows on the screen and how far round that its pixels are read for its colour (in uv), and its strength.
struct GlowPool {
  PoolLight pool{};
  bool emissive = false;
  bool whole_screen = false;  // the glowing pixels kept through the night (Moonlit Nights), not a light's pool
  bool tints = false;         // lights the surface's brightness in its own colour (a glowing pinata's light)
  float centre_uv[2] = {};
  float read_radius = 0.0f;
};

// The share of a glowing model's light's on screen reach its own pixels take (its reach is kEmissiveReach times its
// bounds' radius, render/models/model_work_frame.cpp), where its colour is read.
constexpr float kEmissiveReadShare = 0.25f;

// How much of a glowing pixel's own colour Moonlit Nights keeps through the night's darkness (the G-buffer's emissive,
// which the darkness would dim with the rest), so the lava, the signs and glowing patterns glow at night.
constexpr float kEmissiveNightKeep = 0.45f;

// The frame's improved lights as glow pools; with the ray traced bounce (`bounce`), the glowing things' lights it took
// over are left out (docs/native_sdl_raytracing.md 13.3 and 18). With the ray traced lights the frame has no improved
// light at all (models/model_work_frame.cpp AddLights).
std::vector<GlowPool> ImprovedPools(const DofConstants& c, uint32_t width, uint32_t height, std::span<const deferred::PointLight> lights, bool bounce) {
  std::vector<GlowPool> pools;
  for (const deferred::PointLight& light : lights) {
    const float brightest = std::max({light.colour[0], light.colour[1], light.colour[2]});
    if (light.reach <= 0.0f || brightest <= 0.0f || !light.glows || (bounce && light.bounce_source)) {
      continue;
    }
    const float fade = light.reach - light.reach * kPoolInnerRadius;
    GlowPool glow;
    PoolLight& pool = glow.pool;
    pool.falloff[0] = -1.0f / fade;
    pool.falloff[1] = light.reach / fade;
    // A glowing model's colour comes from its pixels' emissive where they have one, else from its light's colour.
    const float held = light.authored ? std::max(brightest, 1.0f) : 1.0f;
    pool.falloff[2] = std::min(light.colour[0] / held, 1.0f);
    pool.falloff[3] = std::min(light.colour[1] / held, 1.0f);
    pool.cone = light.cone;
    std::copy_n(light.position, 3, pool.centre);
    pool.centre[3] = std::min(light.colour[2] / held, 1.0f);
    if (!ImprovedPoolRect(c, width, height, light.position, light.reach, pool.rect, glow.centre_uv)) {
      continue;
    }
    glow.emissive = light.emissive && glow.centre_uv[0] != -1.0f;  // the camera within its reach: its own colour
    glow.tints = light.tints;
    glow.read_radius = (pool.rect[2] - pool.rect[0]) * 0.5f / float(width) * kEmissiveReadShare;
    pools.push_back(glow);
  }
  return pools;
}

// The depth of field shaders, pipelines and targets on the frame's device, kept in the frame's cache. Render thread only.
class FrameDofResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    screen_vs_ = device_->GetShader(rhi::Stage::kVertex, "NativeDofScreenVS");
    light_vs_ = device_->GetShader(rhi::Stage::kVertex, "NativeLightVolumeVS");
    ps_[size_t(DofPass::kLightVolume)] = device_->GetShader(rhi::Stage::kFragment, "NativeLightVolumePS");
    ps_[size_t(DofPass::kDownsample)] = device_->GetShader(rhi::Stage::kFragment, "NativeDofDownsamplePS");
    ps_[size_t(DofPass::kDownsampleHaze)] = device_->GetShader(rhi::Stage::kFragment, "NativeDofDownsampleHazePS");
    ps_[size_t(DofPass::kComposite)] = device_->GetShader(rhi::Stage::kFragment, "NativeDofCompositePS");
    ps_[size_t(DofPass::kCompositeHeld)] = device_->GetShader(rhi::Stage::kFragment, "NativeDofCompositeHeldPS");
    glow_ps_ = device_->GetShader(rhi::Stage::kFragment, "NativeImprovedGlowPS");  // optional: no glow without it
    bounce_ps_ = device_->GetShader(rhi::Stage::kFragment, "NativeBounceGlowPS");   // optional: no bounce glow without it
    ray_lights_ps_ = device_->GetShader(rhi::Stage::kFragment, "NativeRayLightsGlowPS");  // optional: no ray traced lights without it
    bool ready = screen_vs_ && light_vs_;
    for (const rhi::Shader* ps : ps_) {
      ready = ready && ps;
    }
    if (!ready) {
      LogError("post: the depth of field shaders could not be created");
      failed_ = true;
      return false;
    }
    return true;
  }

  const rhi::GraphicsPipeline* Pipeline(DofPass pass, const rhi::RenderPassDesc& target) {
    rhi::GraphicsPipelineDesc desc;
    target.TargetFormats(desc);
    for (uint32_t i = 1; i < desc.colour_count; ++i) {
      desc.blend[i].write_mask = 0;
    }
    desc.vertex = pass == DofPass::kLightVolume ? light_vs_ : screen_vs_;
    desc.fragment = ps_[size_t(pass)];
    if (pass == DofPass::kLightVolume) {
      desc.blend[0] = frame::AdditiveBlendTarget();  // the pools add up (ONE, ONE), clamped by the 8 bit target
    }
    const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
    if (!pipeline) {
      LogError("post: a depth of field pipeline ({}) could not be created", uint32_t(pass));
    }
    return pipeline;
  }

  // The improved lighting's glow pools (the light volumes' vertex shader and blend), null without the shader.
  const rhi::GraphicsPipeline* GlowPipeline(const rhi::RenderPassDesc& target) {
    if (glow_ps_ == nullptr) {
      return nullptr;
    }
    rhi::GraphicsPipelineDesc desc;
    target.TargetFormats(desc);
    desc.vertex = light_vs_;
    desc.fragment = glow_ps_;
    desc.blend[0] = frame::AdditiveBlendTarget();
    return device_->GetPipeline(desc);
  }

  // The ray traced bounce's glow, drawn over the whole glow target the same way; null without the shader.
  const rhi::GraphicsPipeline* BounceGlowPipeline(const rhi::RenderPassDesc& target) {
    if (bounce_ps_ == nullptr) {
      return nullptr;
    }
    rhi::GraphicsPipelineDesc desc;
    target.TargetFormats(desc);
    desc.vertex = light_vs_;
    desc.fragment = bounce_ps_;
    desc.blend[0] = frame::AdditiveBlendTarget();
    return device_->GetPipeline(desc);
  }

  // The ray traced lights' glow, drawn over the whole glow target the same way; null without the shader.
  const rhi::GraphicsPipeline* RayLightsGlowPipeline(const rhi::RenderPassDesc& target) {
    if (ray_lights_ps_ == nullptr) {
      return nullptr;
    }
    rhi::GraphicsPipelineDesc desc;
    target.TargetFormats(desc);
    desc.vertex = light_vs_;
    desc.fragment = ray_lights_ps_;
    desc.blend[0] = frame::AdditiveBlendTarget();
    return device_->GetPipeline(desc);
  }

  // The haze's noise as a texture: null without one.
  const rhi::Texture* Noise(const frame::FrameContext& context, const std::shared_ptr<const std::vector<uint8_t>>& texels) {
    if (!texels || texels->size() != size_t(kNoiseSize) * kNoiseSize * 2) {
      return nullptr;
    }
    if (noise_texels_ != texels) {
      if (!noise_) {
        rhi::TextureDesc desc;
        desc.width = desc.height = kNoiseSize;
        desc.format = rhi::Format::kRG8Snorm;
        desc.name = "haze noise";
        noise_ = device_->CreateTexture(desc);
        if (!noise_) {
          return nullptr;
        }
      }
      context.commands->UploadTexture({noise_.get()}, *texels);
      noise_texels_ = texels;
    }
    return noise_.get();
  }

  FrameTarget light_volumes;  // R: the pools' falloff (what the game resolves into the screen mask texture)
  FrameTarget improved_glow;  // the improved lighting's glow, made on the first frame that has it
  uint64_t improved_glow_frame = ~uint64_t(0);  // the frame that last drew it

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  const rhi::Shader* screen_vs_ = nullptr;
  const rhi::Shader* light_vs_ = nullptr;
  const rhi::Shader* glow_ps_ = nullptr;
  const rhi::Shader* bounce_ps_ = nullptr;
  const rhi::Shader* ray_lights_ps_ = nullptr;
  std::array<const rhi::Shader*, size_t(DofPass::kCount)> ps_{};
  rhi::TexturePtr noise_;
  std::shared_ptr<const std::vector<uint8_t>> noise_texels_;
};

// A pass's slots: the game's s0..s7, each a texture with its sampler, and its border mode in the constants.
struct Slots {
  std::array<rhi::TextureBinding, kSlots> bindings;
  std::array<uint32_t, kSlots> borders{};
};

}  // namespace

const rhi::Texture* FrameNightGlow(const frame::FrameContext& context) {
  const FrameDofResources& r = context.cache->Get<FrameDofResources>();
  return r.improved_glow_frame == context.frame ? r.improved_glow.texture.get() : nullptr;
}

bool DofWork::Record(frame::FrameContext& context) const {
  if (context.ColourTexture() == nullptr) {
    return true;
  }
  const bool composed = Compose(context);
  if (!composed) {
    context.CopySceneColour();
  }
  return composed;
}

bool DofWork::Compose(frame::FrameContext& context) const {
  FrameDofResources& r = context.cache->Get<FrameDofResources>();
  if (!r.Init(context)) {
    return false;
  }
  rhi::CommandList* commands = context.commands;
  const frame::FrameBindings& bindings = *context.bindings;

  // The sources: the scene's targets and the installed turbulence.
  const std::array<TextureRef, size_t(DofSource::kCount)> textures = {TargetRef(Target::kSceneColour), TargetRef(Target::kSceneColourCopy), TargetRef(Target::kSceneDepth), turbulence};
  std::array<TextureBinding, size_t(DofSource::kCount)> bound{};
  for (size_t i = 0; i < bound.size(); ++i) {
    if (textures[i].texture) {
      bound[i] = context.textures->Bind(commands, textures[i]);
    }
  }
  // Slot n: a source's texture with this sampling (its own where none is given), or any texture.
  const auto texture_slot = [&](Slots& s, uint32_t n, const rhi::Texture* texture, const Sampling& sampling) {
    s.bindings[n] = texture ? rhi::TextureBinding{texture, bindings.Sampler(sampling)} : bindings.Empty();
    s.borders[n] = texture ? frame::BorderMode(sampling) : 0;
  };
  const auto source_slot = [&](Slots& s, uint32_t n, DofSource source, const Sampling* sampling) {
    const TextureBinding& b = bound[size_t(source)];
    const bool found = b.found && b.kind == TextureKind::k2D;
    texture_slot(s, n, found ? b.texture : nullptr, sampling ? *sampling : textures[size_t(source)].sampling);
  };

  // The pools' target at the post surface's size, and the far field: the frame's half size kDownsample target.
  FrameTarget* light_volumes = frame::EnsureFrameTarget(context, r.light_volumes, context.width, context.height, kTargetFormat);
  rhi::Texture* far_field = context.targets->Texture(kFarField);
  if (!light_volumes || !far_field) {
    return false;
  }

  // One draw over the whole of a target of this size: a render pass of its own, or the pass's own target resumed.
  auto draw = [&](DofPass pass, const rhi::RenderPassDesc* into, uint32_t width, uint32_t height, const DofConstants& constants, const Slots& slots, uint32_t vertices) -> bool {
    const rhi::RenderPassDesc& target_pass = into ? *into : context.pass_targets;
    const rhi::GraphicsPipeline* pipeline = r.Pipeline(pass, target_pass);
    if (!pipeline) {
      return false;
    }
    DofConstants c = constants;
    for (uint32_t n = 0; n < kSlots; ++n) {
      c.samplers[n / 2][(n % 2) * 2] = slots.borders[n];
      c.samplers[n / 2][(n % 2) * 2 + 1] = 0;
    }
    commands->SetPipeline(pipeline);
    commands->SetViewport({0.0f, 0.0f, float(width), float(height)});
    commands->SetScissor({0, 0, int32_t(width), int32_t(height)});
    commands->SetTextures(rhi::Stage::kFragment, 0, slots.bindings);
    commands->PushUniformsBoth(0, c);
    commands->Draw(vertices);
    return true;
  };

  // Pass 1: the pool lights' falloff, added into a target cleared to 0, each over a rect around its projected sphere. A frame with no pools neither clears nor draws the
  // whole screen sized target: the composite reads the null texture's 0 in its place, as it would the cleared target
  // (docs/native_profiling.md 17).
  if (!lights.empty()) {
    commands->BeginRenderPass(light_volumes->ClearPass({0.0f, 0.0f, 0.0f, 0.0f}));
  }
  const rhi::RenderPassDesc light_pass = light_volumes->Pass();
  for (const PoolLight& light : lights) {
    DofConstants c = constants;
    Slots s;
    s.bindings.fill(bindings.Empty());
    source_slot(s, 0, DofSource::kSceneDepth, &kPointClamp);
    std::memcpy(c.screen_rect, light.rect, sizeof(light.rect));
    std::memcpy(c.light_falloff, light.falloff, sizeof(light.falloff));
    std::memcpy(c.light_centre, light.centre, sizeof(light.centre));
    c.light_cone[0] = light.cone;
    draw(DofPass::kLightVolume, &light_pass, light_volumes->width, light_volumes->height, c, s, 6);
  }
  if (!lights.empty()) {
    commands->EndRenderPass();
  }

  // Native: the improved lighting's glow (deferred renderer, Improved Lighting on), drawn like the pools into its own
  // target; without it the composite reads black at slot 7, so the game's picture is unchanged.
  const FrameTarget* glow = nullptr;
  // The ray traced bounce's glow, when it ran this frame: drawn over the whole target before the pools, and the pools of
  // the lights it took over left out.
  raytracing::FrameBounce bounce = raytracing::FrameBounceOf(context);
  if (bounce.width != (context.width + 1) / 2 || bounce.height != (context.height + 1) / 2) {
    bounce = {};  // another view's (the glow target is this frame's screen at half its size)
  }
  // The ray traced lights, when they ran this frame: drawn over the whole target too, the emitters' light at each pixel
  // in the place of the improved lights' pools and of the bounce's glow (docs/native_sdl_raytracing.md 17 and 18).
  raytracing::FrameRayDirect direct = raytracing::FrameRayDirectOf(context);
  if (direct.width != (context.width + 1) / 2 || direct.height != (context.height + 1) / 2) {
    direct = {};
  }
  std::vector<GlowPool> improved = ImprovedPools(constants, game_width, game_height, deferred::FramePointLights(context), bounce.result != nullptr);
  // Moonlit Nights (docs/native_deferred.md 11.10): the glowing pixels kept bright through the night, one pass over the
  // whole screen before the pools, at night only (the game's darkness above 0) and only on a frame drawn deferred.
  const float moonlit = constants.darkness[1];
  const float night = std::clamp(constants.darkness[0] * 1.4f, 0.0f, 1.0f);
  const bool keep_emissive = moonlit > 0.0f && night > 0.0f && deferred::FrameDrawnDeferred(context);
  if (keep_emissive) {
    GlowPool whole;
    whole.pool.rect[2] = float(game_width);
    whole.pool.rect[3] = float(game_height);
    whole.pool.falloff[2] = kEmissiveNightKeep * night * night;
    whole.whole_screen = true;
    improved.insert(improved.begin(), whole);
  }
  if (!improved.empty() || bounce.result != nullptr || direct.result != nullptr) {
    // At half the screen's size each way: the pools are soft, and the composite reads it linearly, so the glow looks the
    // same for a quarter of the pixels (docs/native_deferred.md 11.12).
    FrameTarget* target = frame::EnsureFrameTarget(context, r.improved_glow, (context.width + 1) / 2, (context.height + 1) / 2, kTargetFormat);
    const rhi::GraphicsPipeline* pipeline = target ? r.GlowPipeline(target->Pass()) : nullptr;
    if (pipeline) {
      commands->BeginRenderPass(target->ClearPass({0.0f, 0.0f, 0.0f, 0.0f}));
      // A glowing model's colour from its pixels: the G-buffer's emissive (slot 1); the surface's own colour each light
      // lights: the G-buffer's base (slot 2).
      const TextureBinding emissive_bound = context.textures->Bind(commands, TargetRef(Target::kGBufferEmissive));
      const rhi::Texture* emissive = emissive_bound.found && emissive_bound.kind == TextureKind::k2D ? emissive_bound.texture : nullptr;
      const TextureBinding base_bound = context.textures->Bind(commands, TargetRef(Target::kGBufferBase));
      const rhi::Texture* base = base_bound.found && base_bound.kind == TextureKind::k2D ? base_bound.texture : nullptr;
      // The G-buffer's normal carries each pixel's flags: a character's self lighting is no glow, and a pinata's glow leaves
      // the pinatas out (slot 5, docs/native_deferred.md 11.24).
      const TextureBinding normal_bound = context.textures->Bind(commands, TargetRef(Target::kGBufferNormal));
      const rhi::Texture* flags = normal_bound.found && normal_bound.kind == TextureKind::k2D ? normal_bound.texture : nullptr;
      // A surface drawn forward over the G-buffer (fur shells, the race's grass, water containers: nearer than the fills' depth,
      // slot 3) is lit in its own colour, the scene's colour before the transparent pass (slot 4), not the G-buffer's
      // base under it (docs/native_deferred.md 11.13). The haze strength's y marks the fills' depth bound.
      const rhi::Texture* fill_depth = deferred::FrameFillDepth(context);
      if (const rhi::GraphicsPipeline* bounce_pipeline = bounce.result != nullptr ? r.BounceGlowPipeline(target->Pass()) : nullptr) {
        DofConstants c = constants;
        Slots s;
        s.bindings.fill(bindings.Empty());
        // shaders/render_post_bounce.hlsl: the G-buffer's base; for the surfaces drawn forward (docs/native_sdl_raytracing.md
        // 14) the scene's depth, the fills' depth and the scene's colour before the transparent pass, and the probes.
        texture_slot(s, 0, base, kPointClamp);
        source_slot(s, 1, DofSource::kSceneDepth, &kPointClamp);
        texture_slot(s, 2, fill_depth, kPointClamp);
        source_slot(s, 3, DofSource::kSceneColourCopy, &kPointClamp);
        BounceGlowGrid grid{};
        std::copy_n(bounce.grid.cell, 4, grid.cell);
        std::copy_n(bounce.grid.size, 4, grid.size);
        std::copy_n(bounce.grid.params, 4, grid.params);
        grid.forward[0] = fill_depth != nullptr && bounce.probes != nullptr ? 1u : 0u;
        c.screen_rect[0] = 0.0f;
        c.screen_rect[1] = 0.0f;
        c.screen_rect[2] = float(game_width);
        c.screen_rect[3] = float(game_height);
        // Native fields the game leaves 0: the result's size in the screen size's z and w.
        c.screen_size[2] = float(bounce.width);
        c.screen_size[3] = float(bounce.height);
        for (uint32_t n = 0; n < kSlots; ++n) {
          c.samplers[n / 2][(n % 2) * 2] = s.borders[n];
          c.samplers[n / 2][(n % 2) * 2 + 1] = 0;
        }
        commands->SetPipeline(bounce_pipeline);
        commands->SetViewport({0.0f, 0.0f, float(target->width), float(target->height)});
        commands->SetScissor({0, 0, int32_t(target->width), int32_t(target->height)});
        commands->SetTextures(rhi::Stage::kFragment, 0, std::span(s.bindings.data(), 4));
        const rhi::Buffer* const storage[] = {bounce.result, bounce.probes != nullptr ? bounce.probes : bounce.result};
        commands->SetStorageBuffers(rhi::Stage::kFragment, 0, storage);
        commands->PushUniformsBoth(0, c);
        commands->PushUniforms(rhi::Stage::kFragment, 1, grid);
        commands->Draw(6);
      }
      if (const rhi::GraphicsPipeline* direct_pipeline = direct.result != nullptr ? r.RayLightsGlowPipeline(target->Pass()) : nullptr) {
        DofConstants c = constants;
        Slots s;
        s.bindings.fill(bindings.Empty());
        // shaders/render_post_raylights.hlsl: the G-buffer's base; for the surfaces drawn forward the scene's depth, the
        // fills' depth and the scene's colour before the transparent pass.
        texture_slot(s, 0, base, kPointClamp);
        source_slot(s, 1, DofSource::kSceneDepth, &kPointClamp);
        texture_slot(s, 2, fill_depth, kPointClamp);
        source_slot(s, 3, DofSource::kSceneColourCopy, &kPointClamp);
        RayLightsGlowExtra extra{};
        std::copy_n(direct.camera, 3, extra.camera);
        extra.result[0] = direct.width;
        extra.result[1] = direct.height;
        extra.result[2] = fill_depth != nullptr ? 1u : 0u;
        extra.result[3] = raytracing::RayDirectView() ? 1u : 0u;
        c.screen_rect[0] = 0.0f;
        c.screen_rect[1] = 0.0f;
        c.screen_rect[2] = float(game_width);
        c.screen_rect[3] = float(game_height);
        for (uint32_t n = 0; n < kSlots; ++n) {
          c.samplers[n / 2][(n % 2) * 2] = s.borders[n];
          c.samplers[n / 2][(n % 2) * 2 + 1] = 0;
        }
        commands->SetPipeline(direct_pipeline);
        commands->SetViewport({0.0f, 0.0f, float(target->width), float(target->height)});
        commands->SetScissor({0, 0, int32_t(target->width), int32_t(target->height)});
        commands->SetTextures(rhi::Stage::kFragment, 0, std::span(s.bindings.data(), 4));
        commands->SetStorageBuffers(rhi::Stage::kFragment, 0, std::span(&direct.result, 1));
        commands->PushUniformsBoth(0, c);
        commands->PushUniforms(rhi::Stage::kFragment, 1, extra);
        commands->Draw(6);
      }
      for (const GlowPool& glow_pool : improved) {
        const PoolLight& light = glow_pool.pool;
        DofConstants c = constants;
        Slots s;
        s.bindings.fill(bindings.Empty());
        source_slot(s, 0, DofSource::kSceneDepth, &kPointClamp);
        texture_slot(s, 1, emissive, kPointClamp);
        texture_slot(s, 2, base, kPointClamp);
        texture_slot(s, 3, fill_depth, kPointClamp);
        source_slot(s, 4, DofSource::kSceneColourCopy, &kPointClamp);
        texture_slot(s, 5, flags, kPointClamp);
        c.haze_strength[1] = fill_depth != nullptr ? 1.0f : 0.0f;
        std::memcpy(c.screen_rect, light.rect, sizeof(light.rect));
        std::memcpy(c.light_falloff, light.falloff, sizeof(light.falloff));
        std::memcpy(c.light_centre, light.centre, sizeof(light.centre));
        c.light_cone[0] = light.cone;
        // Native fields the game leaves 0: the ray bias's z marks a glowing model (1) or a light that tints (-1), its w
        // how far round its centre its colour is read; the screen size's z and w where its centre shows.
        c.light_ray_bias[2] = glow_pool.whole_screen ? 2.0f : glow_pool.emissive ? 1.0f : glow_pool.tints ? -1.0f : 0.0f;
        c.light_ray_bias[3] = glow_pool.read_radius;
        c.screen_size[2] = glow_pool.centre_uv[0];
        c.screen_size[3] = glow_pool.centre_uv[1];
        for (uint32_t n = 0; n < kSlots; ++n) {
          c.samplers[n / 2][(n % 2) * 2] = s.borders[n];
          c.samplers[n / 2][(n % 2) * 2 + 1] = 0;
        }
        commands->SetPipeline(pipeline);
        commands->SetViewport({0.0f, 0.0f, float(target->width), float(target->height)});
        commands->SetScissor({0, 0, int32_t(target->width), int32_t(target->height)});
        commands->SetTextures(rhi::Stage::kFragment, 0, s.bindings);
        commands->PushUniformsBoth(0, c);
        commands->Draw(6);
      }
      commands->EndRenderPass();
      glow = target;
      r.improved_glow_frame = context.frame;
    }
  }

  // Pass 2: H1, the far field downsample (scene colour linear, depth point, the haze noise wrapping). The composite takes
  // none of it with the Depth of Field option off (a blend of 0 at the most), so it is not drawn then.
  // Native: a mod's coat in the scene may keep its colour through the darkness (models/model_coats.h), read from it as well.
  const bool held = constants.darkness[0] > 0.0f && models::FrameHoldsColours(context);
  const bool blurs = held || constants.dof_blend[3] > 0.0f;
  if (blurs) {
    Slots s;
    s.bindings.fill(bindings.Empty());
    source_slot(s, 0, DofSource::kSceneColour, &kLinearClamp);
    source_slot(s, 1, DofSource::kSceneDepth, &kPointClamp);
    texture_slot(s, 2, haze ? r.Noise(context, noise) : nullptr, kNoiseSampling);
    const rhi::RenderPassDesc far_pass = context.targets->Pass(std::span<const Target>(&kFarField, 1), Target::kCount);
    commands->BeginRenderPass(far_pass);
    draw(haze ? DofPass::kDownsampleHaze : DofPass::kDownsample, &far_pass, context.targets->Width(kFarField), context.targets->Height(kFarField), constants, s, 3);
    commands->EndRenderPass();
  }

  // Pass 3: the composite into the post surface, from the finished scene. The console averages its two MSAA samples here
  // (docs/re/post.md 3.2: g_sceneColorCopyTex holds sample 1 then, resolved after the transparent pass); the scene here has
  // one (shaders/render_post_dof.hlsl, NativeDofCompositePS).
  Slots s;
  s.bindings.fill(bindings.Empty());
  source_slot(s, 0, DofSource::kSceneColour, &kPointClamp);
  source_slot(s, 2, DofSource::kSceneDepth, &kPointClamp);
  texture_slot(s, 4, blurs ? far_field : nullptr, kLinearClamp);
  source_slot(s, 5, DofSource::kTurbulence, nullptr);
  texture_slot(s, 6, lights.empty() ? nullptr : light_volumes->texture.get(), kPointClamp);
  if (glow != nullptr) {
    texture_slot(s, 7, glow->texture.get(), kLinearClamp);
  }
  // Native: Sky and Fog (render/render_quality.h): the fog takes the sky's light's hue (its brightness kept) at this
  // strength, g_Darkness.z, the hue (its luminance 1) in g_CubeFog.yzw, which the game leaves 0. Only on a frame drawn
  // deferred with the option on; otherwise the game's fog colour as it is.
  DofConstants composite = constants;
  float sky[3];
  const float sky_fog = quality::SkyAndFog();
  if (sky_fog > 0.0f && deferred::FrameSkyLight(context, sky)) {
    const float luminance = 0.299f * sky[0] + 0.587f * sky[1] + 0.114f * sky[2];
    if (luminance > 1e-4f) {
      composite.darkness[2] = sky_fog;
      for (int c = 0; c < 3; ++c) {
        composite.cube_fog[1 + c] = sky[c] / luminance;
      }
    }
  }
  // The white light test (render/render_quality.h): the fog is the sky's light, which is off, so it fades to black.
  if (quality::WhiteLightTest()) {
    std::fill_n(composite.fog_colour, 3, 0.0f);
  }
  context.Resume();
  return draw(held ? DofPass::kCompositeHeld : DofPass::kComposite, nullptr, context.width, context.height, composite, s, 3);
}

}  // namespace detip::native::render::post
