#include "render/deferred/deferred_debug_view.h"

#include <algorithm>
#include <cmath>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_targets.h"
#include "render/frame/frame_textures.h"
#include "render/post/dof_work.h"
#include "render/render_log.h"
#include "render/render_matrix.h"
#include "render/render_quality.h"

namespace detip::native::render::deferred {

namespace {

// How shaders/render_deferred_view.hlsl reads a source (kRead*).
enum ViewReading : uint32_t { kReadColour, kReadNormal, kReadDepth, kReadLightRows, kReadRed, kReadGreen, kReadInactive, kReadDepthMap, kReadGroup };

// shaders/render_deferred_view.hlsl's constants.
struct ViewConstants {
  float inv_view_projection[4][4];
  float view_viewport[4];
  float camera[4];
  uint32_t mode[4];  // x the reading, y the light rows' kinds, zw the source's size
};

// Debug's background, between the tiles.
constexpr std::array<float, 4> kMosaicBackground = {0.02f, 0.02f, 0.025f, 1.0f};
// The gap round each tile, in pixels.
constexpr float kTileGap = 1.0f;

// The views of the forward draw groups, by their bit's index (render_frame.h kDrawGroup*).
constexpr std::array<PassView, kDrawGroupCount> kGroupViews = {PassView::kFur, PassView::kGrass, PassView::kWater, PassView::kTransparents, PassView::kParticles};

uint32_t GroupIndex(uint32_t group) {
  uint32_t index = 0;
  while (index < kDrawGroupCount && (group >> index) != 1u) {
    ++index;
  }
  return index;
}

bool InMosaic(PassView pass) {
  return std::find(kMosaicTiles.begin(), kMosaicTiles.end(), pass) != kMosaicTiles.end();
}

rhi::Viewport RectIn(const ScreenRect& share, uint32_t width, uint32_t height, float gap) {
  const float left = std::round(share.left * float(width)) + gap;
  const float top = std::round(share.top * float(height)) + gap;
  const float right = std::round(share.right * float(width)) - gap;
  const float bottom = std::round(share.bottom * float(height)) - gap;
  return {left, top, std::max(right - left, 1.0f), std::max(bottom - top, 1.0f)};
}

}  // namespace

void DebugView::BeginFrame() {
  view_ = WantedPassView();
  drawn_deferred_ = false;
  active_ = 0;
  point_lights_ = nullptr;
}

bool DebugView::Needs(PassView pass) const {
  return view_ == PassView::kDebug ? InMosaic(pass) : view_ == pass;
}

bool DebugView::Ready(frame::FrameContext& context) {
  if (device_ != context.device) {
    // A new device (the driver swapped): what was made on the old one dropped, the frame's state kept.
    const PassView view = view_;
    const bool drawn_deferred = drawn_deferred_;
    const uint32_t active = active_;
    *this = {};
    view_ = view;
    drawn_deferred_ = drawn_deferred;
    active_ = active;
    device_ = context.device;
    vs_ = device_->GetShader(rhi::Stage::kVertex, "DeferredViewVS");
    ps_ = device_->GetShader(rhi::Stage::kFragment, "DeferredViewPS");
    if (!vs_ || !ps_) {
      LogError("deferred: the Deferred Pass views' shaders could not be created");
    }
  }
  if (!vs_ || !ps_) {
    return false;
  }
  const rhi::Format format = frame::FrameTargets::Spec(Target::kPost).format;
  if (!pipeline_ || pipeline_format_ != format) {
    rhi::GraphicsPipelineDesc desc;
    desc.vertex = vs_;
    desc.fragment = ps_;
    desc.colour_count = 1;
    desc.colour_formats[0] = format;
    desc.raster.cull = rhi::CullMode::kNone;
    pipeline_ = device_->GetPipeline(desc);
    pipeline_format_ = format;
    if (!pipeline_) {
      LogError("deferred: the Deferred Pass views' pipeline could not be created");
    }
  }
  return pipeline_ != nullptr;
}

void DebugView::AfterLighting(frame::FrameContext& light, const View& view, const LightTable& lights, const rhi::Buffer* point_lights, const RayLightInputs& rays, Target main) {
  if (!active() || !Ready(light)) {
    return;
  }
  drawn_deferred_ = true;
  for (const PassView pass : {PassView::kBaseColour, PassView::kNormal, PassView::kDepth, PassView::kSpecular, PassView::kRim, PassView::kEmissive, PassView::kLightRows, PassView::kLighting, PassView::kSunShadow, PassView::kScreenMask}) {
    Activate(pass);
  }
  if (quality::SoftOcclusion() > 0.0f || (rays.history != nullptr && rays.occlusion > 0.0f)) {
    Activate(PassView::kOcclusion);
  }
  if (quality::Shadows() != quality::ShadowResolution::kOff) {
    Activate(PassView::kShadowMap);
  }
  // A light that lights only the night's glow is not in the lighting pass's pools.
  const bool pools = std::any_of(lights.points().begin(), lights.points().end(), [](const PointLight& light) { return !light.night_only; });
  if (pools) {
    Activate(PassView::kLightPools);
  }
  if (rays.bounce != nullptr) {
    Activate(PassView::kRayBounce);
  }

  // The camera the Depth view measures from, and the rows' kinds the Light Rows view colours by.
  if (!InverseViewProjection(view, inv_view_projection_)) {
    std::fill(&inv_view_projection_[0][0], &inv_view_projection_[0][0] + 16, 0.0f);
  }
  const rhi::Viewport viewport = light.ViewViewport();
  view_viewport_[0] = viewport.x;
  view_viewport_[1] = viewport.y;
  view_viewport_[2] = viewport.width;
  view_viewport_[3] = viewport.height;
  camera_[0] = view.position.x;
  camera_[1] = view.position.y;
  camera_[2] = view.position.z;
  camera_[3] = view.depth_range[0] > view.depth_range[1] ? 1.0f : 0.0f;
  row_kinds_ = 0;
  for (uint32_t i = 0; i < lights.count(); ++i) {
    row_kinds_ |= (lights.row(i).shadow[2] & 3u) << (i * 2);
  }

  // The lighting's parts, each by the lighting pass again into its own target (black where no fill wrote).
  struct Part {
    LightingOutput output;
    frame::FrameTarget* target;
    bool wanted;
  };
  const Part parts[] = {
      {LightingOutput::kLight, &light_, Needs(PassView::kLighting)},
      {LightingOutput::kTerms, &terms_, Needs(PassView::kSunShadow) || Needs(PassView::kOcclusion)},
      {LightingOutput::kPools, &pools_, Needs(PassView::kLightPools) && pools},
      {LightingOutput::kBounce, &bounce_, Needs(PassView::kRayBounce) && rays.bounce != nullptr},
  };
  const rhi::Format format = frame::FrameTargets::Spec(main).format;
  for (const Part& part : parts) {
    if (!part.wanted) {
      continue;
    }
    frame::FrameTarget* target = frame::EnsureFrameTarget(light, *part.target, light.width, light.height, format);
    if (target == nullptr) {
      continue;
    }
    frame::FrameContext context = light;
    context.colours = {Target::kCount, Target::kCount};
    context.colour_count = 1;
    context.pass_targets = target->Pass();
    light.commands->BeginRenderPass(target->ClearPass({0.0f, 0.0f, 0.0f, 1.0f}));
    context.pass_serial = light.commands->render_pass_serial();
    RecordLighting(context, view, lights, point_lights, rays, part.output);
    light.commands->EndRenderPass();
  }
  if (Needs(PassView::kLitScene)) {
    Capture(light, lit_scene_, main);
    Activate(PassView::kLitScene);
  }
}

void DebugView::AfterOpaque(frame::FrameContext& context, Target main) {
  if (!drawn_deferred_) {
    return;
  }
  point_lights_ = context.point_lights;
  if (Needs(PassView::kOpaque)) {
    Capture(context, opaque_, main);
    Activate(PassView::kOpaque);
  }
}

uint32_t DebugView::GroupsNeeded() const {
  uint32_t groups = 0;
  for (uint32_t i = 0; i < kDrawGroupCount; ++i) {
    groups |= Needs(kGroupViews[i]) ? 1u << i : 0u;
  }
  return groups;
}

uint32_t DebugView::DrawGroupsWanted() const {
  return drawn_deferred_ ? GroupsNeeded() : 0;
}

frame::FrameTarget* DebugView::DrawGroupTarget(frame::FrameContext& context, uint32_t group, bool over_white, Target main) {
  const uint32_t index = GroupIndex(group);
  if (index >= kDrawGroupCount || !Ready(context)) {
    return nullptr;
  }
  // Half floats: drawn over white, a glow that adds its light goes past 1, so what shows through is still told apart.
  frame::FrameTarget& target = over_white ? groups_white_[index] : groups_[index];
  return frame::EnsureFrameTarget(context, target, context.targets->Width(main), context.targets->Height(main), rhi::Format::kRGBA16Float);
}

void DebugView::DrewGroup(uint32_t group) {
  const uint32_t index = GroupIndex(group);
  if (index < kDrawGroupCount) {
    Activate(kGroupViews[index]);
  }
}

void DebugView::Capture(frame::FrameContext& context, frame::FrameTarget& target, Target main) {
  rhi::Texture* source = context.targets->Texture(main);
  if (source == nullptr || frame::EnsureFrameTarget(context, target, context.targets->Width(main), context.targets->Height(main), frame::FrameTargets::Spec(main).format) == nullptr) {
    return;
  }
  context.commands->CopyTexture({target.texture.get()}, {source});
}

DebugView::Source DebugView::SourceOf(frame::FrameContext& context, PassView pass) {
  const auto target = [&](Target which, uint32_t reading, const Sampling& sampling = kPointClamp) {
    const TextureBinding bound = context.textures->Bind(context.commands, TargetRef(which, sampling));
    return bound.found && bound.kind == TextureKind::k2D ? Source{bound.texture, bound.sampler, bound.width, bound.height, reading} : Source{};
  };
  const auto own = [&](const frame::FrameTarget& kept, uint32_t reading) {
    return kept.texture ? Source{kept.texture.get(), context.bindings->Sampler(kLinearClamp), kept.width, kept.height, reading} : Source{};
  };
  Source source;
  switch (pass) {
    case PassView::kBaseColour: source = target(Target::kGBufferBase, kReadColour, kLinearClamp); break;
    case PassView::kNormal: source = target(Target::kGBufferNormal, kReadNormal); break;
    case PassView::kDepth: source = target(Target::kMainDepth, kReadDepth); break;
    case PassView::kSpecular: source = target(Target::kGBufferSpecular, kReadColour, kLinearClamp); break;
    case PassView::kRim: source = target(Target::kGBufferRim, kReadColour, kLinearClamp); break;
    case PassView::kEmissive: source = target(Target::kGBufferEmissive, kReadColour, kLinearClamp); break;
    case PassView::kLightRows: source = target(Target::kGBufferNormal, kReadLightRows); break;
    case PassView::kLighting: source = own(light_, kReadColour); break;
    case PassView::kSunShadow: source = own(terms_, kReadRed); break;
    case PassView::kOcclusion: source = own(terms_, kReadGreen); break;
    case PassView::kLightPools: source = own(pools_, kReadColour); break;
    case PassView::kRayBounce: source = own(bounce_, kReadColour); break;
    case PassView::kScreenMask: source = target(Target::kScreenMask, kReadColour, kLinearClamp); break;
    case PassView::kShadowMap: source = target(Target::kSunShadow0, kReadDepthMap); break;
    case PassView::kLitScene: source = own(lit_scene_, kReadColour); break;
    case PassView::kOpaque: source = own(opaque_, kReadColour); break;
    case PassView::kFur:
    case PassView::kGrass:
    case PassView::kWater:
    case PassView::kTransparents:
    case PassView::kParticles: {
      const uint32_t index = uint32_t(std::find(kGroupViews.begin(), kGroupViews.end(), pass) - kGroupViews.begin());
      source = own(groups_[index], kReadGroup);
      source.over_white = groups_white_[index].texture.get();
      if (source.over_white == nullptr) {
        source.texture = nullptr;
      }
      break;
    }
    case PassView::kNightGlow:
      if (const rhi::Texture* glow = post::FrameNightGlow(context)) {
        Activate(PassView::kNightGlow);
        source = {glow, context.bindings->Sampler(kLinearClamp), glow->desc.width, glow->desc.height, kReadColour};
      }
      break;
    default: break;
  }
  if (source.texture == nullptr || ((active_ >> uint32_t(pass)) & 1u) == 0) {
    source = {context.bindings->null_texture(TextureKind::k2D), context.bindings->Sampler(kPointClamp), 1, 1, kReadInactive};
  }
  return source;
}

void DebugView::DrawSource(frame::FrameContext& context, const Source& source, const rhi::Viewport& rect) {
  ViewConstants constants{};
  std::copy_n(&inv_view_projection_[0][0], 16, &constants.inv_view_projection[0][0]);
  std::copy_n(view_viewport_, 4, constants.view_viewport);
  std::copy_n(camera_, 4, constants.camera);
  constants.mode[0] = source.reading;
  constants.mode[1] = row_kinds_;
  constants.mode[2] = std::max(source.width, 1u);
  constants.mode[3] = std::max(source.height, 1u);
  const rhi::TextureBinding bindings[2] = {{source.texture, source.sampler}, {source.over_white != nullptr ? source.over_white : source.texture, source.sampler}};
  rhi::CommandList* commands = context.commands;
  commands->SetPipeline(pipeline_);
  commands->SetViewport(rect);
  commands->SetScissor({int32_t(rect.x), int32_t(rect.y), int32_t(rect.width), int32_t(rect.height)});
  commands->SetTextures(rhi::Stage::kFragment, 0, std::span(bindings));
  commands->PushUniforms(rhi::Stage::kFragment, 0, constants);
  commands->Draw(3);
}

void DebugView::DrawView(frame::FrameContext& context, PassView pass, const rhi::Viewport& rect) {
  DrawSource(context, SourceOf(context, pass), rect);
}

void DebugView::DrawPass(frame::FrameContext& context) {
  if (!drawn_deferred_ || view_ == PassView::kDebug || !active() || !Ready(context)) {
    return;
  }
  rhi::Texture* post = context.targets->Texture(Target::kPost);
  if (post == nullptr) {
    return;
  }
  const uint32_t width = context.targets->Width(Target::kPost);
  const uint32_t height = context.targets->Height(Target::kPost);
  // The sources bound (which may upload) before the render pass begins.
  const Source source = SourceOf(context, view_);
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = post;
  context.commands->BeginRenderPass(pass);
  DrawSource(context, source, {0.0f, 0.0f, float(width), float(height)});
  context.commands->EndRenderPass();
}

void DebugView::DrawMosaic(frame::FrameContext& context) {
  if (!drawn_deferred_ || view_ != PassView::kDebug || !Ready(context)) {
    return;
  }
  rhi::Texture* front = context.targets->Texture(Target::kFront);
  if (front == nullptr) {
    return;
  }
  const uint32_t width = context.targets->Width(Target::kFront);
  const uint32_t height = context.targets->Height(Target::kFront);
  // The picture with its UI, the post surface (the front image is a copy of it), and every tile's source, bound before
  // the render pass begins.
  const TextureBinding post = context.textures->Bind(context.commands, TargetRef(Target::kPost, kLinearClamp));
  const Source picture = post.found ? Source{post.texture, post.sampler, post.width, post.height, kReadColour} : Source{};
  std::array<Source, kMosaicTiles.size()> tiles;
  for (uint32_t i = 0; i < tiles.size(); ++i) {
    tiles[i] = SourceOf(context, kMosaicTiles[i]);
  }
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = front;
  pass.colours[0].load = rhi::LoadOp::kClear;
  pass.colours[0].clear = kMosaicBackground;
  context.commands->BeginRenderPass(pass);
  if (picture.texture != nullptr) {
    DrawSource(context, picture, RectIn(MosaicFinalRect(), width, height, kTileGap));
  }
  for (uint32_t i = 0; i < tiles.size(); ++i) {
    DrawSource(context, tiles[i], RectIn(MosaicTileRect(i), width, height, kTileGap));
  }
  context.commands->EndRenderPass();
}

void DebugView::EndFrame() {
  SetShownPassView({drawn_deferred_ ? view_ : PassView::kFinal, active_});
}

}  // namespace detip::native::render::deferred
