// The weather's draws recorded on the frame (weather_work.h): one pipeline per program, topology, draw state and target
// formats, the meshes by BufferId, the constants pushed before each draw.

#include <array>
#include <iterator>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_quads.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/render_log.h"
#include "render/weather/weather_work.h"

namespace detip::native::render::weather {

namespace {

// The vertex layouts (shaders/render_weather.hlsl): FLOAT3 position, FLOAT2 uv (g_declPos3Uv), and FLOAT3 position,
// D3DCOLOR (g_declPos3Colour, whose B, G, R, A bytes the stars' shader reads in order and turns around).
enum class Layout : uint8_t { kUv, kColour };

struct ProgramDesc {
  const char* vs;
  const char* ps;
  Layout layout;
};

// In WeatherProgram's order.
constexpr ProgramDesc kPrograms[] = {
    {"WeatherSkyVS", "WeatherSkyPS", Layout::kUv},
    {"WeatherStarsVS", "WeatherStarsPS", Layout::kColour},
    {"WeatherUvVS", "WeatherTexColourPS", Layout::kUv},
    {"WeatherCloudVS", "WeatherCloudHaloPS", Layout::kUv},
    {"WeatherCloudVS", "WeatherCloudHaloDimPS", Layout::kUv},
    {"WeatherCloudVS", "WeatherCloudLitPS", Layout::kUv},
    {"WeatherCloudVS", "WeatherCloudLitHaloPS", Layout::kUv},
    {"WeatherRainVS", "WeatherTexPS", Layout::kUv},
    {"WeatherSnowVS", "WeatherSnowPS", Layout::kUv},
};
static_assert(std::size(kPrograms) == size_t(WeatherProgram::kCount));

rhi::Primitive PrimitiveOf(WeatherTopology topology) {
  switch (topology) {
    case WeatherTopology::kPointList: return rhi::Primitive::kPointList;
    case WeatherTopology::kTriangleStrip: return rhi::Primitive::kTriangleStrip;
    default: return rhi::Primitive::kTriangleList;
  }
}

// The weather's shaders, pipelines and quad indices on the frame's device, kept in the frame's cache.
class FrameWeatherResources {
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
      LogError("weather: the weather's shaders could not be made");
      failed_ = true;
    }
    return !failed_;
  }

  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const WeatherDraw& draw) {
    const size_t p = size_t(draw.program);
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    using F = rhi::VertexFormat;
    if (kPrograms[p].layout == Layout::kUv) {
      desc.SetVertices(20, {{0, F::kFloat3, 0}, {0, F::kFloat2, 12}});
    } else {
      desc.SetVertices(16, {{0, F::kFloat3, 0}, {0, F::kUByte4Norm, 12}});
    }
    desc.vertex = vs_[p];
    desc.fragment = ps_[p];
    desc.primitive = PrimitiveOf(draw.topology);
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      desc.blend[i] = frame::BlendTargetOf(draw.blend);
    }
    const bool depth = desc.depth_format != rhi::Format::kUnknown;
    desc.depth_stencil = frame::DepthStencilOf(depth ? draw.depth : kNoDepth, depth ? draw.stencil : StencilState{});
    desc.raster = frame::RasterOf(draw.depth, rhi::RasterState{});
    const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
    if (!pipeline) {
      LogError("weather: a pipeline (program {}) could not be made", int(draw.program));
    }
    return pipeline;
  }

  frame::FrameQuads quads;

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  std::array<const rhi::Shader*, size_t(WeatherProgram::kCount)> vs_{}, ps_{};
};

}  // namespace

bool WeatherWork::Record(frame::FrameContext& context) const {
  FrameWeatherResources& r = context.cache->Get<FrameWeatherResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (draws.empty() || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  rhi::CommandList* commands = context.commands;
  const bool reversed = context.view->depth_range[0] > context.view->depth_range[1];
  context.Resume();
  commands->SetViewport(context.ViewViewport());
  commands->SetScissor(context.FullScissor());
  for (const WeatherDraw& draw : draws) {
    rhi::Buffer* vertices = context.buffers->Get(draw.vertices);
    const rhi::GraphicsPipeline* pipeline = vertices && draw.vertex_count ? r.Pipeline(context, draw) : nullptr;
    if (!pipeline) {
      continue;
    }
    const bool quads = draw.topology == WeatherTopology::kQuadList;
    const rhi::Buffer* indices = quads ? r.quads.Indices(context, draw.vertex_count / 4) : nullptr;
    if (quads && !indices) {
      continue;
    }
    WeatherConstants c = draw.constants;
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
    commands->SetStencilReference(draw.stencil.ref);
    commands->PushUniformsBoth(0, c);
    const rhi::BufferBinding vertex_buffer = {vertices, 0};
    commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
    if (quads) {
      commands->SetIndexBuffer({indices, 0}, rhi::IndexFormat::k32);
      commands->DrawIndexed(draw.vertex_count / 4 * 6);
    } else {
      commands->Draw(draw.vertex_count);
    }
  }
  return true;
}

}  // namespace detip::native::render::weather
