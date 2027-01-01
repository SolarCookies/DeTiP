// The game's device draws recorded on the frame (device_work.h): one pipeline per program, topology, draw state and
// target formats; the record's vertices put once into the frame's transient memory, each draw a run of them, in its
// viewport, with its constants pushed before it.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <span>

#include "render/device/device_work.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_quads.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/render_log.h"

namespace detip::native::render::device {

namespace {

struct ProgramDesc {
  const char* vs;
  const char* ps;
  uint32_t textures;  // the samplers its pixel shader reads, from s0
};

// In DeviceProgram's order.
constexpr ProgramDesc kPrograms[] = {
    {"DeviceScreenQuadVS", "DeviceCopyPS", 1},
    {"DeviceSprite2dVS", "DeviceTexC0PS", 1},
    {"DeviceAvatarShatterVS", "DeviceCopyPS", 1},
    {"DeviceFlatDistortWorldVS", "DeviceFlatDistortWorldPS", kDeviceTextures},
    {"DeviceFlatDistortScreenVS", "DeviceFlatDistortScreenPS", kDeviceTextures},
    {"DeviceLightPillarVS", "DeviceLightPillarPS", 1},
    {"DeviceLightShaftVS", "DeviceLightShaftPS", 1},
};
static_assert(std::size(kPrograms) == size_t(DeviceProgram::kCount));

// The targets after the first are not written.
constexpr BlendState kNoColourWrites = [] {
  BlendState blend;
  blend.write_mask = 0;
  return blend;
}();

rhi::Primitive PrimitiveOf(DeviceTopology topology) {
  return topology == DeviceTopology::kTriangleStrip ? rhi::Primitive::kTriangleStrip : rhi::Primitive::kTriangleList;
}

// The device draws' shaders, pipelines and quad indices on the frame's device, kept in the frame's cache.
class FrameDeviceResources {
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
      LogError("device: the device draws' shaders could not be made");
      failed_ = true;
    }
    return !failed_;
  }

  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const DeviceDraw& draw) {
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    using F = rhi::VertexFormat;
    desc.SetVertices(sizeof(DeviceVertex), {{0, F::kFloat3, offsetof(DeviceVertex, position)}, {0, F::kUByte4Norm, offsetof(DeviceVertex, colour)}, {0, F::kFloat2, offsetof(DeviceVertex, uv)}, {0, F::kUByte4Norm, offsetof(DeviceVertex, colour1)}});
    const size_t p = size_t(draw.program);
    desc.vertex = vs_[p];
    desc.fragment = ps_[p];
    desc.primitive = PrimitiveOf(draw.topology);
    // The first target takes the draw's blend; the others are not written, as the game's shaders write oC0 only.
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      desc.blend[i] = frame::BlendTargetOf(i == 0 ? draw.blend : kNoColourWrites);
    }
    const bool depth = desc.depth_format != rhi::Format::kUnknown;
    desc.depth_stencil = frame::DepthStencilOf(depth ? draw.depth : kNoDepth, StencilState{});
    desc.raster = frame::RasterOf(draw.depth, rhi::RasterState{});
    // A pipeline still being made by a worker leaves the draw out of this frame (rhi.h, RequestPipeline).
    bool pending = false;
    const rhi::GraphicsPipeline* pipeline = device_->RequestPipeline(desc, &pending);
    if (!pipeline && !pending) {
      LogError("device: a pipeline (program {}) could not be made", int(draw.program));
    }
    return pipeline;
  }

  frame::FrameQuads quads;

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  std::array<const rhi::Shader*, size_t(DeviceProgram::kCount)> vs_{}, ps_{};
};

// The draw's viewport on the targets: the device's, the whole targets where it names none.
rhi::Viewport ViewportOf(const frame::FrameContext& context, const Viewport& viewport) {
  rhi::Viewport out = context.FullViewport();
  if (viewport.width > 0.0f && viewport.height > 0.0f) {
    out.x = viewport.x;
    out.y = viewport.y;
    out.width = viewport.width;
    out.height = viewport.height;
  }
  return out;
}

}  // namespace

bool DeviceWork::ReadsSceneCopy() const {
  const auto reads = [](const TextureRef& texture) { return texture.texture == TargetTexture(Target::kSceneColourCopy); };
  return std::ranges::any_of(draws, [&](const DeviceDraw& draw) { return std::ranges::any_of(draw.textures, reads); });
}

bool DeviceWork::Record(frame::FrameContext& context) const {
  FrameDeviceResources& r = context.cache->Get<FrameDeviceResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (draws.empty() || vertices.empty() || !context.has_targets()) {
    return true;
  }
  rhi::CommandList* commands = context.commands;
  const uint64_t bytes = vertices.size() * sizeof(DeviceVertex);
  const rhi::TransientSpan span = commands->Allocate(bytes, 16);
  if (!span) {
    return false;
  }
  std::memcpy(span.host, vertices.data(), bytes);
  context.Resume();
  commands->SetScissor(context.FullScissor());
  for (const DeviceDraw& draw : draws) {
    const rhi::GraphicsPipeline* pipeline = draw.vertex_count != 0 ? r.Pipeline(context, draw) : nullptr;
    if (!pipeline) {
      continue;
    }
    const bool quads = draw.topology == DeviceTopology::kQuadList;
    const rhi::Buffer* indices = quads ? r.quads.Indices(context, (draw.first_vertex + draw.vertex_count) / 4) : nullptr;
    if (quads && !indices) {
      continue;
    }
    DeviceConstants c = draw.constants;
    std::array<rhi::TextureBinding, kDeviceTextures> slots{};
    const uint32_t textures = kPrograms[size_t(draw.program)].textures;
    for (uint32_t t = 0; t < textures; ++t) {
      const TextureRef& ref = draw.textures[t];
      const TextureBinding binding = ref.texture ? context.textures->Bind(commands, ref) : TextureBinding{};
      slots[t] = context.bindings->Slot(binding);
      if (t == 0) {
        c.texture_border[0] = binding.found ? frame::BorderMode(ref.sampling) : 0;
      }
    }
    commands->SetPipeline(pipeline);
    commands->SetViewport(ViewportOf(context, draw.viewport));
    commands->SetTextures(rhi::Stage::kFragment, 0, std::span(slots.data(), textures));
    commands->PushUniformsBoth(0, c);
    const rhi::BufferBinding vertex_buffer = {span.buffer, span.offset};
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

}  // namespace detip::native::render::device
