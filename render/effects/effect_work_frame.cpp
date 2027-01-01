// The particles' draws recorded on the frame (effect_work.h): one pipeline per program, topology, draw state and target
// formats; the record's vertices put once into the frame's transient memory, each draw a run of them; the constants
// pushed before each draw.

#include <array>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <vector>

#include "render/effects/effect_work.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_quads.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/render_log.h"

namespace detip::native::render::effects {

namespace {

struct ProgramDesc {
  const char* vs;
  const char* ps;
  bool sprite;  // reads the sprite vertices, else the colour vertices
};

// In EffectProgram's order.
constexpr ProgramDesc kPrograms[] = {
    {"SpriteBillboardVS", "SpritePS", true},
    {"SpriteOrientedVS", "SpritePS", true},
    {"SpriteBillboardMaskVS", "SpriteMaskPS", true},
    {"SpriteOrientedMaskVS", "SpriteMaskPS", true},
    {"SpriteBillboardLitVS", "SpriteLitPS", true},
    {"SpriteOrientedLitVS", "SpriteLitPS", true},
    {"EffectColourVS", "EffectColourPS", false},
};
static_assert(std::size(kPrograms) == size_t(EffectProgram::kCount));

// The vertex layouts (shaders/render_effects.hlsl): a sprite (SpriteVertex) and a triangle particle (ColourVertex).
void SetVertices(rhi::GraphicsPipelineDesc& desc, bool sprite) {
  using F = rhi::VertexFormat;
  if (sprite) {
    desc.SetVertices(sizeof(SpriteVertex), {
        {0, F::kFloat2, offsetof(SpriteVertex, corner)},
        {0, F::kFloat2, offsetof(SpriteVertex, uv)},
        {0, F::kFloat4, offsetof(SpriteVertex, centre)},
        {0, F::kUByte4Norm, offsetof(SpriteVertex, colour)},
        {0, F::kFloat, offsetof(SpriteVertex, angle)},
        {0, F::kFloat3, offsetof(SpriteVertex, rows[0])},
        {0, F::kFloat3, offsetof(SpriteVertex, rows[1])},
        {0, F::kFloat3, offsetof(SpriteVertex, rows[2])},
    });
  } else {
    desc.SetVertices(sizeof(ColourVertex), {{0, F::kFloat3, offsetof(ColourVertex, position)}, {0, F::kUByte4Norm, offsetof(ColourVertex, colour)}});
  }
}

// The particles' shaders, pipelines and quad indices on the frame's device, kept in the frame's cache.
class FrameEffectResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    bool ready = true;
    for (size_t p = 0; p < std::size(kPrograms); ++p) {
      vs_[p] = device_->GetShader(rhi::Stage::kVertex, kPrograms[p].vs);
      ps_[p] = device_->GetShader(rhi::Stage::kFragment, kPrograms[p].ps);
      ready = ready && vs_[p] && ps_[p];
    }
    if (!ready) {
      LogError("effects: the particles' shaders could not be made");
      failed_ = true;
    }
    return !failed_;
  }

  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const EffectDraw& draw) {
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    const size_t p = size_t(draw.program);
    SetVertices(desc, kPrograms[p].sprite);
    desc.vertex = vs_[p];
    desc.fragment = ps_[p];
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      desc.blend[i] = frame::BlendTargetOf(draw.blend);
    }
    const bool depth = desc.depth_format != rhi::Format::kUnknown;
    desc.depth_stencil = frame::DepthStencilOf(depth ? draw.depth : kNoDepth, StencilState{});
    desc.raster = frame::RasterOf(draw.depth, rhi::RasterState{});
    // A pipeline still being made by a worker leaves the draw out of this frame (rhi.h, RequestPipeline).
    bool pending = false;
    const rhi::GraphicsPipeline* pipeline = device_->RequestPipeline(desc, &pending);
    if (!pipeline && !pending) {
      LogError("effects: a pipeline (program {}) could not be made", int(draw.program));
    }
    return pipeline;
  }

  frame::FrameQuads quads;

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  std::array<const rhi::Shader*, size_t(EffectProgram::kCount)> vs_{}, ps_{};
};

// The record's vertices of one kind in the frame's transient memory; an empty span for none.
template <typename Vertex>
rhi::TransientSpan Upload(const frame::FrameContext& context, const std::vector<Vertex>& vertices) {
  if (vertices.empty()) {
    return {};
  }
  const uint64_t bytes = vertices.size() * sizeof(Vertex);
  const rhi::TransientSpan span = context.commands->Allocate(bytes, 16);
  if (span) {
    std::memcpy(span.host, vertices.data(), bytes);
  }
  return span;
}

}  // namespace

bool EffectWork::Record(frame::FrameContext& context) const {
  FrameEffectResources& r = context.cache->Get<FrameEffectResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (draws.empty() || !context.has_targets() || !context.view) {
    return true;
  }
  rhi::CommandList* commands = context.commands;
  const rhi::TransientSpan sprites = Upload(context, sprite_vertices);
  const rhi::TransientSpan colours = Upload(context, colour_vertices);
  const bool reversed = context.view->depth_range[0] > context.view->depth_range[1];
  context.Resume();
  commands->SetViewport(context.ViewViewport());
  commands->SetScissor(context.FullScissor());
  for (const EffectDraw& draw : draws) {
    const bool sprite = kPrograms[size_t(draw.program)].sprite;
    const rhi::TransientSpan& vertices = sprite ? sprites : colours;
    const rhi::GraphicsPipeline* pipeline = vertices && draw.vertex_count ? r.Pipeline(context, draw) : nullptr;
    if (!pipeline) {
      continue;
    }
    const bool quads = draw.topology == EffectTopology::kQuadList;
    const rhi::Buffer* indices = quads ? r.quads.Indices(context, (draw.first_vertex + draw.vertex_count) / 4) : nullptr;
    if (quads && !indices) {
      continue;
    }
    EffectConstants c = draw.constants;
    if (reversed) {
      c.flags[0] |= kFlagReversedDepth;
    }
    std::array<rhi::TextureBinding, 2> slots;
    for (size_t t = 0; t < draw.textures.size(); ++t) {
      const TextureBinding binding = draw.textures[t].texture ? context.textures->Bind(commands, draw.textures[t]) : TextureBinding{};
      slots[t] = context.bindings->Slot(binding);
      c.texture_borders[t][0] = binding.found ? frame::BorderMode(draw.textures[t].sampling) : 0;
    }
    commands->SetPipeline(pipeline);
    commands->SetTextures(rhi::Stage::kFragment, 0, slots);
    commands->PushUniformsBoth(0, c);
    const rhi::BufferBinding vertex_buffer = {vertices.buffer, vertices.offset};
    commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
    if (quads) {
      // The quad list's indices of the run's quads, which name the run's own vertices.
      commands->SetIndexBuffer({indices, 0}, rhi::IndexFormat::k32);
      commands->DrawIndexed(draw.vertex_count / 4 * 6, draw.first_vertex / 4 * 6);
    } else {
      commands->Draw(draw.vertex_count, draw.first_vertex);
    }
  }
  return true;
}

}  // namespace detip::native::render::effects
