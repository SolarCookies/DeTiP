// The parts of the render hardware interface every backend shares (rhi.h): the format table, the pipeline hash, the
// device's caches, and the walk of the backend registry (rhi_backend.h) that picks the device.

#include "render/rhi/rhi.h"

#include <algorithm>
#include <bit>
#include <cstring>

#include <SDL3/SDL_stdinc.h>

#include "core/profile.h"
#include "render/render_log.h"
#include "render/rhi/rhi_backend.h"
#include "render/rhi/rhi_pipelines.h"
#include "render/rhi/shader_files.h"

namespace detip::native::render::rhi {

namespace {

constexpr FormatInfo kFormats[] = {
    {"unknown", 0, 1, false, false},
    {"RGBA8", 4, 1, false, false},
    {"BGRA8", 4, 1, false, false},
    {"R8", 1, 1, false, false},
    {"RG8", 2, 1, false, false},
    {"RG8 snorm", 2, 1, false, false},
    {"BGRA4", 2, 1, false, false},
    {"B5G6R5", 2, 1, false, false},
    {"RGBA16", 8, 1, false, false},
    {"R32 float", 4, 1, false, false},
    {"BC1", 8, 4, false, false},
    {"BC2", 16, 4, false, false},
    {"BC3", 16, 4, false, false},
    {"BC4", 8, 4, false, false},
    {"BC5", 16, 4, false, false},
    {"D32", 4, 1, true, false},
    {"D32S8", 8, 1, true, true},
    {"R16 float", 2, 1, false, false},
    {"RG16 float", 4, 1, false, false},
    {"RGBA16 float", 8, 1, false, false},
    {"RGB10A2", 4, 1, false, false},
    {"RG11B10 float", 4, 1, false, false},
    {"RG32 float", 8, 1, false, false},
    {"RGBA32 float", 16, 1, false, false},
    {"BC7", 16, 4, false, false},
    {"ASTC 4x4", 16, 4, false, false},
};
static_assert(std::size(kFormats) == size_t(Format::kCount), "a row per format");

// Feeds a description's fields one by one (so padding never reaches the hash), each folded in with a multiply and a
// rotate: cheap enough for the per draw lookups of the pipeline and sampler caches.
class Hasher {
 public:
  template <typename T>
  void Add(const T& value) {
    uint64_t bits = 0;
    static_assert(sizeof(T) <= sizeof(bits));
    std::memcpy(&bits, &value, sizeof(T));
    state_ = std::rotl((state_ ^ bits) * 0x9E3779B97F4A7C15ull, 29);
  }
  uint64_t Digest() const { return state_ ^ (state_ >> 32); }

 private:
  uint64_t state_ = 0xCBF29CE484222325ull;
};

struct DriverNames {
  const char* name;
  const char* title;
};

constexpr DriverNames kDriverNames[] = {
    {"auto", "the default order"},
    {"vulkan", "Vulkan"},
    {"d3d12", "Direct3D 12"},
    {"metal", "Metal"},
    {"gl43", "OpenGL 4.3"},
    {"gl33", "OpenGL 3.3"},
    {"deko3d", "deko3d"},
};
static_assert(std::size(kDriverNames) == size_t(Driver::kCount), "a row per driver");

// The backends the build holds, in fallback order (rhi_backend_list.h).
#define DETIP_RHI_BACKEND_ENTRY(name) &name::Backend,
constexpr const BackendEntry& (*kBackends[])() = {DETIP_RHI_BACKEND_LIST(DETIP_RHI_BACKEND_ENTRY)};
#undef DETIP_RHI_BACKEND_ENTRY

// For tests of the fallback chain: DETIP_RENDER_REFUSE names drivers (as --render-driver does, by commas) that are
// passed over as if the graphics card had none of them.
bool RefusedForTest(Driver driver) {
  const char* refused = SDL_getenv("DETIP_RENDER_REFUSE");
  if (!refused) {
    return false;
  }
  std::string_view list(refused);
  while (!list.empty()) {
    const size_t comma = list.find(',');
    if (ParseDriver(list.substr(0, comma)) == driver) {
      return true;
    }
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  return false;
}

// The message for the player when no driver made a device.
std::string FailureMessage(const std::vector<DeviceAttempt>& attempts) {
  std::string message = "No compatible graphics card or driver was found.\n\nTried, in order:\n";
  for (const DeviceAttempt& attempt : attempts) {
    message += std::string("  ") + DriverTitle(attempt.driver) + ": " + attempt.why + "\n";
  }
  message += "\nDeTiP needs a graphics card with Vulkan 1.1, Direct3D 12 or OpenGL 3.3 (Metal on a Mac) and current drivers for it.";
  return message;
}

}  // namespace

const char* DriverName(Driver driver) {
  return kDriverNames[size_t(driver) < std::size(kDriverNames) ? size_t(driver) : 0].name;
}

const char* DriverTitle(Driver driver) {
  return kDriverNames[size_t(driver) < std::size(kDriverNames) ? size_t(driver) : 0].title;
}

std::optional<Driver> ParseDriver(std::string_view name) {
  for (size_t i = 0; i < std::size(kDriverNames); ++i) {
    if (name == kDriverNames[i].name) {
      return Driver(i);
    }
  }
  return std::nullopt;
}

bool WindowNeedsOpenGL(Driver driver) {
  for (const auto backend : kBackends) {
    const BackendEntry& entry = backend();
    if (entry.opengl_window && (driver == Driver::kAuto || std::find(entry.drivers.begin(), entry.drivers.end(), driver) != entry.drivers.end())) {
      return true;
    }
  }
  return false;
}

const FormatInfo& InfoOf(Format format) {
  return kFormats[size_t(format) < std::size(kFormats) ? size_t(format) : 0];
}

GraphicsPipelineDesc& GraphicsPipelineDesc::SetVertices(uint16_t stride, std::initializer_list<VertexAttribute> layout) {
  buffers[0] = {stride, false};
  buffer_count = 1;
  attribute_count = 0;
  for (const VertexAttribute& attribute : layout) {
    if (attribute_count < kMaxVertexAttributes) {
      attributes[attribute_count++] = attribute;
    }
  }
  return *this;
}

uint64_t HashOf(const GraphicsPipelineDesc& desc) {
  Hasher h;
  h.Add(desc.vertex);
  h.Add(desc.fragment);
  h.Add(desc.attribute_count);
  for (uint32_t i = 0; i < desc.attribute_count; ++i) {
    h.Add(desc.attributes[i].buffer);
    h.Add(desc.attributes[i].format);
    h.Add(desc.attributes[i].offset);
  }
  h.Add(desc.buffer_count);
  for (uint32_t i = 0; i < desc.buffer_count; ++i) {
    h.Add(desc.buffers[i].stride);
    h.Add(desc.buffers[i].per_instance);
  }
  h.Add(desc.primitive);
  h.Add(desc.raster.cull);
  h.Add(desc.raster.front);
  h.Add(desc.raster.depth_bias);
  h.Add(desc.raster.slope_bias);
  const DepthStencilState& d = desc.depth_stencil;
  h.Add(d.depth_test);
  h.Add(d.depth_write);
  h.Add(d.depth_compare);
  h.Add(d.stencil);
  for (const StencilFace& face : {d.front, d.back}) {
    h.Add(face.fail);
    h.Add(face.depth_fail);
    h.Add(face.pass);
    h.Add(face.compare);
  }
  h.Add(d.read_mask);
  h.Add(d.write_mask);
  h.Add(desc.colour_count);
  for (uint32_t i = 0; i < desc.colour_count; ++i) {
    const BlendTarget& b = desc.blend[i];
    h.Add(desc.colour_formats[i]);
    h.Add(b.enable);
    h.Add(b.src);
    h.Add(b.dst);
    h.Add(b.op);
    h.Add(b.src_alpha);
    h.Add(b.dst_alpha);
    h.Add(b.op_alpha);
    h.Add(b.write_mask);
  }
  h.Add(desc.depth_format);
  return h.Digest();
}

void RenderPassDesc::TargetFormats(GraphicsPipelineDesc& desc) const {
  desc.colour_count = uint8_t(colour_count);
  for (uint32_t i = 0; i < kMaxColourTargets; ++i) {
    desc.colour_formats[i] = i < colour_count && colours[i].texture ? colours[i].texture->desc.format : Format::kUnknown;
  }
  desc.depth_format = depth.texture ? depth.texture->desc.format : Format::kUnknown;
}

std::unique_ptr<Device> Device::Create(const Surface& surface, const DeviceOptions& options, DeviceReport* report) {
  DeviceReport local;
  DeviceReport& out = report ? *report : local;
  out = {};
  for (const auto backend : kBackends) {
    const BackendEntry& entry = backend();
    for (const Driver driver : entry.drivers) {
      if (options.driver != Driver::kAuto && options.driver != driver) {
        continue;
      }
      std::string why;
      std::unique_ptr<Device> device;
      if (RefusedForTest(driver)) {
        why = "refused for a test (DETIP_RENDER_REFUSE)";
      } else {
        device = entry.create(surface, options, driver, &why);
      }
      if (device) {
        const char* reason = options.driver != Driver::kAuto ? "asked for with --render-driver" : out.attempts.empty() ? "first in the default order" : "the drivers before it failed";
        std::string tried;
        for (const DeviceAttempt& attempt : out.attempts) {
          tried += std::string("; ") + DriverTitle(attempt.driver) + ": " + attempt.why;
        }
        LogInfo("rhi: {} chosen ({}, the {} backend){}", DriverTitle(driver), reason, entry.name, tried);
        out.attempts.push_back({driver, ""});
        device->shader_files_->ReadAhead(device->shader_extension());
        device->LoadPipelineList(options.pipeline_list, options.pipeline_list_shipped);
        return device;
      }
      LogWarn("rhi: {} cannot be used: {}", DriverTitle(driver), why);
      out.attempts.push_back({driver, why});
    }
  }
  if (out.attempts.empty()) {
    out.attempts.push_back({options.driver, "this build has no backend for it"});
  }
  out.failure = FailureMessage(out.attempts);
  std::string tried;
  for (const DeviceAttempt& attempt : out.attempts) {
    tried += std::string(tried.empty() ? "" : "; ") + DriverTitle(attempt.driver) + ": " + attempt.why;
  }
  LogError("rhi: no compatible graphics card or driver: {}", tried);
  return nullptr;
}

Device::Device(std::filesystem::path shader_folder, Driver driver) : driver_(driver), shader_files_(std::make_unique<ShaderFiles>(std::move(shader_folder))) {}

Device::~Device() = default;

size_t Device::SamplerKey::operator()(const SamplerDesc& desc) const {
  Hasher h;
  h.Add(desc.min);
  h.Add(desc.mag);
  h.Add(desc.mip);
  h.Add(desc.u);
  h.Add(desc.v);
  h.Add(desc.w);
  h.Add(desc.white_border);
  return size_t(h.Digest());
}

void Device::ReleaseCaches() {
  if (pipeline_cache_) {
    SavePipelineList();
    pipeline_cache_->Clear([this](GraphicsPipeline* pipeline) { DestroyPipeline(pipeline); });
    pipeline_cache_.reset();
  }
  for (auto& [name, pipeline] : compute_pipelines_) {
    if (pipeline) {
      DestroyComputePipeline(pipeline);
    }
  }
  compute_pipelines_.clear();
  for (auto& [name, shader] : shaders_) {
    if (shader) {
      DestroyShader(shader);
    }
  }
  shaders_.clear();
  for (auto& [desc, sampler] : samplers_) {
    DestroySampler(sampler);
  }
  samplers_.clear();
}

const Sampler* Device::GetSampler(const SamplerDesc& desc) {
  if (const auto it = samplers_.find(desc); it != samplers_.end()) {
    return it->second;
  }
  Sampler* sampler = MakeSampler(desc);
  if (sampler) {
    samplers_.emplace(desc, sampler);
  }
  return sampler;
}

const Shader* Device::GetShader(Stage stage, std::string_view entry) {
  const std::string name(entry);
  if (const auto it = shaders_.find(name); it != shaders_.end()) {
    return it->second;
  }
  DETIP_ZONE("rhi make shader");
  DETIP_ZONE_TEXT(name);
  const ShaderFile file = shader_files_->Read(entry, shader_extension());
  Shader* shader = nullptr;
  if (!file.found) {
    LogError("rhi: no shader {} ({})", name, file.path.string());
  } else {
    shader = MakeShader(stage, entry, file.code, file.resources);
    if (!shader) {
      LogError("rhi: the device refused shader {}", name);
    }
  }
  shaders_.emplace(name, shader);  // a failure is not tried again
  if (shader) {
    shader_names_.emplace(shader, name);
  }
  return shader;
}

const ComputePipeline* Device::GetComputePipeline(std::string_view entry) {
  const std::string name(entry);
  if (const auto it = compute_pipelines_.find(name); it != compute_pipelines_.end()) {
    return it->second;
  }
  ComputePipeline* pipeline = nullptr;
  if (!features_.compute) {
    LogError("rhi: compute pipeline {} asked for on a device without compute", name);
  } else {
    const ShaderFile file = shader_files_->Read(entry, shader_extension());
    if (!file.found) {
      LogError("rhi: no compute shader {} ({})", name, file.path.string());
    } else {
      pipeline = MakeComputePipeline(entry, file.code, file.resources);
      if (!pipeline) {
        LogError("rhi: the device refused compute shader {}", name);
      }
    }
  }
  compute_pipelines_.emplace(name, pipeline);  // a failure is not tried again
  return pipeline;
}

PipelineCache& Device::Pipelines() {
  if (!pipeline_cache_) {
    pipeline_cache_ = std::make_unique<PipelineCache>(*this, makes_pipelines_on_any_thread());
  }
  return *pipeline_cache_;
}

const GraphicsPipeline* Device::GetPipeline(const GraphicsPipelineDesc& desc) {
  return Pipelines().Get(desc);
}

const GraphicsPipeline* Device::RequestPipeline(const GraphicsPipelineDesc& desc, bool* pending, bool always) {
  bool waits = false;
  const GraphicsPipeline* const pipeline = Pipelines().Request(desc, &waits, always || pipeline_deferral_.load(std::memory_order_relaxed));
  if (waits && !always) {
    ++draws_left_out_;
  }
  if (pending) {
    *pending = waits;
  }
  return pipeline;
}

void Device::SetPipelineDeferral(bool on) {
  pipeline_deferral_.store(on, std::memory_order_relaxed);
}

Device::PipelineWaits Device::TakePipelineWaits() {
  PipelineWaits waits;
  if (pipeline_cache_) {
    pipeline_cache_->TakeWaits(waits.ms, waits.made_here);
    waits.made_by_workers = pipeline_cache_->made_by_workers();
  }
  return waits;
}

void Device::LoadPipelineList(const std::filesystem::path& file, const std::filesystem::path& shipped) {
  pipeline_list_ = file;
  pipeline_list_entries_.clear();
  std::vector<PipelineListEntry> shipped_entries;
  const bool have_own = !file.empty() && ReadPipelineList(file, pipeline_list_entries_);
  const bool have_shipped = !shipped.empty() && ReadPipelineList(shipped, shipped_entries);
  if (!have_own && !have_shipped) {
    return;
  }
  PipelineCache& cache = Pipelines();
  if (!cache.any_thread()) {
    LogInfo("rhi: {} pipelines in the lists; this backend makes them as they are first drawn", pipeline_list_entries_.size() + shipped_entries.size());
    return;
  }
  // Each entry's shaders found by name (an entry whose shader is gone from this build is dropped from the PC's list),
  // and the pipeline handed to the workers; the shipped list's first, as they are the ones every run draws.
  DETIP_ZONE("rhi pipeline list");
  const auto prewarm = [this, &cache](const PipelineListEntry& entry) {
    GraphicsPipelineDesc desc = entry.desc;
    desc.vertex = GetShader(Stage::kVertex, entry.vertex);
    desc.fragment = GetShader(Stage::kFragment, entry.fragment);
    if (!desc.vertex || !desc.fragment) {
      return false;
    }
    cache.Prewarm(desc);
    return true;
  };
  size_t handed = 0;
  for (const PipelineListEntry& entry : shipped_entries) {
    handed += prewarm(entry) ? 1 : 0;
  }
  std::vector<PipelineListEntry> kept;
  kept.reserve(pipeline_list_entries_.size());
  for (PipelineListEntry& entry : pipeline_list_entries_) {
    if (prewarm(entry)) {
      kept.push_back(std::move(entry));
    }
  }
  LogInfo("rhi: {} pipelines handed to the pipeline workers: {} of earlier runs ({}), {} shipped with the program", handed + kept.size(), kept.size(), file.string(), handed);
  pipeline_list_entries_ = std::move(kept);
}

void Device::SavePipelineList() {
  if (pipeline_list_.empty() || !pipeline_cache_) {
    return;
  }
  // The list's entries kept in their order, then the pipelines this run made that it did not have.
  std::vector<PipelineListEntry> entries = pipeline_list_entries_;
  std::unordered_map<GraphicsPipelineDesc, bool, PipelineDescKey> listed;
  for (const PipelineListEntry& entry : entries) {
    GraphicsPipelineDesc desc = entry.desc;
    const auto vertex = shaders_.find(entry.vertex);
    const auto fragment = shaders_.find(entry.fragment);
    desc.vertex = vertex != shaders_.end() ? vertex->second : nullptr;
    desc.fragment = fragment != shaders_.end() ? fragment->second : nullptr;
    listed.emplace(desc, true);
  }
  size_t added = 0;
  for (const GraphicsPipelineDesc& desc : pipeline_cache_->Made()) {
    const auto vertex = shader_names_.find(desc.vertex);
    const auto fragment = shader_names_.find(desc.fragment);
    if (vertex == shader_names_.end() || fragment == shader_names_.end() || listed.contains(desc)) {
      continue;
    }
    PipelineListEntry entry;
    entry.vertex = vertex->second;
    entry.fragment = fragment->second;
    entry.desc = desc;
    entry.desc.vertex = nullptr;
    entry.desc.fragment = nullptr;
    entries.push_back(std::move(entry));
    ++added;
  }
  if (added == 0 && entries.size() == pipeline_list_entries_.size() && std::filesystem::exists(pipeline_list_)) {
    return;
  }
  if (!WritePipelineList(pipeline_list_, entries)) {
    LogWarn("rhi: the pipeline list could not be written to {}", pipeline_list_.string());
    return;
  }
  LogInfo("rhi: the pipeline list has {} pipelines, {} new this run ({})", entries.size(), added, pipeline_list_.string());
}

}  // namespace detip::native::render::rhi
