#pragma once

// The render hardware interface (docs/native_rhi.md): what the renderer asks of a graphics API, and nothing of any one
// API. A backend in rhi/<name>/ implements it (rhi/sdlgpu/ over SDL3's GPU API, rhi/gl/ over OpenGL, rhi/deko3d/ over
// the Switch's deko3d); the build lists the backends it holds in DETIP_RHI_BACKENDS and Device::Create tries their
// drivers in the fallback order (rhi_backend.h), so everything above this header (frame/, the passes, the overlay) is
// the same on every platform.
//
// Its shape follows SDL GPU, the strictest of the APIs it has to fit (SDL GPU, deko3d, OpenGL and OpenGL ES):
//
// * Pipelines are whole objects: shaders, vertex layout, raster, depth, stencil and blend state and the target formats
//   in one GraphicsPipelineDesc, made once and cached by the device by its hash (GetPipeline).
// * Resources are bound to slots, never through tables: per shader stage up to kMaxTextureSlots textures, each with
//   its sampler, kMaxStorageSlots read only storage buffers and kMaxUniformSlots blocks of uniform data pushed per draw
//   (PushUniforms). The HLSL declares them as shaders/render_slots.hlsli lays them out.
// * Drawing happens inside render passes; copies and compute work outside them. Clearing is a render pass's load
//   operation. Compute work (where DeviceFeatures::compute says the device has it) runs in compute passes, each naming
//   the storage buffers its dispatches write up front, as SDL GPU binds them.
// * Barriers are the backend's business: a texture drawn into in one pass and sampled in the next needs nothing.
// * Ray queries (docs/native_sdl_raytracing.md), where DeviceFeatures::ray_queries says the device has them: acceleration
//   structures built outside every pass (BuildBottomLevel, BuildTopLevel) and read by compute shaders that trace rays
//   inline, bound after the stage's read only storage buffers.
// * Uploads (UploadTexture, UploadBuffer) and the frame's transient memory (Allocate) reach the GPU before any command
//   of the frame they were made in, whenever during the frame they are asked for.
//
// Threads: the device is made on the thread that owns the window; everything else belongs to the render thread, but for
// the pipeline workers, which make graphics pipelines on backends that can make them on any thread (RequestPipeline).

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "render/render_surface.h"

namespace detip::native::render::rhi {

// Per shader stage: sampled textures (each paired with a sampler), read only storage buffers, uniform blocks.
constexpr uint32_t kMaxTextureSlots = 16;
constexpr uint32_t kMaxStorageSlots = 8;
constexpr uint32_t kMaxUniformSlots = 4;
constexpr uint32_t kMaxVertexAttributes = 16;
constexpr uint32_t kMaxVertexBuffers = 4;
constexpr uint32_t kMaxColourTargets = 8;  // the deferred renderer's G-buffer takes five (docs/native_deferred.md 2.2)

// ---- Formats ----

enum class Format : uint8_t {
  kUnknown,
  kRGBA8,      // R8G8B8A8_UNORM
  kBGRA8,      // B8G8R8A8_UNORM
  kR8,
  kRG8,
  kRG8Snorm,
  kBGRA4,      // B4G4R4A4_UNORM
  kB5G6R5,
  kRGBA16,     // R16G16B16A16_UNORM
  kR32Float,
  kBC1,
  kBC2,
  kBC3,
  kBC4,
  kBC5,
  kD32,        // 32 bit float depth
  kD32S8,      // 32 bit float depth, 8 bit stencil
  // Not used by the game's own frame; there for later work (a G-buffer's targets, HDR, larger and better compressed
  // textures, docs/native_rhi.md, Headroom). A backend answers Supports for each.
  kR16Float,
  kRG16Float,
  kRGBA16Float,
  kRGB10A2,
  kRG11B10Float,
  kRG32Float,
  kRGBA32Float,
  kBC7,
  kASTC4x4,
  kCount,
};

struct FormatInfo {
  const char* name;
  uint8_t block_bytes;  // bytes of one texel, or of one 4 x 4 block
  uint8_t block_edge;   // 1, or 4 for the block compressed formats
  bool depth;
  bool stencil;
};

const FormatInfo& InfoOf(Format format);

// ---- Resources ----

enum class Stage : uint8_t { kVertex, kFragment, kCompute };

enum class TextureType : uint8_t { k2D, kCube, k2DArray, k3D };

// TextureDesc::usage bits.
constexpr uint8_t kUsageSampled = 1;
constexpr uint8_t kUsageColourTarget = 2;
constexpr uint8_t kUsageDepthTarget = 4;
constexpr uint8_t kUsageStorageRead = 8;    // read by compute work as a storage texture (later work)
constexpr uint8_t kUsageStorageWrite = 16;  // written by compute work
constexpr uint8_t kUsageVertexSampled = 32;  // a target vertex shaders read too: one without it lets the next passes' vertices be worked on while it is still being drawn

struct TextureDesc {
  TextureType type = TextureType::k2D;
  Format format = Format::kRGBA8;
  uint32_t width = 1;
  uint32_t height = 1;
  uint32_t depth_or_layers = 1;  // a 2D array's layers or a volume's depth; 1 for 2D, 6 is implied for a cube
  uint32_t levels = 1;
  uint8_t usage = kUsageSampled;
  std::string name;
};

// A texture: its description, and the backend's object behind it (the backend derives from this). Textures are made
// shared (TexturePtr), so a backend can keep one alive while work it was given is still waiting.
struct Texture : std::enable_shared_from_this<Texture> {
  TextureDesc desc;
  uint32_t layers() const { return desc.type == TextureType::kCube ? 6 : desc.type == TextureType::k2DArray ? desc.depth_or_layers : 1; }
};

// BufferDesc::usage bits.
constexpr uint8_t kUsageVertex = 1;
constexpr uint8_t kUsageIndex = 2;
constexpr uint8_t kUsageStorage = 4;  // read by shaders as a ByteAddressBuffer
constexpr uint8_t kUsageIndirect = 8;  // the arguments of indirect draws
constexpr uint8_t kUsageComputeWrite = 16;  // written by compute work (a read write storage buffer of a compute pass)
constexpr uint8_t kUsageRayInput = 32;      // vertices or indices an acceleration structure is built from (ray queries)

struct BufferDesc {
  uint64_t size = 0;
  uint8_t usage = kUsageVertex;
  std::string name;
};

struct Buffer : std::enable_shared_from_this<Buffer> {
  BufferDesc desc;
};

// Resources are shared: whoever holds one keeps it alive, and the backend lets it go only once the frames in flight
// that used it are done.
using TexturePtr = std::shared_ptr<Texture>;
using BufferPtr = std::shared_ptr<Buffer>;

enum class IndexFormat : uint8_t { k16, k32 };

// ---- Ray queries ----

// A bottom level structure holds triangles (one geometry each in the renderer's use), a top level one instances of
// bottom levels; shaders trace rays through a top level one.
enum class AccelerationType : uint8_t { kBottom, kTop };

struct AccelerationDesc {
  AccelerationType type = AccelerationType::kBottom;
  std::vector<uint32_t> max_triangles;  // a bottom level's: the most triangles of each geometry
  uint32_t max_instances = 0;           // a top level's
  // A bottom level that can be compacted once built (Device::CompactedSize, CommandList::Compact), or, with `size`, one
  // of that many bytes made to be compacted into.
  bool compactable = false;
  // A bottom level refitted as its geometry moves (CommandList::BuildBottomLevel with `update`), built for a fast build
  // rather than the fastest traces.
  bool updatable = false;
  uint64_t size = 0;
  std::string name;
};

// Shared as the other resources are: the backend lets one go once the frames in flight that used it are done.
struct AccelerationStructure : std::enable_shared_from_this<AccelerationStructure> {
  AccelerationDesc desc;
};
using AccelerationPtr = std::shared_ptr<AccelerationStructure>;

// One geometry of a bottom level build: float3 positions `vertex_stride` bytes apart, indexed or a plain triangle list.
// Both buffers are made with kUsageRayInput. An opaque geometry reports its hits at once; any other gives the shader
// candidate hits to accept or pass over (an alpha tested surface).
struct RayGeometry {
  const Buffer* vertices = nullptr;
  uint32_t vertex_offset = 0;  // bytes
  uint32_t vertex_stride = 12;
  uint32_t vertex_count = 0;
  const Buffer* indices = nullptr;  // null for a plain triangle list
  uint32_t index_offset = 0;        // bytes
  IndexFormat index_format = IndexFormat::k16;
  uint32_t index_count = 0;
  bool opaque = true;
};

// One instance of a top level build: its bottom level placed in the world by a row major 3 x 4 matrix taking a point
// (x, y, z, 1) as a column, its id (24 bits, the shader's InstanceID) and the mask rays are matched against. Faces are
// never culled by the instance.
struct RayInstance {
  float transform[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
  uint32_t id = 0;
  uint8_t mask = 0xFF;
  const AccelerationStructure* bottom = nullptr;
};

enum class Filter : uint8_t { kPoint, kLinear };
// Clamp to border is not in every API (SDL GPU lacks it): where a backend has none it clamps to the edge, and the
// shaders that depend on a border colour make it themselves (docs/native_rhi.md, Gaps).
enum class Address : uint8_t { kWrap, kMirror, kClampToEdge, kClampToBorder };

struct SamplerDesc {
  Filter min = Filter::kLinear;
  Filter mag = Filter::kLinear;
  Filter mip = Filter::kLinear;
  Address u = Address::kWrap;
  Address v = Address::kWrap;
  Address w = Address::kWrap;
  bool white_border = false;  // else transparent black

  bool operator==(const SamplerDesc&) const = default;
};

// What a compiled shader declares, as the build's reflection wrote it beside the shader (shaders.cmake).
struct ShaderResources {
  uint32_t textures = 0;
  uint32_t storage_buffers = 0;            // read only
  uint32_t uniform_buffers = 0;
  uint32_t clip_distances = 0;             // the user clip distances a vertex shader writes (SV_ClipDistance)
  uint32_t readwrite_storage_buffers = 0;  // a compute shader's written storage buffers
  std::array<uint32_t, 3> threads{};       // a compute shader's thread group size ([numthreads])
  uint32_t acceleration_structures = 0;    // the top level structures a ray query shader traces, after its storage buffers
};

// Owned by the device's caches until it goes. Each backend derives its own with the API's object.
struct Sampler {};

struct Shader {
  Stage stage = Stage::kVertex;
  ShaderResources resources;
};

struct GraphicsPipeline {};

// A compute shader made ready to dispatch (Device::GetComputePipeline): SDL GPU makes compute work from the shader's
// code directly, so the pipeline is the shader.
struct ComputePipeline {
  ShaderResources resources;
};

// ---- Pipeline state ----

enum class VertexFormat : uint8_t { kFloat, kFloat2, kFloat3, kFloat4, kUByte4Norm, kUByte4, kUInt, kUInt2, kUInt3, kUInt4 };

// An attribute's location is its index in GraphicsPipelineDesc::attributes; HLSL names it TEXCOORD<location>.
struct VertexAttribute {
  uint8_t buffer = 0;
  VertexFormat format = VertexFormat::kFloat4;
  uint16_t offset = 0;

  bool operator==(const VertexAttribute&) const = default;
};

struct VertexBufferLayout {
  uint16_t stride = 0;
  bool per_instance = false;

  bool operator==(const VertexBufferLayout&) const = default;
};

enum class Primitive : uint8_t { kTriangleList, kTriangleStrip, kLineList, kLineStrip, kPointList };
enum class CullMode : uint8_t { kNone, kFront, kBack };
enum class FrontFace : uint8_t { kCounterClockwise, kClockwise };
enum class Compare : uint8_t { kNever, kLess, kEqual, kLessEqual, kGreater, kNotEqual, kGreaterEqual, kAlways };
enum class StencilOp : uint8_t { kKeep, kZero, kReplace, kIncrementClamp, kDecrementClamp, kInvert, kIncrementWrap, kDecrementWrap };
enum class BlendFactor : uint8_t { kZero, kOne, kSrcColour, kInvSrcColour, kDstColour, kInvDstColour, kSrcAlpha, kInvSrcAlpha, kDstAlpha, kInvDstAlpha, kConstant, kInvConstant, kSrcAlphaSaturate };
enum class BlendOp : uint8_t { kAdd, kSubtract, kReverseSubtract, kMin, kMax };

// Colour write mask bits.
constexpr uint8_t kWriteRed = 1, kWriteGreen = 2, kWriteBlue = 4, kWriteAlpha = 8, kWriteAll = 15;

struct BlendTarget {
  bool enable = false;
  BlendFactor src = BlendFactor::kOne;
  BlendFactor dst = BlendFactor::kZero;
  BlendOp op = BlendOp::kAdd;
  BlendFactor src_alpha = BlendFactor::kOne;
  BlendFactor dst_alpha = BlendFactor::kZero;
  BlendOp op_alpha = BlendOp::kAdd;
  uint8_t write_mask = kWriteAll;

  bool operator==(const BlendTarget&) const = default;
};

struct StencilFace {
  StencilOp fail = StencilOp::kKeep;
  StencilOp depth_fail = StencilOp::kKeep;
  StencilOp pass = StencilOp::kKeep;
  Compare compare = Compare::kAlways;

  bool operator==(const StencilFace&) const = default;
};

struct DepthStencilState {
  bool depth_test = false;
  bool depth_write = false;
  Compare depth_compare = Compare::kAlways;
  bool stencil = false;
  StencilFace front;
  StencilFace back;
  uint8_t read_mask = 0xFF;
  uint8_t write_mask = 0xFF;

  bool operator==(const DepthStencilState&) const = default;
};

struct RasterState {
  CullMode cull = CullMode::kNone;
  FrontFace front = FrontFace::kCounterClockwise;
  float depth_bias = 0.0f;  // in the depth format's smallest steps, as Direct3D's DepthBias
  float slope_bias = 0.0f;

  bool operator==(const RasterState&) const = default;
};

struct GraphicsPipelineDesc {
  const Shader* vertex = nullptr;
  const Shader* fragment = nullptr;
  std::array<VertexAttribute, kMaxVertexAttributes> attributes{};
  uint8_t attribute_count = 0;
  std::array<VertexBufferLayout, kMaxVertexBuffers> buffers{};
  uint8_t buffer_count = 0;
  Primitive primitive = Primitive::kTriangleList;
  RasterState raster;
  DepthStencilState depth_stencil;
  std::array<Format, kMaxColourTargets> colour_formats{};
  std::array<BlendTarget, kMaxColourTargets> blend{};
  uint8_t colour_count = 0;
  Format depth_format = Format::kUnknown;

  // One vertex buffer of `stride` bytes, its attributes in location order.
  GraphicsPipelineDesc& SetVertices(uint16_t stride, std::initializer_list<VertexAttribute> layout);

  bool operator==(const GraphicsPipelineDesc&) const = default;
};

uint64_t HashOf(const GraphicsPipelineDesc& desc);

// ---- Render passes ----

enum class LoadOp : uint8_t { kLoad, kClear, kDontCare };

struct ColourAttachment {
  Texture* texture = nullptr;
  uint32_t layer = 0;  // a cube's face
  uint32_t level = 0;
  LoadOp load = LoadOp::kLoad;
  std::array<float, 4> clear{};
};

struct DepthAttachment {
  Texture* texture = nullptr;
  LoadOp load = LoadOp::kLoad;
  float clear_depth = 0.0f;
  LoadOp stencil_load = LoadOp::kLoad;
  uint8_t clear_stencil = 0;
};

struct RenderPassDesc {
  std::array<ColourAttachment, kMaxColourTargets> colours{};
  uint32_t colour_count = 0;
  DepthAttachment depth;

  // The formats a pipeline drawing in this pass is made for.
  void TargetFormats(GraphicsPipelineDesc& desc) const;
};

// ---- Commands ----

// A container's bytes, for uploads.
template <typename Container>
std::span<const uint8_t> BytesOf(const Container& data) {
  return {reinterpret_cast<const uint8_t*>(std::data(data)), std::size(data) * sizeof(*std::data(data))};
}

struct Viewport {
  float x = 0.0f, y = 0.0f;
  float width = 0.0f, height = 0.0f;
  float min_depth = 0.0f, max_depth = 1.0f;
};

struct Rect {
  int32_t x = 0, y = 0;
  int32_t width = 0, height = 0;
};

struct TextureBinding {
  const Texture* texture = nullptr;
  const Sampler* sampler = nullptr;
};

struct BufferBinding {
  const Buffer* buffer = nullptr;
  uint64_t offset = 0;
};

// Memory of the frame the CPU writes now and the GPU reads in this frame's commands: vertices, indices and storage
// data built each frame. `host` is written, `buffer` at `offset` is bound.
struct TransientSpan {
  const Buffer* buffer = nullptr;
  uint64_t offset = 0;
  uint8_t* host = nullptr;
  uint64_t size = 0;
  explicit operator bool() const { return host != nullptr; }
};

// A rectangle of one level of one layer of a texture.
struct TextureRegion {
  Texture* texture = nullptr;
  uint32_t layer = 0;
  uint32_t level = 0;
  uint32_t x = 0, y = 0;
  uint32_t width = 0, height = 0;  // 0: the level's whole width or height
};

// The frame's commands, recorded on the render thread between Device::BeginFrame and Device::SubmitFrame.
class CommandList {
 public:
  virtual ~CommandList() = default;

  // A render pass on these targets; the pass open before is ended first. A backend may let a pass that loads the targets
  // of the one just before it carry on in it (a tiled GPU then neither writes them out nor reads them back in between).
  virtual void BeginRenderPass(const RenderPassDesc& desc) = 0;
  virtual void EndRenderPass() = 0;
  virtual bool in_render_pass() const = 0;
  // Counts the render passes begun, so a caller can tell whether the pass it began is still the open one.
  virtual uint64_t render_pass_serial() const = 0;

  // The draws and triangles recorded so far, for the frame statistics (core/frame_stats.h). A backend counts them or not.
  struct DrawCounts {
    uint64_t draws = 0;
    uint64_t triangles = 0;
  };
  const DrawCounts& draw_counts() const { return draw_counts_; }

  // In a render pass. A pipeline's bindings stay until bound again; uniform data stays until pushed again.
  virtual void SetPipeline(const GraphicsPipeline* pipeline) = 0;
  virtual void SetViewport(const Viewport& viewport) = 0;
  virtual void SetScissor(const Rect& rect) = 0;
  virtual void SetStencilReference(uint8_t reference) = 0;
  virtual void SetBlendConstants(const std::array<float, 4>& constants) = 0;
  virtual void SetVertexBuffers(uint32_t first, std::span<const BufferBinding> buffers) = 0;
  virtual void SetIndexBuffer(const BufferBinding& buffer, IndexFormat format) = 0;
  virtual void SetTextures(Stage stage, uint32_t first_slot, std::span<const TextureBinding> textures) = 0;
  virtual void SetStorageBuffers(Stage stage, uint32_t first_slot, std::span<const Buffer* const> buffers) = 0;
  virtual void PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) = 0;
  virtual void Draw(uint32_t vertex_count, uint32_t first_vertex = 0, uint32_t instance_count = 1) = 0;
  virtual void DrawIndexed(uint32_t index_count, uint32_t first_index = 0, int32_t vertex_offset = 0, uint32_t instance_count = 1) = 0;
  // Draws whose arguments a buffer holds (kUsageIndirect), `count` records one after another from `offset`: Direct3D's
  // and Vulkan's layouts (vertex count, instance count, first vertex, first instance; indexed: index count, instance
  // count, first index, vertex offset, first instance).
  virtual void DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) = 0;
  virtual void DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) = 0;

  // Outside a render pass (the open one is ended): `from`'s rectangle into `to` at its origin, formats alike.
  virtual void CopyTexture(const TextureRegion& to, const TextureRegion& from) = 0;
  // Outside every pass: `from`'s rectangle scaled into `to`'s with linear filtering, any formats (`to` made with
  // kUsageColourTarget). Only where ray queries are (the ray scene's small texture array); nothing elsewhere.
  virtual void BlitTexture(const TextureRegion& to, const TextureRegion& from) {
    static_cast<void>(to);
    static_cast<void>(from);
  }

  // Compute work, where DeviceFeatures::compute says the device has it. A compute pass begins outside render passes (the
  // open one is ended) naming the storage buffers its dispatches write (kUsageComputeWrite), read write slots 0 to
  // n - 1; inside it a pipeline is set, its textures and read only storage buffers bound (SetTextures and
  // SetStorageBuffers with Stage::kCompute), uniform data pushed (PushUniforms with Stage::kCompute) and thread groups
  // dispatched. What a dispatch wrote is seen by every command after the pass (a later pass's vertex input, or another
  // compute pass).
  virtual void BeginComputePass(std::span<const Buffer* const> written) = 0;
  virtual void EndComputePass() = 0;
  virtual void SetComputePipeline(const ComputePipeline* pipeline) = 0;
  virtual void Dispatch(uint32_t groups_x, uint32_t groups_y = 1, uint32_t groups_z = 1) = 0;

  // Ray queries, where DeviceFeatures::ray_queries says the device has them; nothing elsewhere. Builds run outside every
  // render and compute pass (the open one is ended), in the order recorded, and every later command sees what they built.
  // A structure built again is rebuilt whole, or with `update` (one made updatable and built before) refitted to geometry
  // of the same topology that moved. A compaction copies a built compactable bottom level into a structure made
  // with its compacted size (Device::CompactedSize). In a compute pass, top level structures are bound from `first_slot`
  // (the slots after the shader's read only storage buffers).
  virtual void BuildBottomLevel(AccelerationStructure* structure, std::span<const RayGeometry> geometries, bool update = false) {
    static_cast<void>(structure);
    static_cast<void>(geometries);
    static_cast<void>(update);
  }
  virtual void BuildTopLevel(AccelerationStructure* structure, std::span<const RayInstance> instances) {
    static_cast<void>(structure);
    static_cast<void>(instances);
  }
  virtual void Compact(const AccelerationStructure* source, AccelerationStructure* destination) {
    static_cast<void>(source);
    static_cast<void>(destination);
  }
  virtual void SetComputeAccelerationStructures(uint32_t first_slot, std::span<const AccelerationStructure* const> structures) {
    static_cast<void>(first_slot);
    static_cast<void>(structures);
  }
  // The same in a render pass, for a fragment shader that traces rays (its slots after its storage buffers).
  virtual void SetFragmentAccelerationStructures(uint32_t first_slot, std::span<const AccelerationStructure* const> structures) {
    static_cast<void>(first_slot);
    static_cast<void>(structures);
  }

  // Before every command of this frame, whenever asked: texels into a region of a texture (rows packed: `data` holds
  // the region's rows of texels or blocks one after another), bytes into a buffer.
  virtual void UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) = 0;
  virtual void UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) = 0;
  // Transient memory for this frame; empty when it cannot be had.
  virtual TransientSpan Allocate(uint64_t size, uint64_t alignment = 16) = 0;

  // A GPU timestamp at `index` (below Device::timestamp_capacity), taken once every command recorded before it has
  // finished; anywhere in the frame, in a pass or out. Write a frame's indices from 0 up without gaps. Nothing where the
  // device has no timestamps.
  virtual void WriteTimestamp(uint32_t index) { static_cast<void>(index); }

  // Uniform data of a struct.
  template <typename T>
  void PushUniforms(Stage stage, uint32_t slot, const T& data) {
    PushUniforms(stage, slot, &data, uint32_t(sizeof(T)));
  }
  template <typename T>
  void PushUniformsBoth(uint32_t slot, const T& data) {
    PushUniforms(Stage::kVertex, slot, &data, uint32_t(sizeof(T)));
    PushUniforms(Stage::kFragment, slot, &data, uint32_t(sizeof(T)));
  }

 protected:
  DrawCounts draw_counts_;
};

// ---- The device ----

// The graphics APIs the backends run on. kAuto tries every driver of the build in the fallback order (rhi_backend.h);
// any other asks for that one alone.
enum class Driver : uint8_t {
  kAuto,
  kVulkan,    // SDL GPU
  kD3D12,     // SDL GPU, Windows
  kMetal,     // SDL GPU, Apple's systems
  kOpenGL43,  // OpenGL 4.3 core, or OpenGL ES 3.1 on phones: the compatibility renderer
  kOpenGL33,  // OpenGL 3.3 core, or OpenGL ES 3.0 on phones: the compatibility renderer with features turned off
  kDeko3D,    // deko3d, Switch homebrew
  kCount,
};

// The name --render-driver takes ("auto", "vulkan", "d3d12", "metal", "gl43", "gl33", "deko3d"), and the name the player
// reads ("Vulkan", "Direct3D 12", "Metal", "OpenGL 4.3", "OpenGL 3.3", "deko3d").
const char* DriverName(Driver driver);
const char* DriverTitle(Driver driver);
// The driver a --render-driver name asks for; empty for a name that is none.
std::optional<Driver> ParseDriver(std::string_view name);
// Whether the window must be made for OpenGL (SDL_WINDOW_OPENGL) so a backend the build holds may draw on it with this
// driver asked for. Vulkan and Direct3D draw on such a window as well.
bool WindowNeedsOpenGL(Driver driver);

struct DeviceOptions {
  Driver driver = Driver::kAuto;
  bool validation = false;  // the API's debug and validation layers
  bool vsync = true;
  std::filesystem::path shader_folder;
  // The pipelines made in earlier runs on this PC, and the ones the program ships with (Device::LoadPipelineList); empty
  // for none.
  std::filesystem::path pipeline_list;
  std::filesystem::path pipeline_list_shipped;
  // Ray queries asked for (docs/native_sdl_raytracing.md): enabled where the GPU has them in hardware, which
  // DeviceFeatures::ray_queries then says. Asked only while ray tracing is on, since on Vulkan it raises the instance to
  // Vulkan 1.2; without the ask the device is made as it always is.
  bool ray_queries = false;
};

// What a device can do beyond the floor every backend gives; a pass asks before it uses one (docs/native_rhi.md 7, the
// OpenGL 3.3 tier).
struct DeviceFeatures {
  bool vertex_storage = true;  // storage buffers in the vertex stage (the models' blend shapes)
  bool indirect_draws = true;  // DrawIndirect and DrawIndexedIndirect
  bool compute = true;         // compute passes (the fur physics prepass); not on the OpenGL 3.3 tier
  bool ray_queries = false;    // acceleration structures and compute shaders that trace rays (asked for, DeviceOptions)
};

// What the player is told at the start about the device chosen: nothing, or a warning (the compatibility renderer
// and, on the OpenGL 3.3 tier, everything it does not draw). The caller shows it; the backend writes it.
struct DeviceNotice {
  std::string title;
  std::string text;
  bool empty() const { return text.empty(); }
};

// How Device::Create went: each driver tried, in order, and why each before the one chosen could not be used. When no
// device could be made, `failure` is the message for the player listing them all.
struct DeviceAttempt {
  Driver driver = Driver::kAuto;
  std::string why;  // empty for the driver chosen
};

struct DeviceReport {
  std::vector<DeviceAttempt> attempts;
  std::string failure;
};

// A texture's level read back to the CPU (screenshots, tests). Rows are packed.
struct ReadImage {
  uint32_t width = 0;
  uint32_t height = 0;
  Format format = Format::kUnknown;
  uint32_t row_bytes = 0;
  std::vector<uint8_t> pixels;
};

class PipelineCache;
class ShaderFiles;
struct PipelineListEntry;

class Device {
 public:
  // A device on the surface from the first driver of the fallback order that makes one (rhi_backend.h), or the one
  // options.driver asks for; null (logged, and `report` saying why each failed) when none can be made. The surface must
  // outlive the device.
  static std::unique_ptr<Device> Create(const Surface& surface, const DeviceOptions& options, DeviceReport* report = nullptr);

  virtual ~Device();

  // "SDL GPU on Direct3D 12" and the like, and the adapter.
  virtual std::string api_name() const = 0;
  virtual std::string adapter_name() const = 0;
  Driver driver() const { return driver_; }
  // The shader file this device loads (the extension the build writes: "dxil", "spv", "msl", "430.glsl", "dksh", ...).
  virtual const char* shader_extension() const = 0;
  virtual bool Supports(Format format, TextureType type, uint8_t usage) const = 0;
  const DeviceFeatures& features() const { return features_; }
  const DeviceNotice& notice() const { return notice_; }

  // Threads. OpenGL's context is current on one thread at a time, so the thread about to use the device takes it
  // (AttachThread) once the one before has let it go (DetachThread); the renderer hands it from the thread that made it
  // to its render thread and back. The other backends need neither.
  virtual void AttachThread() {}
  virtual void DetachThread() {}

  virtual TexturePtr CreateTexture(const TextureDesc& desc) = 0;
  virtual BufferPtr CreateBuffer(const BufferDesc& desc) = 0;
  // Where DeviceFeatures::ray_queries says the device has them: an acceleration structure, empty until built; null
  // (logged) when it cannot be made and on every other device.
  virtual AccelerationPtr CreateAccelerationStructure(const AccelerationDesc& desc) {
    static_cast<void>(desc);
    return nullptr;
  }
  // A compactable bottom level's compacted size in bytes, once the frame that built it has finished on the GPU; empty
  // before then and for any other structure.
  virtual std::optional<uint64_t> CompactedSize(const AccelerationStructure* structure) {
    static_cast<void>(structure);
    return std::nullopt;
  }

  // Cached for the device's life: one object per distinct description.
  const Sampler* GetSampler(const SamplerDesc& desc);
  // The entry's compiled shader, made at its first use from the shader folder's files (shader_files.h); null (logged) when it is missing.
  const Shader* GetShader(Stage stage, std::string_view entry);
  // Waits for the pipeline: made on this thread, or by the worker already making it.
  const GraphicsPipeline* GetPipeline(const GraphicsPipelineDesc& desc);
  // Never waits on a backend that makes pipelines on any thread: the pipeline when it is made, else null with *pending
  // set while a pipeline worker makes it (asked for again later, it is there). Null with *pending false is a pipeline
  // that could not be made. While deferral is off (SetPipelineDeferral, for replays and screenshots, so their pictures
  // do not depend on the workers' timing) and on other backends it waits as GetPipeline does, unless `always` asks
  // for a worker anyway (the deferred renderer's warming, which draws forward until its pipelines are made).
  const GraphicsPipeline* RequestPipeline(const GraphicsPipelineDesc& desc, bool* pending, bool always = false);
  // How many times it left a draw without its pipeline so far, for whoever must know a frame has all its draws.
  uint64_t draws_left_out() const { return draws_left_out_; }
  // Any thread: whether RequestPipeline may leave a pipeline to a worker.
  void SetPipelineDeferral(bool on);
  // The time the device's users spent making a pipeline or waiting for a worker's since the last call, and how many
  // they made themselves; and how many the workers have made in all (docs/native_profiling.md).
  struct PipelineWaits {
    double ms = 0.0;
    uint32_t made_here = 0;
    uint32_t made_by_workers = 0;
  };
  PipelineWaits TakePipelineWaits();
  // The pipelines made in earlier runs, read from `file`, and the ones the program ships with, read from `shipped` (made
  // by running the test routes, so even a PC's first run has them), handed to the workers; `file` is the one the
  // pipelines made in this run are added to by SavePipelineList (docs/native_rhi.md, pipeline workers).
  void LoadPipelineList(const std::filesystem::path& file, const std::filesystem::path& shipped = {});
  void SavePipelineList();
  // The compute entry's pipeline, read from the shader folder at its first use; null (logged) when it is missing or the
  // device has no compute (DeviceFeatures::compute).
  const ComputePipeline* GetComputePipeline(std::string_view entry);

  // The frame: its command list (waiting for the frame in flight that last used its slot), the swapchain image to
  // draw the presented picture into (null when there is none: a minimised window), and the submit, which runs the
  // frame's uploads, then its commands, then presents the swapchain image if one was acquired.
  virtual CommandList* BeginFrame() = 0;
  virtual Texture* AcquireSwapchain() = 0;
  virtual void SubmitFrame() = 0;

  // GPU timestamps (docs/native_profiling.md 13): how many a frame may write (CommandList::WriteTimestamp), 0 when the
  // backend has none. Once BeginFrame has waited for the frame in flight that last used its slot, LastTimestamps gives
  // that frame's, in milliseconds after its index 0, one for each index it wrote; false (and empty) when it wrote none
  // or they cannot be read.
  virtual uint32_t timestamp_capacity() const { return 0; }
  virtual bool LastTimestamps(std::vector<double>& milliseconds) {
    milliseconds.clear();
    return false;
  }

  // Any thread: whether presents wait for the display's refresh, from the next frame on.
  virtual void SetVsync(bool vsync) = 0;
  // Between frames: a level and layer of a texture read back, waiting for the GPU.
  virtual std::optional<ReadImage> ReadTexture(const Texture* texture, uint32_t level = 0, uint32_t layer = 0) = 0;
  // Between frames: `size` bytes of a buffer from `offset` read back, waiting for the GPU (checks and tests). Empty where
  // the backend cannot read buffers back.
  virtual std::optional<std::vector<uint8_t>> ReadBuffer(const Buffer* buffer, uint64_t offset, uint64_t size) {
    static_cast<void>(buffer);
    static_cast<void>(offset);
    static_cast<void>(size);
    return std::nullopt;
  }
  virtual void WaitIdle() = 0;
  virtual bool lost() const = 0;

 protected:
  Device(std::filesystem::path shader_folder, Driver driver);

  // Every cached object let go (the pipeline workers stopped first); a backend's destructor calls it while its device
  // still lives.
  void ReleaseCaches();
  // Whether MakePipeline may run on any thread at once (the pipeline workers); a backend tied to one thread says no.
  virtual bool makes_pipelines_on_any_thread() const { return false; }

  virtual Sampler* MakeSampler(const SamplerDesc& desc) = 0;
  virtual Shader* MakeShader(Stage stage, std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) = 0;
  virtual GraphicsPipeline* MakePipeline(const GraphicsPipelineDesc& desc) = 0;
  virtual void DestroySampler(Sampler* sampler) = 0;
  virtual void DestroyShader(Shader* shader) = 0;
  virtual void DestroyPipeline(GraphicsPipeline* pipeline) = 0;
  virtual ComputePipeline* MakeComputePipeline(std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) = 0;
  virtual void DestroyComputePipeline(ComputePipeline* pipeline) = 0;

  DeviceFeatures features_;
  DeviceNotice notice_;

 private:
  friend class PipelineCache;  // calls MakePipeline from its workers

  struct SamplerKey {
    size_t operator()(const SamplerDesc& desc) const;
  };

  // The pipeline cache, made at the first ask for a pipeline.
  PipelineCache& Pipelines();

  Driver driver_ = Driver::kAuto;
  std::unique_ptr<ShaderFiles> shader_files_;
  std::unordered_map<SamplerDesc, Sampler*, SamplerKey> samplers_;
  std::unordered_map<std::string, Shader*> shaders_;
  std::unordered_map<const Shader*, std::string> shader_names_;  // for the pipeline list
  std::unordered_map<std::string, ComputePipeline*> compute_pipelines_;
  // The graphics pipelines and the workers that make them (rhi_pipelines.cpp), and the list file of the pipelines made in
  // earlier runs, with its entries (the ones this run did not make too are kept in it).
  std::unique_ptr<PipelineCache> pipeline_cache_;
  std::filesystem::path pipeline_list_;
  std::vector<PipelineListEntry> pipeline_list_entries_;
  std::atomic<bool> pipeline_deferral_{false};  // SetPipelineDeferral: off until it is set
  uint64_t draws_left_out_ = 0;  // the device's thread
};

}  // namespace detip::native::render::rhi
