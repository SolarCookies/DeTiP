// The exposure, bloom and colour curve recorded on the frame (post_work.h), ported from the old game's native renderer
// (post_work_frame.cpp). Each step is a render pass of its own on the target it draws into, the pass's own target
// (the post surface) resumed for the composite.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <unordered_map>

#include "render/deferred/deferred_lighting.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_target.h"
#include "render/frame/frame_targets.h"
#include "render/post/post_work.h"
#include "render/render_log.h"
#include "render/render_quality.h"

namespace detip::native::render::post {

namespace {

using frame::FrameTarget;

constexpr rhi::Format kLevelFormat = rhi::Format::kRGBA8;  // the game's A8R8G8B8 targets
constexpr rhi::Format kAdaptedFormat = rhi::Format::kR32Float;

// Whether the lighter chain draws the levels: the platform's choice, or DETIP_LIGHT_POST=1 to compare the two chains on a PC.
bool UsesLightChain() {
  static const bool forced = [] {
    const char* value = std::getenv("DETIP_LIGHT_POST");
    return value != nullptr && value[0] == '1';
  }();
  return forced || quality::LightPost();
}

// The post shaders, pipelines and targets on the frame's device, kept in the frame's cache. Render thread only.
class FramePostResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    vs_ = device_->GetShader(rhi::Stage::kVertex, "NativePostVS");
    ps_[size_t(Pass::kBox9)] = device_->GetShader(rhi::Stage::kFragment, "NativePostBox9PS");
    ps_[size_t(Pass::kReduce)] = device_->GetShader(rhi::Stage::kFragment, "NativePostReducePS");
    ps_[size_t(Pass::kGlow)] = device_->GetShader(rhi::Stage::kFragment, "NativePostGlowPS");
    ps_[size_t(Pass::kBright)] = device_->GetShader(rhi::Stage::kFragment, "NativePostBrightPS");
    ps_[size_t(Pass::kComposite)] = device_->GetShader(rhi::Stage::kFragment, "NativePostCompositePS");
    ps_[size_t(Pass::kLuminance)] = device_->GetShader(rhi::Stage::kFragment, "NativePostLuminancePS");
    ps_[size_t(Pass::kAdapt)] = device_->GetShader(rhi::Stage::kFragment, "NativePostAdaptPS");
    ps_[size_t(Pass::kStageComposite)] = device_->GetShader(rhi::Stage::kFragment, "NativePostStageCompositePS");
    ps_[size_t(Pass::kScreenBlur)] = device_->GetShader(rhi::Stage::kFragment, "NativePostScreenBlurPS");
    bool ready = vs_ != nullptr;
    for (const rhi::Shader* ps : ps_) {
      ready = ready && ps;
    }
    if (!ready) {
      LogError("post: the post processing shaders could not be created");
      failed_ = true;
      return false;
    }
    return true;
  }

  // The pass's pipeline for a target of this format, drawing over every other target of its render pass untouched.
  const rhi::GraphicsPipeline* Pipeline(Pass pass, const rhi::RenderPassDesc& target) {
    rhi::GraphicsPipelineDesc desc;
    target.TargetFormats(desc);
    for (uint32_t i = 1; i < desc.colour_count; ++i) {
      desc.blend[i].write_mask = 0;
    }
    desc.vertex = vs_;
    desc.fragment = ps_[size_t(pass)];
    const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
    if (!pipeline) {
      LogError("post: a post processing pipeline ({}) could not be created", uint32_t(pass));
    }
    return pipeline;
  }

  FrameTarget copy;                         // the post surface as it was (g_sceneColorCopyTex)
  uint64_t scene_read_frame = ~0ull;        // the frame whose exposure pass last read the scene's colour in its place
  std::array<FrameTarget, kLevels> bloom;   // g_downsampleTex[0..5] of the bloom chain, at the target's scale
  FrameTarget bloom_scratch;                // the other side of the bright pass and the blurs at level L
  std::array<FrameTarget, kLevels> luminance;  // the luminance chain, at the game's sizes
  std::array<FrameTarget, 2> adapted;       // the adapted luminance, 1x1, this frame's and last frame's
  uint32_t adapted_current = 0;
  bool adapted_valid = false;
  // The viewport stage's bloom (StageBloomWork): its rectangle copied, its downsamples, and the other side of its blurs.
  FrameTarget stage_copy;
  std::array<FrameTarget, kStageLevel + 1> stage_levels;
  FrameTarget stage_scratch;
  // The screen blur (ScreenBlurWork): the target as it was (g_sceneColorTex) and its two downsamples (g_downsampleTex[0]
  // and [1]).
  FrameTarget blur_copy;
  std::array<FrameTarget, 2> blur_levels;

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  const rhi::Shader* vs_ = nullptr;
  std::array<const rhi::Shader*, size_t(Pass::kCount)> ps_{};
};

// The sources of one draw: s0 and s1, each a target with the sampling it is read with, and the adapted luminance.
struct Sources {
  const FrameTarget* s0 = nullptr;
  Sampling sampling0 = kPointClamp;
  const FrameTarget* s1 = nullptr;
  Sampling sampling1 = kLinearClamp;
  const FrameTarget* adapted = nullptr;
};

// One full draw of a pass, into `into` (a render pass of its own) or into the context's pass's own target (resumed),
// over `width` by `height` pixels from the top left. False when its pipeline is not there.
bool Draw(frame::FrameContext& context, FramePostResources& r, Pass pass, FrameTarget* into, uint32_t width, uint32_t height, const Sources& sources, const PostConstants& constants) {
  rhi::CommandList* commands = context.commands;
  const rhi::RenderPassDesc target = into ? into->WholePass() : context.pass_targets;
  const rhi::GraphicsPipeline* pipeline = r.Pipeline(pass, target);
  if (!pipeline) {
    return false;
  }
  if (into) {
    commands->BeginRenderPass(target);
  } else {
    context.Resume();
  }
  const frame::FrameBindings& b = *context.bindings;
  const auto slot = [&](const FrameTarget* t, const Sampling& sampling) { return t && t->texture ? rhi::TextureBinding{t->texture.get(), b.Sampler(sampling)} : b.Empty(); };
  const std::array<rhi::TextureBinding, 3> slots = {slot(sources.s0, sources.sampling0), slot(sources.s1 ? sources.s1 : sources.s0, sources.sampling1), slot(sources.adapted, kPointClamp)};
  commands->SetPipeline(pipeline);
  commands->SetViewport({0.0f, 0.0f, float(width), float(height)});
  commands->SetScissor({0, 0, int32_t(width), int32_t(height)});
  commands->SetTextures(rhi::Stage::kFragment, 0, slots);
  commands->PushUniforms(rhi::Stage::kFragment, 0, constants);
  commands->Draw(3);
  if (into) {
    commands->EndRenderPass();
  }
  return true;
}

// A rectangle of the pass's target copied into `to` (outside any render pass).
void CopyFromTarget(frame::FrameContext& context, rhi::Texture* target, FrameTarget& to, uint32_t width, uint32_t height) {
  rhi::TextureRegion from;
  from.texture = target;
  from.width = width;
  from.height = height;
  context.commands->CopyTexture({to.texture.get()}, from);
}

// The image as it is, in the frame's own exposure pass: the scene's colour target, which the frame script copied the
// post surface into after stage 3 (frame_script.cpp). Nothing else draws in the exposure pass, so until its first post
// record has drawn, that copy is the image, and reading it saves copying the whole screen again (docs/native_profiling.md
// 17). Null anywhere else: another view's pass, a second post record, or targets that differ.
std::optional<FrameTarget> SceneColourImage(const frame::FrameContext& context, const FramePostResources& r, const rhi::Texture* target) {
  const frame::FrameTargets& targets = *context.targets;
  if (context.pass != PassId::kExposureBloom || target != targets.Texture(Target::kPost) || r.scene_read_frame == context.frame) {
    return std::nullopt;
  }
  rhi::TexturePtr scene = targets.Shared(Target::kSceneColour);
  if (!scene || scene->desc.format != target->desc.format || targets.Width(Target::kSceneColour) != context.width || targets.Height(Target::kSceneColour) != context.height) {
    return std::nullopt;
  }
  FrameTarget image;
  image.texture = std::move(scene);
  image.width = context.width;
  image.height = context.height;
  image.format = target->desc.format;
  return image;
}

// A level of the bloom's chain, at the target's scale against the game's screen; null when it could not be made.
FrameTarget* BloomLevel(const frame::FrameContext& context, FramePostResources& r, const PostWork& work, uint32_t level) {
  const float scale = float(context.width) / float(work.game_width);  // target pixels per game pixel
  uint32_t w = 0, h = 0;
  LevelSize(work.game_width, work.game_height, level, &w, &h);
  return frame::EnsureFrameTarget(context, r.bloom[level], std::max(uint32_t(float(w) * scale + 0.5f), 1u), std::max(uint32_t(float(h) * scale + 0.5f), 1u), kLevelFormat);
}

// A level of the luminance chain, at the game's size.
FrameTarget* LuminanceLevel(const frame::FrameContext& context, FramePostResources& r, const PostWork& work, uint32_t level) {
  uint32_t w = 0, h = 0;
  LevelSize(work.game_width, work.game_height, level, &w, &h);
  return frame::EnsureFrameTarget(context, r.luminance[level], w, h, kLevelFormat);
}

// The adapted luminance after this frame's, whose chain ended in `last`; null when it could not be made.
const FrameTarget* Adapt(frame::FrameContext& context, FramePostResources& r, const PostConstants& base, const FrameTarget& last) {
  const uint32_t previous = r.adapted_current;
  r.adapted_current ^= 1;
  FrameTarget* current = frame::EnsureFrameTarget(context, r.adapted[r.adapted_current], 1, 1, kAdaptedFormat);
  if (!current || !frame::EnsureFrameTarget(context, r.adapted[previous], 1, 1, kAdaptedFormat)) {
    return nullptr;
  }
  PostConstants c = base;
  c.lum[1] = float(last.width * last.height);
  c.lum[3] = r.adapted_valid ? 0.0f : 1.0f;  // the first frame starts from 1 (sceneCreate resets it to 1)
  Draw(context, r, Pass::kAdapt, current, 1, 1, {&last, kPointClamp, nullptr, kLinearClamp, &r.adapted[previous]}, c);
  r.adapted_valid = true;
  return current;
}

// What the composite reads: the adapted luminance and the bloom, each null when it is off.
struct ChainEnds {
  const FrameTarget* adapted = nullptr;
  const FrameTarget* bloom = nullptr;
};

// The original's chains. The luminance's at the game's sizes and its adaptation (auto exposure); then the bloom's: level i
// from level i - 1 (the first from the image), taps one source texel apart in the game's texture coordinates, then the
// bright pass and the blurs at the last level, between the level and a scratch target. False when a target could not be made.
bool GameChain(frame::FrameContext& context, FramePostResources& r, const PostWork& work, PostConstants& base, const FrameTarget* image, ChainEnds* ends) {
  const PostParams& params = work.params;
  if (params.auto_exposure) {
    const FrameTarget* from = image;
    for (uint32_t i = 0; i < kLevels; ++i) {
      FrameTarget* level = LuminanceLevel(context, r, work, i);
      if (!level) {
        return false;
      }
      PostConstants c = base;
      c.source_texel[0] = 1.0f / float(from->width);
      c.source_texel[1] = 1.0f / float(from->height);
      Draw(context, r, Pass::kLuminance, level, level->width, level->height, {from, kLinearClamp}, c);
      from = level;
    }
    ends->adapted = Adapt(context, r, base, *from);
    if (!ends->adapted) {
      return false;
    }
    base.flags[3] = 1;  // the exposure comes from the adapted luminance
  }
  if (!params.bloom) {
    return true;
  }
  const FrameTarget* from = image;
  const uint32_t last = std::min(params.level, kLevels - 1);
  uint32_t w = 0, h = 0;
  for (uint32_t i = 0; i <= last; ++i) {
    FrameTarget* level = BloomLevel(context, r, work, i);
    if (!level) {
      return false;
    }
    LevelSize(work.game_width, work.game_height, i, &w, &h);
    PostConstants c = base;
    SetBox9(c, 0.5f / float(w), 0.5f / float(h));
    Draw(context, r, Pass::kBox9, level, level->width, level->height, {from, kPointClamp, nullptr, kLinearClamp, ends->adapted}, c);
    from = level;
  }
  FrameTarget* level = &r.bloom[last];
  FrameTarget* scratch = frame::EnsureFrameTarget(context, r.bloom_scratch, level->width, level->height, kLevelFormat);
  if (!scratch) {
    return false;
  }
  // Native: Soft Bloom (render/render_quality.h), on a frame drawn deferred: a wider, gentler bloom, its blurs further
  // apart and more of them, its bright pass a little weaker.
  const float soft = deferred::FrameDrawnDeferred(context) ? quality::SoftBloom() : 0.0f;
  PostConstants bright = base;
  bright.params[0] = params.bloom_strength * (1.0f - 0.2f * std::min(soft, 1.0f));  // times min(exposure, 1) in the shader when the exposure is adapted
  Draw(context, r, Pass::kBright, scratch, scratch->width, scratch->height, {level, kPointClamp, nullptr, kLinearClamp, ends->adapted}, bright);
  FrameTarget* ping = scratch;
  FrameTarget* pong = level;
  const uint32_t passes = kBlurPasses[last] + uint32_t(2.0f * soft + 0.5f);
  const float radius = params.blur_radius * (1.0f + soft);
  for (uint32_t pass = 0; pass < passes; ++pass) {
    PostConstants blur = base;
    SetBox9(blur, radius / float(w), radius / float(h));
    Draw(context, r, Pass::kBox9, pong, pong->width, pong->height, {ping, kPointClamp, nullptr, kLinearClamp, ends->adapted}, blur);
    std::swap(ping, pong);
  }
  ends->bloom = ping;
  return true;
}

// The lighter chain (quality::LightPost): the same levels' ends in about a third of the passes. One image is made smaller
// for both, four times a pass, down to the bloom's level; the luminance's last level comes from that, and the bright pass
// and its blurs are one draw. False when a target could not be made.
bool LightChain(frame::FrameContext& context, FramePostResources& r, const PostWork& work, PostConstants& base, const FrameTarget* image, ChainEnds* ends) {
  const PostParams& params = work.params;
  const auto reduce = [&](const FrameTarget* from, FrameTarget* into) {
    PostConstants c = base;
    c.source_texel[0] = 0.25f / float(into->width);
    c.source_texel[1] = 0.25f / float(into->height);
    Draw(context, r, Pass::kReduce, into, into->width, into->height, {from, kLinearClamp}, c);
    return into;
  };
  const uint32_t last = std::min(params.level, kLevels - 1);
  const FrameTarget* from = image;
  for (uint32_t level = last % 2 == 0 ? 0 : 1; level <= last; level += 2) {
    FrameTarget* into = BloomLevel(context, r, work, level);
    if (!into) {
      return false;
    }
    from = reduce(from, into);
  }
  if (params.auto_exposure) {
    FrameTarget* luminance = LuminanceLevel(context, r, work, kLevels - 1);
    ends->adapted = luminance ? Adapt(context, r, base, *reduce(from, luminance)) : nullptr;
    if (!ends->adapted) {
      return false;
    }
    base.flags[3] = 1;  // the exposure comes from the adapted luminance
  }
  if (params.bloom) {
    FrameTarget* glow = frame::EnsureFrameTarget(context, r.bloom_scratch, from->width, from->height, kLevelFormat);
    if (!glow) {
      return false;
    }
    uint32_t w = 0, h = 0;
    LevelSize(work.game_width, work.game_height, last, &w, &h);
    PostConstants c = base;
    c.params[0] = params.bloom_strength;
    c.source_texel[0] = params.blur_radius / float(w);
    c.source_texel[1] = params.blur_radius / float(h);
    Draw(context, r, Pass::kGlow, glow, glow->width, glow->height, {from, kPointClamp, nullptr, kLinearClamp, ends->adapted}, c);
    ends->bloom = glow;
  }
  return true;
}

}  // namespace

bool PostWork::Record(frame::FrameContext& context) const {
  if (context.ColourTexture() == nullptr) {
    return true;
  }
  FramePostResources& r = context.cache->Get<FramePostResources>();
  // The post surface holds nothing until the frame's first exposure has drawn (SceneColourImage).
  const bool first = context.pass == PassId::kExposureBloom && r.scene_read_frame != context.frame;
  const bool composed = Compose(context);
  if (!composed && first) {
    context.CopySceneColour();
  }
  return composed;
}

bool PostWork::Compose(frame::FrameContext& context) const {
  FramePostResources& r = context.cache->Get<FramePostResources>();
  if (!r.Init(context)) {
    return false;
  }
  rhi::Texture* target = context.ColourTexture();
  const uint32_t target_width = context.width, target_height = context.height;

  PostConstants base{};
  base.flags[0] = params.auto_exposure;
  base.flags[1] = params.bloom;
  base.flags[2] = params.curve;
  base.exposure[0] = params.key;
  base.exposure[1] = params.exposure_base;
  base.exposure[2] = params.exposure_scale;
  base.exposure[3] = params.adaptation_rate;
  base.lum[0] = params.luminance_power;
  base.lum[2] = params.bloom_strength;
  for (int k = 0; k < 11; ++k) {
    base.curve[k][0] = params.curve_table[k];
  }

  // Pass 6: the image as it is, the source of everything else: the scene's colour where it already holds it, else a copy.
  const std::optional<FrameTarget> scene_image = SceneColourImage(context, r, target);
  const FrameTarget* image = &r.copy;
  if (scene_image) {
    image = &*scene_image;
    r.scene_read_frame = context.frame;
  } else {
    if (!frame::EnsureFrameTarget(context, r.copy, target_width, target_height, target->desc.format)) {
      return false;
    }
    CopyFromTarget(context, target, r.copy, target_width, target_height);
  }

  // Passes 7 and 8. The lighter chain's glow stands for three blurs, which every level but the last has, and for no Soft
  // Bloom, which is the deferred renderer's.
  ChainEnds ends;
  const bool light = UsesLightChain() && kBlurPasses[std::min(params.level, kLevels - 1)] == 3 && !deferred::FrameDrawnDeferred(context);
  if (!(light ? LightChain(context, r, *this, base, image, &ends) : GameChain(context, r, *this, base, image, &ends))) {
    return false;
  }

  // Pass 9: the composite over the post surface: the image (point), the bloom (linear).
  PostConstants composite = base;
  composite.params[0] = 1.0f;  // the exposure without auto exposure (not read then)
  return Draw(context, r, Pass::kComposite, nullptr, target_width, target_height, {image, kPointClamp, ends.bloom, kLinearClamp, ends.adapted}, composite);
}

bool StageBloomWork::Record(frame::FrameContext& context) const {
  FramePostResources& r = context.cache->Get<FramePostResources>();
  if (!r.Init(context)) {
    return false;
  }
  rhi::Texture* target = context.ColourTexture();
  if (!target) {
    return true;
  }
  // The rectangle, inside the target.
  const uint32_t rect_width = std::clamp(width, 1u, context.width);
  const uint32_t rect_height = std::clamp(height, 1u, context.height);

  // The rectangle as the stage drew it.
  if (!frame::EnsureFrameTarget(context, r.stage_copy, rect_width, rect_height, target->desc.format)) {
    return true;
  }
  CopyFromTarget(context, target, r.stage_copy, rect_width, rect_height);

  // Its downsamples to kStageLevel, as the game's: each level half the last, a 3x3 box between source texels.
  const FrameTarget* from = &r.stage_copy;
  for (uint32_t i = 0; i <= kStageLevel; ++i) {
    uint32_t w = 0, h = 0;
    LevelSize(rect_width, rect_height, i, &w, &h);
    FrameTarget* level = frame::EnsureFrameTarget(context, r.stage_levels[i], w, h, kLevelFormat);
    if (!level) {
      return true;
    }
    PostConstants c{};
    SetBox9(c, 0.5f / float(w), 0.5f / float(h));
    Draw(context, r, Pass::kBox9, level, level->width, level->height, {from}, c);
    from = level;
  }
  // The bright pass into the scratch, then the game's blurs between it and the last level.
  FrameTarget* level = &r.stage_levels[kStageLevel];
  FrameTarget* scratch = frame::EnsureFrameTarget(context, r.stage_scratch, level->width, level->height, kLevelFormat);
  if (!scratch) {
    return true;
  }
  PostConstants bright{};
  bright.params[0] = strength;
  Draw(context, r, Pass::kBright, scratch, scratch->width, scratch->height, {level}, bright);
  FrameTarget* ping = scratch;
  FrameTarget* pong = level;
  for (uint32_t pass = 0; pass < kBlurPasses[kStageLevel]; ++pass) {
    PostConstants blur{};
    SetBox9(blur, 1.0f / float(level->width), 1.0f / float(level->height));
    Draw(context, r, Pass::kBox9, pong, pong->width, pong->height, {ping}, blur);
    std::swap(ping, pong);
  }

  // Added back over the rectangle.
  PostConstants composite{};
  Draw(context, r, Pass::kStageComposite, nullptr, rect_width, rect_height, {&r.stage_copy, kPointClamp, ping, kLinearClamp}, composite);
  return true;
}

bool ScreenBlurWork::Record(frame::FrameContext& context) const {
  FramePostResources& r = context.cache->Get<FramePostResources>();
  if (!r.Init(context)) {
    return false;
  }
  rhi::Texture* target = context.ColourTexture();
  if (!target) {
    return true;
  }
  // The target as it is (Resolve to g_sceneColorTex), then its two downsamples, each a 3x3 box between source texels.
  if (!frame::EnsureFrameTarget(context, r.blur_copy, context.width, context.height, target->desc.format)) {
    return true;
  }
  CopyFromTarget(context, target, r.blur_copy, context.width, context.height);
  const FrameTarget* from = &r.blur_copy;
  for (uint32_t i = 0; i < r.blur_levels.size(); ++i) {
    uint32_t w = 0, h = 0;
    LevelSize(context.width, context.height, i, &w, &h);
    FrameTarget* level = frame::EnsureFrameTarget(context, r.blur_levels[i], w, h, kLevelFormat);
    if (!level) {
      return true;
    }
    PostConstants c{};
    SetBox9(c, 0.5f / float(w), 0.5f / float(h));
    Draw(context, r, Pass::kBox9, level, level->width, level->height, {from, kLinearClamp}, c);
    from = level;
  }
  // The blur mixed over the whole target with the target as it was.
  PostConstants blend{};
  blend.params[0] = blur_share;
  blend.params[1] = scene_share;
  blend.params[2] = 1.0f;
  blend.params[3] = 1.0f;
  Draw(context, r, Pass::kScreenBlur, nullptr, context.width, context.height, {from, kLinearClamp, &r.blur_copy, kLinearClamp}, blend);
  return true;
}

}  // namespace detip::native::render::post
