// The race's track draws recorded on the frame (race_work.h): one pipeline per kind, depth and target formats, the
// grid by BufferId, the water on a unit quad the renderer makes, each draw's textures bound to the slots of its
// original fetch slots and its constants pushed before it. In the deferred renderer the ground and the perimeter meshes
// fill the G-buffer with their light row (docs/native_deferred.md 11.21).

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <span>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/deferred/deferred_lighting.h"
#include "render/models/model_buffers.h"
#include "render/race/race_work.h"
#include "render/render_log.h"

namespace detip::native::render::race {

namespace {

struct KindDesc {
  const char* vs;
  const char* ps;
};

constexpr KindDesc kKinds[] = {
    {"RaceGroundVS", "RaceGroundPS"},
    {"RaceShellVS", "RaceShellPS"},
    {"RaceWaterVS", "RaceWaterPS"},
    {"RacePerimeterVS", "RacePerimeterPS"},
    {"RaceFinsVS", "RaceFinsPS"},
    {"RacePerimeterShellVS", "RacePerimeterShellBasePS"},
    {"RacePerimeterShellVS", "RacePerimeterShellPS"},
};
static_assert(std::size(kKinds) == size_t(RaceKind::kCount));

// The pixel shaders' slots (shaders/render_race.hlsl): the fetch slots the race's shaders read, each to a slot of its
// own; the others read nothing. The vertex shaders read the bank texture (tf16) in their slot 0.
constexpr uint32_t kPixelSlots = 11;
constexpr std::array<int8_t, kFetchSlots> kSlotOfFetch = {0, 1, 2, 3, -1, 4, 5, -1, -1, -1, -1, 6, 7, 8, 9, 10, -1};
constexpr uint32_t kVertexSlots = 1;

// The vertices a kind draws (race_work.h).
RaceInput InputOf(RaceKind kind) {
  switch (kind) {
    case RaceKind::kWater: return RaceInput::kQuad;
    case RaceKind::kPerimeter:
    case RaceKind::kPerimeterShellBase:
    case RaceKind::kPerimeterShell: return RaceInput::kPerimeterMesh;
    case RaceKind::kFins: return RaceInput::kLongGrassMesh;
    default: return RaceInput::kGrid;
  }
}

// The water's unit quad: its corners as (x, z) fractions of the quad's far corner, in the original's order.
constexpr float kUnitQuad[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
constexpr uint32_t kUnitQuadIndices[6] = {0, 1, 2, 0, 2, 3};

// The race's GPU objects on the frame's device, kept in the frame's cache. Render thread only.
class FrameRaceResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    bool ready = true;
    for (size_t kind = 0; kind < std::size(kKinds); ++kind) {
      vs_[kind] = device_->GetShader(rhi::Stage::kVertex, kKinds[kind].vs);
      ps_[kind] = device_->GetShader(rhi::Stage::kFragment, kKinds[kind].ps);
      ready = ready && vs_[kind] && ps_[kind];
    }
    if (!ready) {
      LogError("race: the track's shaders could not be made");
      failed_ = true;
    }
    // None: the ground (or the perimeter meshes) draw forward in the deferred renderer too.
    ground_gbuffer_ps_ = device_->GetShader(rhi::Stage::kFragment, "RaceGroundGBufferPS");
    perimeter_gbuffer_ps_ = device_->GetShader(rhi::Stage::kFragment, "RacePerimeterGBufferPS");
    return !failed_;
  }

  // A kind's G-buffer fill: the ground's and the perimeter meshes', the opaque surfaces the race lights itself; none for
  // the rest.
  const rhi::Shader* GBufferShader(RaceKind kind) const {
    switch (kind) {
      case RaceKind::kGround: return ground_gbuffer_ps_;
      case RaceKind::kPerimeter: return perimeter_gbuffer_ps_;
      default: return nullptr;
    }
  }

  // Whether a draw kind is filled into the deferred renderer's G-buffer.
  bool FillsGBuffer(RaceKind kind) const { return GBufferShader(kind) != nullptr; }

  // The pipeline of a draw's kind, blend and depth for the bound targets, or its G-buffer fill into the deferred
  // renderer's targets (every target written, unblended). Every kind draws both faces. Depth tests use GREATER_EQUAL on
  // the reversed depth of the main scene. `warm` hands a fill's pipeline to the pipeline workers instead (*pending while
  // one makes it).
  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const RaceDraw& draw, bool gbuffer = false, bool* warm = nullptr) {
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    using F = rhi::VertexFormat;
    switch (InputOf(draw.kind)) {
      case RaceInput::kQuad: desc.SetVertices(8, {{0, F::kFloat2, 0}}); break;
      // position, normal, binormal, tangent, texcoord 0, 1 and 2, colour (db::dbGardenPerimeterVertex_s)
      case RaceInput::kPerimeterMesh: desc.SetVertices(80, {{0, F::kFloat3, 0}, {0, F::kFloat3, 12}, {0, F::kFloat3, 24}, {0, F::kFloat3, 36}, {0, F::kFloat, 48}, {0, F::kFloat, 52}, {0, F::kFloat2, 56}, {0, F::kFloat4, 64}}); break;
      // position, normal, texcoord 0 (4) and 1 (2) (db::dbGardenLongGrassVertex_s)
      case RaceInput::kLongGrassMesh: desc.SetVertices(48, {{0, F::kFloat3, 0}, {0, F::kFloat3, 12}, {0, F::kFloat4, 24}, {0, F::kFloat2, 40}}); break;
      case RaceInput::kGrid: desc.SetVertices(sizeof(GridVertex), {{0, F::kFloat3, offsetof(GridVertex, position)}, {0, F::kFloat2, offsetof(GridVertex, uv)}}); break;
    }
    desc.vertex = vs_[size_t(draw.kind)];
    desc.fragment = gbuffer ? GBufferShader(draw.kind) : ps_[size_t(draw.kind)];
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      rhi::BlendTarget& b = desc.blend[i];
      if (draw.blend == RaceBlend::kAlpha && !gbuffer) {
        b = frame::AlphaBlendTarget();
      }
      b.write_mask = i == 0 || gbuffer ? kWriteAll : 0;
    }
    const bool depth = desc.depth_format != rhi::Format::kUnknown && draw.depth != RaceDepth::kOff;
    desc.depth_stencil.depth_test = depth;
    desc.depth_stencil.depth_write = depth && draw.depth == RaceDepth::kTestWrite;
    desc.depth_stencil.depth_compare = rhi::Compare::kGreaterEqual;
    if (warm != nullptr) {
      const rhi::GraphicsPipeline* pipeline = device_->RequestPipeline(desc, warm, true);
      if (!pipeline && !*warm) {
        LogError("race: a G-buffer pipeline (kind {}) could not be made", int(draw.kind));
      }
      return pipeline;
    }
    const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
    if (!pipeline) {
      LogError("race: a pipeline (kind {}) could not be made", int(draw.kind));
    }
    return pipeline;
  }

  // The water's unit quad, made once.
  bool Quad(const frame::FrameContext& context, rhi::Buffer** vertices, rhi::Buffer** indices) {
    if (!quad_vertices_) {
      quad_vertices_ = Make(context, rhi::BytesOf(std::span(&kUnitQuad[0][0], 8)), false, "race water quad");
      quad_indices_ = Make(context, rhi::BytesOf(std::span(kUnitQuadIndices)), true, "race water quad indices");
    }
    *vertices = quad_vertices_.get();
    *indices = quad_indices_.get();
    return quad_vertices_ && quad_indices_;
  }

 private:
  rhi::BufferPtr Make(const frame::FrameContext& context, std::span<const uint8_t> bytes, bool index, const char* name) {
    rhi::BufferPtr buffer = device_->CreateBuffer({bytes.size(), index ? rhi::kUsageIndex : rhi::kUsageVertex, name});
    if (buffer) {
      context.commands->UploadBuffer(buffer.get(), 0, bytes);
    }
    return buffer;
  }

  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  std::array<const rhi::Shader*, size_t(RaceKind::kCount)> vs_{}, ps_{};
  const rhi::Shader* ground_gbuffer_ps_ = nullptr;
  const rhi::Shader* perimeter_gbuffer_ps_ = nullptr;
  rhi::BufferPtr quad_vertices_, quad_indices_;
};

}  // namespace

namespace {

// The race's lighting of a ground or perimeter draw as a row of the deferred renderer's light table
// (deferred::LightKind::kRace): the ground's from PS c248 to c255 (the camera, the sun's colour and direction, the
// shadow's ambient share and depth row), the perimeter meshes' from PS c0 to c3 (the camera, the ambient, the sun's
// direction and colour) and the same shadow; both with the shadow map's projection, VS c8 to c11.
deferred::LightRow RaceRow(const RaceDraw& draw) {
  const RaceConstants& c = draw.constants;
  deferred::LightRow row;
  if (draw.kind == RaceKind::kGround) {
    std::copy_n(c.ps_high[3], 3, row.sun_direction);
    std::copy_n(c.ps_high[2], 3, row.sun_colour);
    std::copy_n(draw.ambient, 3, row.ambient);
    std::copy_n(c.ps_high[1], 3, row.camera_position);
    row.shadow[3] = uint32_t(deferred::RaceLight::kTrack);
  } else {
    std::copy_n(c.ps[2], 3, row.sun_direction);
    std::copy_n(c.ps[3], 3, row.sun_colour);
    std::copy_n(c.ps[1], 3, row.ambient);
    std::copy_n(c.ps[0], 3, row.camera_position);
    row.shadow[3] = uint32_t(deferred::RaceLight::kPerimeter);
  }
  // VS c8 to c11 are the projection's columns as the vertex shader's dp4s read them; the row holds it as a matrix the
  // world point multiplies from the left.
  for (int r = 0; r < 4; ++r) {
    for (int k = 0; k < 4; ++k) {
      row.inner_shadow[r][k] = c.vs[8 + k][r];
    }
  }
  std::copy_n(c.ps_high[8], 4, row.inner_depth);
  row.extra_direction[3] = c.ps_high[7][0];
  row.shadow[0] = uint32_t(deferred::SunShadow::kSingle);
  row.shadow[2] = uint32_t(deferred::LightKind::kRace);
  return row;
}

// A ground or perimeter draw's row of the frame's light table, when it is filled into the G-buffer: -1 for the other
// kinds, when the kind has no fill or the frame's rows are all taken. The fill and the forward step after the lighting
// ask alike.
int32_t FillRow(const FrameRaceResources& r, const RaceDraw& draw, deferred::LightTable& lights) {
  return r.FillsGBuffer(draw.kind) ? lights.Find(RaceRow(draw)) : -1;
}

// One draw on the pass's targets, or its fill into the G-buffer with its light row (`row` 0 or more).
void RecordDraw(frame::FrameContext& context, FrameRaceResources& r, const RaceDraw& draw, bool reversed, int32_t row) {
  rhi::CommandList* commands = context.commands;
  const frame::FrameBindings& bindings = *context.bindings;
  const rhi::GraphicsPipeline* pipeline = r.Pipeline(context, draw, row >= 0);
  if (!pipeline) {
    return;
  }
  rhi::Buffer* vertices = nullptr;
  rhi::Buffer* indices = nullptr;
  uint32_t count = 0;
  if (InputOf(draw.kind) == RaceInput::kQuad) {
    if (!r.Quad(context, &vertices, &indices)) {
      return;
    }
    count = uint32_t(std::size(kUnitQuadIndices));
  } else {
    vertices = context.buffers->Get(draw.mesh.vertices);
    indices = context.buffers->Get(draw.mesh.indices);
    count = draw.mesh.index_count;
    if (!vertices || !indices || count == 0) {
      return;
    }
  }
  RaceConstants c = draw.constants;
  std::array<rhi::TextureBinding, kPixelSlots> pixel;
  pixel.fill(bindings.Empty());
  std::array<rhi::TextureBinding, kVertexSlots> vertex;
  vertex.fill(bindings.Empty());
  for (uint32_t fetch = 0; fetch < kFetchSlots; ++fetch) {
    const TextureRef& ref = draw.textures[fetch];
    if (!ref.texture) {
      continue;
    }
    const TextureBinding binding = context.textures->Bind(commands, ref);
    const rhi::TextureBinding slot = bindings.Slot(binding);
    if (fetch == kVertexFetchSlot) {
      vertex[0] = slot;
    } else if (kSlotOfFetch[fetch] >= 0) {
      pixel[size_t(kSlotOfFetch[fetch])] = slot;
    }
    if (fetch == kShadowFetchSlot) {
      c.flags[1] = binding.found ? frame::BorderMode(ref.sampling) : 0;
    }
  }
  if (reversed) {
    c.flags[0] |= kFlagReversedDepth;
  }
  if (row >= 0) {
    c.flags[2] = uint32_t(row);
  }
  commands->SetPipeline(pipeline);
  commands->SetTextures(rhi::Stage::kVertex, 0, vertex);
  commands->SetTextures(rhi::Stage::kFragment, 0, pixel);
  const rhi::BufferBinding vertex_buffer = {vertices, 0};
  commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
  commands->PushUniformsBoth(0, c);
  commands->SetIndexBuffer({indices, 0}, rhi::IndexFormat::k32);
  commands->DrawIndexed(count);
}

// The draw group a draw is in, for the Deferred Pass option's views (render_frame.h kDrawGroup*).
uint32_t DrawGroupOf(RaceKind kind) {
  switch (kind) {
    case RaceKind::kShell:
    case RaceKind::kFins:
    case RaceKind::kPerimeterShellBase:
    case RaceKind::kPerimeterShell: return kDrawGroupGrass;
    case RaceKind::kWater: return kDrawGroupWater;
    default: return 0;
  }
}

}  // namespace

uint32_t RaceWork::DrawGroups() const {
  uint32_t groups = 0;
  for (const RaceDraw& draw : draws) {
    groups |= DrawGroupOf(draw.kind);
  }
  return groups;
}

bool RaceWork::Record(frame::FrameContext& context) const {
  FrameRaceResources& r = context.cache->Get<FrameRaceResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (draws.empty() || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  const bool reversed = context.view->depth_range[0] > context.view->depth_range[1];
  context.Resume();
  context.commands->SetViewport(context.ViewViewport());
  context.commands->SetScissor(context.FullScissor());
  // In the deferred renderer's forward step the draws its fill drew are left out.
  const bool remainder = context.deferred_remainder && context.lights != nullptr;
  for (const RaceDraw& draw : draws) {
    if (remainder && FillRow(r, draw, *context.lights) >= 0) {
      continue;
    }
    if (context.draw_groups != 0 && (DrawGroupOf(draw.kind) & context.draw_groups) == 0) {
      continue;
    }
    RecordDraw(context, r, draw, reversed, -1);
  }
  return true;
}

bool RaceWork::RecordGBuffer(frame::FrameContext& context) const {
  FrameRaceResources& r = context.cache->Get<FrameRaceResources>();
  if (context.lights == nullptr || !r.Init(context) || draws.empty() || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  const bool reversed = context.view->depth_range[0] > context.view->depth_range[1];
  bool began = false;
  bool left = false;
  for (const RaceDraw& draw : draws) {
    const int32_t row = FillRow(r, draw, *context.lights);
    if (row < 0) {
      left = true;
      continue;
    }
    if (!began) {
      began = true;
      context.Resume();
      context.commands->SetViewport(context.ViewViewport());
      context.commands->SetScissor(context.FullScissor());
    }
    RecordDraw(context, r, draw, reversed, row);
  }
  return left;
}

bool RaceWork::MayFillGBuffer() const {
  return std::any_of(draws.begin(), draws.end(), [](const RaceDraw& draw) { return draw.kind == RaceKind::kGround || draw.kind == RaceKind::kPerimeter; });
}

bool WarmGBufferPipelines(const frame::FrameContext& context, bool* pending) {
  *pending = false;
  FrameRaceResources& r = context.cache->Get<FrameRaceResources>();
  if (!r.Init(context)) {
    return true;
  }
  bool made = true;
  for (const RaceKind kind : {RaceKind::kGround, RaceKind::kPerimeter}) {
    if (!r.FillsGBuffer(kind)) {
      continue;
    }
    RaceDraw draw;
    draw.kind = kind;
    draw.depth = RaceDepth::kTestWrite;
    bool waiting = false;
    made = (r.Pipeline(context, draw, true, &waiting) != nullptr || waiting) && made;
    *pending = *pending || waiting;
  }
  return made;
}

}  // namespace detip::native::render::race
