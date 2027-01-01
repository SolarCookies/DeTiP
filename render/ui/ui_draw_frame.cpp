// The UI pass recorded on the frame (ui_draw.h), ported from the old game's native renderer (ui_draw_frame.cpp).

#include <array>
#include <cstddef>
#include <cstring>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/render_log.h"
#include "render/ui/ui_draw.h"
#include "render/ui/ui_placement.h"

namespace detip::native::render::ui {

namespace {

// The targets after the first are not written.
constexpr BlendState kNoColourWrites = [] {
  BlendState blend;
  blend.write_mask = 0;
  return blend;
}();

// The whole canvas in opaque black through the solid colour pair, the canvas's own mapping (WorldViewProj the identity,
// InvViewport the canvas's). Recorded neither scaled nor anchored, it covers the whole target: what a draw that covers
// the screen (UiDraw::covers_screen) is drawn over.
UiDraw BlackScreen() {
  UiDraw draw;
  draw.program = UiProgram::kSolid;
  draw.blend = kOpaqueBlend;
  UiConstants& c = draw.constants;
  c.vs[0][0] = c.vs[1][1] = c.vs[3][3] = 1.0f;
  c.vs[4][0] = 2.0f / kCanvasWidth;
  c.vs[4][3] = -1.0f;
  c.vs[5][1] = -2.0f / kCanvasHeight;
  c.vs[5][3] = 1.0f;
  c.vs[7][3] = 1.0f;
  for (auto& plane : c.clip_planes) {
    plane[3] = 1.0f;
  }
  c.ps[0][3] = 1.0f;  // SolidColor, black
  c.ps[1][0] = c.ps[1][1] = c.ps[1][2] = c.ps[1][3] = 1.0f;  // ColorFactor
  // Half a canvas pixel past every edge, as UiPosVS moves its positions back by half a pixel.
  const float x0 = -0.5f, y0 = -0.5f, x1 = kCanvasWidth + 0.5f, y1 = kCanvasHeight + 0.5f;
  auto corner = [](float x, float y) {
    UiVertex vertex{};
    vertex.position[0] = x;
    vertex.position[1] = y;
    return vertex;
  };
  draw.vertices = {corner(x0, y0), corner(x1, y0), corner(x1, y1), corner(x0, y0), corner(x1, y1), corner(x0, y1)};
  return draw;
}

// The UI's shaders and pipelines on the frame's device, kept in the frame's cache. Render thread only.
class FrameUiResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    constexpr rhi::Stage kVertex = rhi::Stage::kVertex;
    constexpr rhi::Stage kFragment = rhi::Stage::kFragment;
    pos_vs_ = device_->GetShader(kVertex, "UiPosVS");
    pos_uv_vs_ = device_->GetShader(kVertex, "UiPosUvVS");
    glyph_vs_ = device_->GetShader(kVertex, "UiGlyphVS");
    icon_vs_ = device_->GetShader(kVertex, "UiIconVS");
    picture_vs_ = device_->GetShader(kVertex, "UiPictureVS");
    pixel_[size_t(UiProgram::kSolid)] = device_->GetShader(kFragment, "UiSolidPS");
    pixel_[size_t(UiProgram::kTexture)] = device_->GetShader(kFragment, "UiTexturePS");
    pixel_[size_t(UiProgram::kRadial)] = device_->GetShader(kFragment, "UiRadialPS");
    pixel_[size_t(UiProgram::kImage)] = pixel_[size_t(UiProgram::kTexture)];
    pixel_[size_t(UiProgram::kVideo601)] = device_->GetShader(kFragment, "UiVideo601PS");
    pixel_[size_t(UiProgram::kVideo709)] = device_->GetShader(kFragment, "UiVideo709PS");
    pixel_[size_t(UiProgram::kGlyph)] = device_->GetShader(kFragment, "UiGlyphPS");
    pixel_[size_t(UiProgram::kIcon)] = device_->GetShader(kFragment, "UiIconPS");
    pixel_[size_t(UiProgram::kPicture)] = pixel_[size_t(UiProgram::kIcon)];
    pixel_[size_t(UiProgram::kTwoTone)] = device_->GetShader(kFragment, "UiTwoTonePS");
    bool ready = pos_vs_ && pos_uv_vs_ && glyph_vs_ && icon_vs_ && picture_vs_;
    for (const rhi::Shader* ps : pixel_) {
      ready = ready && ps;
    }
    if (!ready) {
      LogError("ui: the UI's shaders could not be created");
      failed_ = true;
      return false;
    }
    return true;
  }

  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const UiDraw& draw) {
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    // UiVertex: position, the two texture coordinates, the colour.
    using F = rhi::VertexFormat;
    desc.SetVertices(sizeof(UiVertex), {{0, F::kFloat2, offsetof(UiVertex, position)}, {0, F::kFloat2, offsetof(UiVertex, uv)}, {0, F::kFloat2, offsetof(UiVertex, extra)}, {0, F::kFloat4, offsetof(UiVertex, colour)}});
    desc.vertex = VertexShader(draw.program);
    desc.fragment = pixel_[size_t(draw.program)];
    desc.primitive = draw.topology == UiTopology::kLines ? rhi::Primitive::kLineList : rhi::Primitive::kTriangleList;
    // The first target takes the draw's blend and mask; the others are not written (as the game's UI pass leaves them).
    // Z is off for the whole UI pass (docs/re/ui.md 4.3).
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      desc.blend[i] = frame::BlendTargetOf(i == 0 ? draw.blend : kNoColourWrites);
    }
    return device_->GetPipeline(desc);
  }

 private:
  const rhi::Shader* VertexShader(UiProgram program) const {
    switch (program) {
      case UiProgram::kSolid:
      case UiProgram::kTexture:
      case UiProgram::kRadial: return pos_vs_;
      case UiProgram::kGlyph: return glyph_vs_;
      case UiProgram::kIcon: return icon_vs_;
      case UiProgram::kPicture: return picture_vs_;
      default: return pos_uv_vs_;
    }
  }

  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  const rhi::Shader* pos_vs_ = nullptr;
  const rhi::Shader* pos_uv_vs_ = nullptr;
  const rhi::Shader* glyph_vs_ = nullptr;
  const rhi::Shader* icon_vs_ = nullptr;
  const rhi::Shader* picture_vs_ = nullptr;
  std::array<const rhi::Shader*, size_t(UiProgram::kCount)> pixel_{};
};

}  // namespace

bool UiWork::Record(frame::FrameContext& context) const {
  FrameUiResources& r = context.cache->Get<FrameUiResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (!context.colour_count || draws.empty() || !context.has_targets()) {
    return true;
  }
  rhi::CommandList* commands = context.commands;
  const rhi::Rect full_scissor = context.FullScissor();
  const std::array<int32_t, 4> full = {full_scissor.x, full_scissor.y, full_scissor.x + full_scissor.width, full_scissor.y + full_scissor.height};
  const UiPlacement placement(draws, PlacementAspect(context.display_aspect));
  const std::array<float, 2> target_size = {float(context.width), float(context.height)};
  const UiDraw black_screen = BlackScreen();
  context.Resume();
  commands->SetViewport(context.FullViewport());

  // One draw, scaled by `scale` and moved by `offset` (clip x, clip y) inside the scissor; false when the frame's
  // transient memory ran out.
  auto record = [&](const UiDraw& draw, const std::array<float, 2>& scale, const std::array<float, 2>& offset, const std::array<int32_t, 4>& scissor) -> bool {
    const rhi::GraphicsPipeline* pipeline = r.Pipeline(context, draw);
    if (!pipeline) {
      return true;
    }
    UiConstants constants = draw.constants;
    constants.target[0] = scale[0];
    constants.target[1] = offset[0];
    constants.target_y[0] = scale[1];
    constants.target_y[1] = offset[1];
    std::array<rhi::TextureBinding, 3> slots;
    for (uint32_t s = 0; s < 3; ++s) {
      const TextureBinding binding = draw.textures[s].texture ? context.textures->Bind(commands, draw.textures[s]) : TextureBinding{};
      slots[s] = context.bindings->Slot(binding);
      constants.texture_borders[s][0] = binding.found ? frame::BorderMode(draw.textures[s].sampling) : 0;
    }
    const uint64_t vertex_bytes = draw.vertices.size() * sizeof(UiVertex);
    const rhi::TransientSpan vertices = commands->Allocate(vertex_bytes, 16);
    if (!vertices) {
      return false;
    }
    std::memcpy(vertices.host, draw.vertices.data(), vertex_bytes);

    commands->SetPipeline(pipeline);
    commands->SetScissor({scissor[0], scissor[1], scissor[2] - scissor[0], scissor[3] - scissor[1]});
    commands->SetTextures(rhi::Stage::kFragment, 0, slots);
    commands->PushUniformsBoth(0, constants);
    const rhi::BufferBinding vertex_buffer = {vertices.buffer, vertices.offset};
    commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
    commands->Draw(uint32_t(draw.vertices.size()));
    return true;
  };

  const std::array<float, 2> scale = {placement.horizontal_scale(), placement.vertical_scale()};
  constexpr std::array<float, 2> kUnplaced = {1.0f, 1.0f};
  constexpr std::array<float, 2> kNoOffset = {0.0f, 0.0f};
  for (const UiDraw& draw : draws) {
    if (draw.vertices.empty()) {
      continue;
    }
    const std::array<float, 2> offset = placement.AnchorOffset(draw);
    std::array<int32_t, 4> scissor;
    if (!placement.Scissor(draw, offset, target_size, full, &scissor)) {
      continue;
    }
    if (draw.covers_screen && !record(black_screen, kUnplaced, kNoOffset, full)) {
      return true;
    }
    if (!record(draw, scale, offset, scissor)) {
      return true;
    }
  }
  return true;
}

}  // namespace detip::native::render::ui
