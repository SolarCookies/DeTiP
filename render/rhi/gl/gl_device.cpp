// The OpenGL backend of the render hardware interface (rhi.h, docs/native_rhi.md 7): the compatibility renderer for
// graphics cards without Vulkan or Direct3D 12, on OpenGL 4.3 core or, with features turned off, OpenGL 3.3 core
// (gl_context.h has the two tiers).
//
// OpenGL runs each command as it is called, so the command list keeps what the renderer asked for (the pipeline, the
// vertex and index buffers, the textures, storage buffers and uniform data per stage) and hands OpenGL only what
// differs from its own state at each draw. Uploads go to OpenGL at once, which keeps the interface's order: they come
// before every draw recorded after them. The frame's transient memory and uniform data come from a block of frame
// memory per frame slot, persistently mapped where the driver allows (else written with glBufferSubData before the draw
// that reads it), reused once the slot's fence says the GPU is done with it.
//
// The picture. Every vertex shader turns y around (shader_tool.cpp), so a texture drawn into holds its top row first,
// as on Direct3D and Vulkan: viewports, scissors, copies and read backs take the interface's coordinates unchanged, and
// triangle windings swap (gl_convert.h). The swapchain is a texture like the others, turned the right way up when it is
// blitted to the window at the submit. Depth: glClipControl gives Direct3D's 0 to 1 where the driver has it; elsewhere
// the shaders move depth into OpenGL's -1 to 1 themselves.
//
// The context. It is made on the thread that owns the window, and is current on one thread at a time: AttachThread and
// DetachThread hand it over (the renderer gives it to its render thread). Textures and buffers are let go from any
// thread; their names are deleted at the next frame begun on the context's thread.

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <SDL3/SDL_video.h>

#include "render/render_log.h"
#include "render/rhi/gl/gl_context.h"
#include "render/rhi/gl/gl_convert.h"
#include "render/rhi/gl/gl_loader.h"
#include "render/rhi/rhi_backend.h"

namespace detip::native::render::rhi::gl {

namespace {

constexpr uint32_t kFrameSlots = 2;
// GPU timestamps a frame may write (Device::timestamp_capacity), OpenGL 3.3's timer queries.
constexpr uint32_t kTimestampCapacity = 32;
constexpr uint64_t kFrameBlockBytes = 8u << 20;
// Past the end of each frame memory block, never handed out: a uniform block is bound at its size in the program,
// which may be more than the data pushed for it.
constexpr uint64_t kFrameBlockSlack = 64u << 10;
// Texture units: fragment slot n is unit n, vertex slot n unit 16 + n; one more unit for making and filling textures.
constexpr GLuint kVertexUnitBase = 16;
constexpr GLuint kScratchUnit = 32;
constexpr GLuint kUnitCount = 33;
// Uniform block bindings: vertex slot n at n, fragment slot n at 4 + n. Storage buffer bindings: vertex slot n at n,
// fragment slot n at 8 + n (shader_tool.cpp writes them into the GLSL).
constexpr GLuint kFragmentUniformBase = kMaxUniformSlots;
constexpr GLuint kFragmentStorageBase = kMaxStorageSlots;

uint64_t AlignUp(uint64_t value, uint64_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

// Names of OpenGL objects let go and waiting for the next frame begun on the context's thread. Shared with the deleters
// of textures and buffers, so one let go after the device is gone finds it dead and does nothing (the context took
// every name with it).
struct Graveyard {
  std::mutex mutex;
  bool alive = true;
  std::vector<GLuint> textures;
  std::vector<GLuint> buffers;
};

struct GlSampler final : Sampler {
  GLuint id = 0;
};

struct GlShader final : Shader {
  GLuint id = 0;
};

// A linked pair of shaders: the uniform blocks' sizes in it, per stage and slot, as a block is bound at least that
// wide.
struct GlProgram {
  GLuint id = 0;
  std::array<std::array<GLint, kMaxUniformSlots>, 2> block_bytes{};
};

struct GlTexture final : Texture {
  GLuint id = 0;
  GLenum target = GL_TEXTURE_2D;
  TextureFormat format;
};

struct GlBuffer final : Buffer {
  GLuint id = 0;
};

// A linked compute program (the 4.3 tier): its uniform blocks' sizes, as for a graphics program.
struct GlComputePipeline final : ComputePipeline {
  GLuint program = 0;
  std::array<GLint, kMaxUniformSlots> block_bytes{};
};

// A pipeline is a record of its state: the program, the vertex layout (an index into the device's distinct layouts),
// and the fixed function state set at the draws that use it.
struct GlPipeline final : GraphicsPipeline {
  const GlProgram* program = nullptr;
  const GlShader* vertex = nullptr;
  const GlShader* fragment = nullptr;
  uint32_t layout = 0;
  GLenum primitive = GL_TRIANGLES;
  RasterState raster;
  DepthStencilState depth_stencil;
  std::array<BlendTarget, kMaxColourTargets> blend{};
  uint8_t colour_count = 0;
};

struct VertexLayout {
  std::array<VertexAttribute, kMaxVertexAttributes> attributes{};
  uint8_t attribute_count = 0;
  std::array<VertexBufferLayout, kMaxVertexBuffers> buffers{};
  uint8_t buffer_count = 0;

  bool operator==(const VertexLayout&) const = default;
};

GLuint IdOf(const Texture* texture) {
  return texture ? static_cast<const GlTexture*>(texture)->id : 0;
}

GLuint IdOf(const Buffer* buffer) {
  return buffer ? static_cast<const GlBuffer*>(buffer)->id : 0;
}

GLuint IdOf(const Sampler* sampler) {
  return sampler ? static_cast<const GlSampler*>(sampler)->id : 0;
}

// OpenGL errors left by calls before, logged and taken off the queue, so the next check sees only its own.
void LogErrorsBefore(const char* what) {
  for (int i = 0; i < 8; ++i) {
    const GLenum error = glGetError();
    if (error == GL_NO_ERROR) {
      return;
    }
    LogError("gl: error 0x{:X} left by a call before {}", error, what);
  }
}

uint32_t LevelSize(uint32_t size, uint32_t level) {
  return std::max(size >> level, 1u);
}

// The bytes of a level of a compressed format: whole blocks.
GLsizei CompressedBytes(Format format, uint32_t width, uint32_t height) {
  const FormatInfo& info = InfoOf(format);
  return GLsizei((width + info.block_edge - 1) / info.block_edge * ((height + info.block_edge - 1) / info.block_edge) * info.block_bytes);
}

// A render pass's attachments, which name its framebuffer in the cache.
struct FramebufferKey {
  std::array<GLuint, kMaxColourTargets + 1> textures{};  // the colours, then the depth
  std::array<uint16_t, kMaxColourTargets + 1> layers{};
  std::array<uint8_t, kMaxColourTargets + 1> levels{};

  bool operator<(const FramebufferKey& other) const { return std::tie(textures, layers, levels) < std::tie(other.textures, other.layers, other.levels); }
  bool Holds(GLuint texture) const { return std::find(textures.begin(), textures.end(), texture) != textures.end(); }
};

// A block of frame memory: a buffer the GPU reads, and where the CPU writes it: the persistent mapping, or a copy whose
// bytes written since the last draw (from `flushed` to `used`) are handed over before the next one.
struct FrameBlock {
  std::shared_ptr<GlBuffer> buffer;
  uint8_t* mapped = nullptr;
  std::vector<uint8_t> copy;
  uint64_t capacity = 0;
  uint64_t used = 0;
  uint64_t flushed = 0;
  uint8_t* host() { return mapped ? mapped : copy.data(); }
};

// A deque, so a block handed out stays where it is while more are added.
struct FrameSlot {
  GLsync fence = nullptr;
  std::array<GLuint, kTimestampCapacity> timestamps{};  // made at the slot's first timestamp
  uint32_t timestamps_written = 0;
  std::deque<FrameBlock> blocks;
  size_t current = 0;
};

// Uniform data pushed for a stage's slot: where it is in the frame memory.
struct UniformRange {
  GLuint buffer = 0;
  GLintptr offset = 0;
  GLsizeiptr size = 0;
  bool operator==(const UniformRange&) const = default;
};

// The fixed function state as OpenGL holds it, so a pipeline sets only what differs.
struct FixedState {
  bool cull = false;
  GLenum cull_face = GL_BACK;
  GLenum front_face = GL_CCW;
  bool depth_test = false;
  bool depth_write = true;
  GLenum depth_func = GL_LESS;
  bool stencil = false;
  std::array<GLenum, 2> stencil_func{GL_ALWAYS, GL_ALWAYS};
  std::array<GLenum, 2> stencil_fail{GL_KEEP, GL_KEEP};
  std::array<GLenum, 2> stencil_depth_fail{GL_KEEP, GL_KEEP};
  std::array<GLenum, 2> stencil_pass{GL_KEEP, GL_KEEP};
  GLint stencil_reference = 0;
  GLuint stencil_read_mask = 0xFF;
  GLuint stencil_write_mask = 0xFF;
  bool polygon_offset = false;
  float slope_bias = 0.0f;
  float depth_bias = 0.0f;
  std::array<BlendTarget, kMaxColourTargets> blend{};
  uint32_t clip_distances = 0;
};

class GlDevice;

class GlCommandList final : public CommandList {
 public:
  explicit GlCommandList(GlDevice& device) : device_(device) {}

  // OpenGL's state set to what the command list starts from, as the device has just made its context.
  void Reset();
  // A frame begun: nothing asked for yet.
  void BeginFrame();
  // OpenGL's state was changed behind the command list's back: the framebuffer (a blit, a read back), the program in
  // use (a program linked), or bindings of names that were deleted and may come back for new objects.
  void ForgetFramebuffer() { in_pass_ = false; }
  void ForgetProgram() { program_ = UINT32_MAX; }
  void ForgetBindings();

  void BeginRenderPass(const RenderPassDesc& desc) override;
  void EndRenderPass() override { in_pass_ = false; }
  bool in_render_pass() const override { return in_pass_; }
  uint64_t render_pass_serial() const override { return serial_; }

  void SetPipeline(const GraphicsPipeline* pipeline) override {
    if (pipeline) {
      pipeline_ = static_cast<const GlPipeline*>(pipeline);
    }
  }
  void SetViewport(const Viewport& viewport) override;
  void SetScissor(const Rect& rect) override;
  void SetStencilReference(uint8_t reference) override { stencil_reference_ = reference; }
  void SetBlendConstants(const std::array<float, 4>& constants) override;

  void SetVertexBuffers(uint32_t first, std::span<const BufferBinding> buffers) override {
    for (size_t i = 0; i < buffers.size() && first + i < kMaxVertexBuffers; ++i) {
      vertices_[first + i] = buffers[i];
    }
  }

  void SetIndexBuffer(const BufferBinding& buffer, IndexFormat format) override {
    indices_ = buffer;
    index_format_ = format;
  }

  void SetTextures(Stage stage, uint32_t first_slot, std::span<const TextureBinding> textures) override {
    if (stage == Stage::kCompute) {
      return;  // compute work reads no textures yet
    }
    for (size_t i = 0; i < textures.size() && first_slot + i < kMaxTextureSlots; ++i) {
      textures_[size_t(stage)][first_slot + i] = textures[i];
    }
  }

  void SetStorageBuffers(Stage stage, uint32_t first_slot, std::span<const Buffer* const> buffers) override {
    auto& slots = stage == Stage::kCompute ? compute_storage_ : storage_[size_t(stage)];
    for (size_t i = 0; i < buffers.size() && first_slot + i < kMaxStorageSlots; ++i) {
      slots[first_slot + i] = buffers[i];
    }
  }

  void PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) override;
  void Draw(uint32_t vertex_count, uint32_t first_vertex, uint32_t instance_count) override;
  void DrawIndexed(uint32_t index_count, uint32_t first_index, int32_t vertex_offset, uint32_t instance_count) override;
  void DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override;
  void DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) override;
  void CopyTexture(const TextureRegion& to, const TextureRegion& from) override;
  void UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) override;
  void UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) override;
  TransientSpan Allocate(uint64_t size, uint64_t alignment) override;
  void WriteTimestamp(uint32_t index) override;

  void BeginComputePass(std::span<const Buffer* const> written) override;
  void EndComputePass() override { written_count_ = 0; }
  void SetComputePipeline(const ComputePipeline* pipeline) override { compute_pipeline_ = static_cast<const GlComputePipeline*>(pipeline); }
  void Dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) override;

  // Binds a texture on the scratch unit, to make or fill it.
  void BindScratch(const GlTexture& texture);
  // Sets the scissor test off (blits and clears are cut by it), and back on.
  void SetScissorTest(bool on);

 private:
  // Before a draw: OpenGL given everything the draw reads that differs from what it holds. False when there is no
  // pipeline to draw with.
  bool Prepare();
  void ApplyFixed(const GlPipeline& pipeline);
  void ApplyVertexInput(const GlPipeline& pipeline);
  void ApplyTextures(const GlPipeline& pipeline);
  void ApplyBuffers(const GlPipeline& pipeline);
  void SetColourMask(uint32_t target, uint8_t mask);
  void SetDepthWrite(bool write);
  void SetStencilWriteMask(GLuint mask);
  void ActiveUnit(GLuint unit);

  GlDevice& device_;
  bool in_pass_ = false;
  uint64_t serial_ = 0;
  uint32_t pass_width_ = 0;
  uint32_t pass_height_ = 0;

  // What the renderer asked for.
  const GlPipeline* pipeline_ = nullptr;
  std::array<BufferBinding, kMaxVertexBuffers> vertices_{};
  BufferBinding indices_;
  IndexFormat index_format_ = IndexFormat::k16;
  std::array<std::array<TextureBinding, kMaxTextureSlots>, 2> textures_{};
  std::array<std::array<const Buffer*, kMaxStorageSlots>, 2> storage_{};
  std::array<std::array<UniformRange, kMaxUniformSlots>, 2> uniforms_{};
  uint8_t stencil_reference_ = 0;
  // The compute pass's: its written buffers, its program, read only storage buffers and uniform data.
  std::array<const Buffer*, kMaxStorageSlots> written_{};
  uint32_t written_count_ = 0;
  const GlComputePipeline* compute_pipeline_ = nullptr;
  std::array<const Buffer*, kMaxStorageSlots> compute_storage_{};
  std::array<UniformRange, kMaxUniformSlots> compute_uniforms_{};

  // What OpenGL holds.
  GLuint program_ = 0;
  FixedState fixed_;
  std::array<uint8_t, kMaxColourTargets> colour_masks_{};
  bool scissor_test_ = false;
  GLuint active_unit_ = 0;
  std::array<GLuint, kUnitCount> unit_textures_{};
  std::array<GLuint, kUnitCount> unit_samplers_{};
  std::array<UniformRange, kMaxUniformSlots * 2> uniform_points_{};
  std::array<GLuint, kMaxStorageSlots * 2> storage_points_{};
  GLuint element_buffer_ = 0;
  uint32_t layout_ = UINT32_MAX;  // the vertex layout the attributes are set for
  uint32_t enabled_attributes_ = 0;
  // The vertex buffers bound (the 4.3 tier) or the attribute pointers point into (the 3.3 tier), and their strides.
  std::array<GLuint, kMaxVertexBuffers> bound_vertices_{};
  std::array<uint64_t, kMaxVertexBuffers> bound_offsets_{};
  std::array<GLsizei, kMaxVertexBuffers> bound_strides_{};
  bool pointers_valid_ = false;  // the 3.3 tier's attribute pointers match layout_ and the bound vertices
};

class GlDevice final : public Device {
 public:
  GlDevice(const Surface& surface, const DeviceOptions& options, Driver driver) : Device(options.shader_folder, driver), surface_(surface), commands_(*this) {}

  ~GlDevice() override {
    if (!made_) {
      return;
    }
    context_.MakeCurrent();
    glFinish();
    for (FrameSlot& slot : slots_) {
      if (slot.fence) {
        glDeleteSync(slot.fence);
      }
      if (slot.timestamps[0]) {
        glDeleteQueries(GLsizei(kTimestampCapacity), slot.timestamps.data());
      }
      for (FrameBlock& block : slot.blocks) {
        Unmap(block);
      }
    }
    slots_ = {};
    swapchain_.reset();
    ReleaseCaches();
    for (auto& [shaders, program] : programs_) {
      glDeleteProgram(program->id);
    }
    programs_.clear();
    BuryTheDead();
    {
      std::lock_guard lock(graveyard_->mutex);
      graveyard_->alive = false;
    }
    for (auto& [key, framebuffer] : framebuffers_) {
      glDeleteFramebuffers(1, &framebuffer);
    }
    glDeleteFramebuffers(1, &copy_framebuffers_[0]);
    glDeleteFramebuffers(1, &copy_framebuffers_[1]);
    glDeleteVertexArrays(1, &vertex_array_);
    context_.Destroy();
  }

  bool Create(const DeviceOptions& options, std::string* why) {
    window_ = static_cast<SDL_Window*>(surface_.NativeHandle().sdl_window);
    if (!window_) {
      *why = "the surface has no SDL window";
      return false;
    }
    if (!context_.Create(window_, driver(), options.validation, why)) {
      return false;
    }
    made_ = true;
    validation_ = options.validation;
    const Capabilities& caps = context_.caps();
    features_.vertex_storage = caps.vertex_storage;
    features_.indirect_draws = caps.core43;
    features_.compute = caps.core43;
    notice_ = context_.Notice(driver(), options.driver != Driver::kAuto);
    shader_extension_ = caps.core43 ? "430.glsl" : "330.glsl";

    glGenVertexArrays(1, &vertex_array_);
    glBindVertexArray(vertex_array_);
    glGenFramebuffers(2, copy_framebuffers_.data());
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);  // as Direct3D and Vulkan filter across a cube's faces
    glDisable(GL_DITHER);
    if (caps.clip_control) {
      glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    }
    commands_.Reset();
    vsync_.store(options.vsync, std::memory_order_relaxed);
    context_.SetSwapInterval(options.vsync);
    swap_interval_vsync_ = options.vsync;
    return true;
  }

  std::string api_name() const override { return std::string(DriverTitle(driver())) + " (" + context_.caps().version + ")"; }
  std::string adapter_name() const override { return context_.caps().renderer; }
  const char* shader_extension() const override { return shader_extension_; }

  bool Supports(Format format, TextureType type, uint8_t usage) const override {
    const TextureFormat gl = ToGl(format);
    if (gl.internal == 0 || (usage & (kUsageStorageRead | kUsageStorageWrite))) {
      return false;
    }
    if (!gl.compressed) {
      return true;
    }
    if ((usage & (kUsageColourTarget | kUsageDepthTarget)) || type == TextureType::k3D) {
      return false;
    }
    const Capabilities& caps = context_.caps();
    switch (format) {
      case Format::kBC1:
      case Format::kBC2:
      case Format::kBC3: return caps.s3tc;
      case Format::kBC7: return caps.bptc;
      case Format::kASTC4x4: return caps.astc;
      default: return true;  // BC4 and BC5 (RGTC) are core
    }
  }

  TexturePtr CreateTexture(const TextureDesc& desc) override {
    LogErrorsBefore("making a texture");
    const TextureFormat format = ToGl(desc.format);
    if (format.internal == 0) {
      LogError("gl: a {} texture ({}) has no OpenGL format", InfoOf(desc.format).name, desc.name);
      return nullptr;
    }
    std::shared_ptr<GlTexture> texture = Adopt(new GlTexture);
    texture->desc = desc;
    texture->desc.levels = std::max(desc.levels, 1u);
    texture->target = TargetOf(desc.type);
    texture->format = format;
    glGenTextures(1, &texture->id);
    commands_.BindScratch(*texture);
    const GLenum target = texture->target;
    const GLsizei levels = GLsizei(texture->desc.levels);
    const GLsizei layers = GLsizei(std::max(desc.depth_or_layers, 1u));
    if (context_.caps().core43) {
      if (desc.type == TextureType::k2DArray || desc.type == TextureType::k3D) {
        glTexStorage3D(target, levels, format.internal, GLsizei(desc.width), GLsizei(desc.height), layers);
      } else {
        glTexStorage2D(target, levels, format.internal, GLsizei(desc.width), GLsizei(desc.height));
      }
    } else {
      for (GLsizei level = 0; level < levels; ++level) {
        const GLsizei width = GLsizei(LevelSize(desc.width, uint32_t(level)));
        const GLsizei height = GLsizei(LevelSize(desc.height, uint32_t(level)));
        const GLsizei depth = desc.type == TextureType::k3D ? GLsizei(LevelSize(uint32_t(layers), uint32_t(level))) : layers;
        if (desc.type == TextureType::k2DArray || desc.type == TextureType::k3D) {
          if (format.compressed) {
            glCompressedTexImage3D(target, level, format.internal, width, height, depth, 0, CompressedBytes(desc.format, uint32_t(width), uint32_t(height)) * depth, nullptr);
          } else {
            glTexImage3D(target, level, GLint(format.internal), width, height, depth, 0, format.format, format.type, nullptr);
          }
          continue;
        }
        const uint32_t faces = desc.type == TextureType::kCube ? 6 : 1;
        for (uint32_t face = 0; face < faces; ++face) {
          const GLenum image = desc.type == TextureType::kCube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : GL_TEXTURE_2D;
          if (format.compressed) {
            glCompressedTexImage2D(image, level, format.internal, width, height, 0, CompressedBytes(desc.format, uint32_t(width), uint32_t(height)), nullptr);
          } else {
            glTexImage2D(image, level, GLint(format.internal), width, height, 0, format.format, format.type, nullptr);
          }
        }
      }
    }
    glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, levels - 1);
    Label(GL_TEXTURE, texture->id, desc.name);
    if (const GLenum error = glGetError(); error != GL_NO_ERROR) {
      LogError("gl: a {}x{} {} texture ({}) could not be made: error 0x{:X}", desc.width, desc.height, InfoOf(desc.format).name, desc.name, error);
      return nullptr;
    }
    return texture;
  }

  BufferPtr CreateBuffer(const BufferDesc& desc) override {
    LogErrorsBefore("making a buffer");
    std::shared_ptr<GlBuffer> buffer = MakeBuffer(desc);
    glBufferData(GL_COPY_WRITE_BUFFER, GLsizeiptr(desc.size), nullptr, GL_STATIC_DRAW);
    if (const GLenum error = glGetError(); error != GL_NO_ERROR) {
      LogError("gl: a {} byte buffer ({}) could not be made: error 0x{:X}", desc.size, desc.name, error);
      return nullptr;
    }
    return buffer;
  }

  CommandList* BeginFrame() override {
    BuryTheDead();
    FrameSlot& slot = slots_[slot_index_];
    if (slot.fence) {
      // The GPU done with the frame that last used this slot's memory.
      while (glClientWaitSync(slot.fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ull) == GL_TIMEOUT_EXPIRED) {
      }
      glDeleteSync(slot.fence);
      slot.fence = nullptr;
    }
    ReadTimestamps(slot);
    for (FrameBlock& block : slot.blocks) {
      block.used = 0;
      block.flushed = 0;
    }
    slot.current = 0;
    commands_.BeginFrame();
    const bool vsync = vsync_.load(std::memory_order_relaxed);
    if (vsync != swap_interval_vsync_) {
      context_.SetSwapInterval(vsync);
      swap_interval_vsync_ = vsync;
    }
    acquired_ = false;
    return &commands_;
  }

  Texture* AcquireSwapchain() override {
    commands_.EndRenderPass();
    const SurfaceSize size = surface_.PixelSize();
    if (size.empty()) {
      return nullptr;  // minimised
    }
    if (!swapchain_ || swapchain_->desc.width != size.width || swapchain_->desc.height != size.height) {
      TextureDesc desc;
      desc.format = Format::kRGBA8;
      desc.width = size.width;
      desc.height = size.height;
      desc.usage = kUsageColourTarget | kUsageSampled;
      desc.name = "swapchain";
      swapchain_ = std::static_pointer_cast<GlTexture>(CreateTexture(desc));
    }
    acquired_ = swapchain_ != nullptr;
    return swapchain_.get();
  }

  void SubmitFrame() override {
    commands_.EndRenderPass();
    if (acquired_) {
      // The swapchain texture, top row first, onto the window, whose first row is its bottom one.
      RenderPassDesc pass;
      pass.colour_count = 1;
      pass.colours[0].texture = swapchain_.get();
      const GLuint framebuffer = Framebuffer(pass);
      const GLint width = GLint(swapchain_->desc.width), height = GLint(swapchain_->desc.height);
      commands_.SetScissorTest(false);
      glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glBlitFramebuffer(0, 0, width, height, 0, height, width, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
      commands_.ForgetFramebuffer();
      context_.Swap();
      acquired_ = false;
    }
    FrameSlot& slot = slots_[slot_index_];
    slot.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    glFlush();
    slot_index_ = (slot_index_ + 1) % kFrameSlots;
  }

  void SetVsync(bool vsync) override { vsync_.store(vsync, std::memory_order_relaxed); }

  uint32_t timestamp_capacity() const override { return kTimestampCapacity; }
  bool LastTimestamps(std::vector<double>& milliseconds) override {
    milliseconds = last_timestamps_;
    return !milliseconds.empty();
  }

  // The open frame's timestamp at `index`, its slot's queries made at their first use.
  void Timestamp(uint32_t index) {
    FrameSlot& slot = slots_[slot_index_];
    if (index >= kTimestampCapacity) {
      return;
    }
    if (!slot.timestamps[0]) {
      glGenQueries(GLsizei(kTimestampCapacity), slot.timestamps.data());
    }
    glQueryCounter(slot.timestamps[index], GL_TIMESTAMP);
    slot.timestamps_written = std::max(slot.timestamps_written, index + 1);
  }

  std::optional<ReadImage> ReadTexture(const Texture* texture, uint32_t level, uint32_t layer) override {
    const FormatInfo& info = texture ? InfoOf(texture->desc.format) : InfoOf(Format::kUnknown);
    if (!texture || info.block_edge != 1 || info.depth || level >= texture->desc.levels) {
      LogError("gl: cannot read back {} (level {}, layer {})", texture ? texture->desc.name : "nothing", level, layer);
      return std::nullopt;
    }
    const auto* source = static_cast<const GlTexture*>(texture);
    ReadImage image;
    image.width = LevelSize(texture->desc.width, level);
    image.height = LevelSize(texture->desc.height, level);
    image.format = texture->desc.format;
    image.row_bytes = image.width * info.block_bytes;
    image.pixels.resize(size_t(image.row_bytes) * image.height);
    commands_.EndRenderPass();
    LogErrorsBefore("a read back");
    // The rows come back first row first, which is the top one (the file's comment, The picture).
    glBindFramebuffer(GL_READ_FRAMEBUFFER, copy_framebuffers_[0]);
    Attach(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, *source, layer, level);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, GLsizei(image.width), GLsizei(image.height), source->format.format, source->format.type, image.pixels.data());
    Detach(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0);
    commands_.ForgetFramebuffer();
    if (const GLenum error = glGetError(); error != GL_NO_ERROR) {
      LogError("gl: reading back {} failed: error 0x{:X}", texture->desc.name, error);
      return std::nullopt;
    }
    return image;
  }

  void WaitIdle() override { glFinish(); }
  bool lost() const override { return false; }

  void AttachThread() override { context_.MakeCurrent(); }

  void DetachThread() override {
    glFlush();
    context_.ReleaseCurrent();
  }

  // For the command list.

  const Capabilities& caps() const { return context_.caps(); }

  // The framebuffer of a render pass's attachments, made the first time they are seen.
  GLuint Framebuffer(const RenderPassDesc& desc) {
    FramebufferKey key;
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      key.textures[i] = IdOf(desc.colours[i].texture);
      key.layers[i] = uint16_t(desc.colours[i].layer);
      key.levels[i] = uint8_t(desc.colours[i].level);
    }
    key.textures[kMaxColourTargets] = IdOf(desc.depth.texture);
    if (const auto it = framebuffers_.find(key); it != framebuffers_.end()) {
      return it->second;
    }
    GLuint framebuffer = 0;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    std::array<GLenum, kMaxColourTargets> buffers{};
    for (uint32_t i = 0; i < desc.colour_count; ++i) {
      const ColourAttachment& colour = desc.colours[i];
      if (colour.texture) {
        Attach(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, *static_cast<const GlTexture*>(colour.texture), colour.layer, colour.level);
        buffers[i] = GL_COLOR_ATTACHMENT0 + i;
      }
    }
    if (desc.colour_count) {
      glDrawBuffers(GLsizei(desc.colour_count), buffers.data());
    } else {
      const GLenum none = GL_NONE;
      glDrawBuffers(1, &none);
      glReadBuffer(GL_NONE);
    }
    if (desc.depth.texture) {
      const auto& depth = *static_cast<const GlTexture*>(desc.depth.texture);
      Attach(GL_FRAMEBUFFER, InfoOf(depth.desc.format).stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, depth, 0, 0);
    }
    if (const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER); status != GL_FRAMEBUFFER_COMPLETE) {
      LogError("gl: a render pass's framebuffer is incomplete: 0x{:X} ({})", status, desc.colour_count ? desc.colours[0].texture->desc.name : desc.depth.texture->desc.name);
    }
    framebuffers_.emplace(key, framebuffer);
    return framebuffer;
  }

  // The two framebuffers of a copy by blit (the 3.3 tier): `from` read, `to` drawn.
  void BindCopyFramebuffers(const TextureRegion& to, const TextureRegion& from, GLbitfield* mask) {
    const auto& source = *static_cast<const GlTexture*>(from.texture);
    const auto& destination = *static_cast<const GlTexture*>(to.texture);
    const FormatInfo& info = InfoOf(source.desc.format);
    const GLenum attachment = info.depth ? (info.stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT) : GL_COLOR_ATTACHMENT0;
    *mask = info.depth ? (GL_DEPTH_BUFFER_BIT | (info.stencil ? GL_STENCIL_BUFFER_BIT : 0)) : GL_COLOR_BUFFER_BIT;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, copy_framebuffers_[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, copy_framebuffers_[1]);
    Attach(GL_READ_FRAMEBUFFER, attachment, source, from.layer, from.level);
    Attach(GL_DRAW_FRAMEBUFFER, attachment, destination, to.layer, to.level);
    if (!info.depth) {
      glReadBuffer(GL_COLOR_ATTACHMENT0);
      const GLenum draw = GL_COLOR_ATTACHMENT0;
      glDrawBuffers(1, &draw);
    }
  }

  void UnbindCopyFramebuffers(const TextureRegion& from) {
    const FormatInfo& info = InfoOf(from.texture->desc.format);
    const GLenum attachment = info.depth ? (info.stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT) : GL_COLOR_ATTACHMENT0;
    Detach(GL_READ_FRAMEBUFFER, attachment);
    Detach(GL_DRAW_FRAMEBUFFER, attachment);
  }

  // `size` bytes of this frame's memory at `alignment`: the block and the offset.
  FrameBlock* AllocateFrame(uint64_t size, uint64_t alignment, uint64_t* offset) {
    FrameSlot& slot = slots_[slot_index_];
    for (; slot.current < slot.blocks.size(); ++slot.current) {
      FrameBlock& block = slot.blocks[slot.current];
      const uint64_t at = AlignUp(block.used, alignment);
      if (at + size <= block.capacity) {
        block.used = at + size;
        *offset = at;
        return &block;
      }
    }
    FrameBlock& block = slot.blocks.emplace_back();
    if (!MakeFrameBlock(block, std::max(kFrameBlockBytes, AlignUp(size, 256)))) {
      slot.blocks.pop_back();
      return nullptr;
    }
    block.used = size;
    *offset = 0;
    slot.current = slot.blocks.size() - 1;
    return &block;
  }

  bool persistent() const { return context_.caps().persistent_mapping; }

  // Without a persistent mapping: the frame memory written since the last draw handed over with one glBufferSubData a
  // block (uniform data and transient vertices together), so a draw costs one copy however much it pushed. (A mapping
  // per draw, even unsynchronised, makes a threaded driver wait for its own thread each time: slower still.)
  void FlushFrame() {
    for (FrameBlock& block : slots_[slot_index_].blocks) {
      if (block.mapped || block.flushed >= block.used) {
        continue;
      }
      glBindBuffer(GL_COPY_WRITE_BUFFER, block.buffer->id);
      glBufferSubData(GL_COPY_WRITE_BUFFER, GLintptr(block.flushed), GLsizeiptr(block.used - block.flushed), block.copy.data() + block.flushed);
      block.flushed = block.used;
    }
  }

 protected:
  Sampler* MakeSampler(const SamplerDesc& desc) override {
    auto* sampler = new GlSampler;
    glGenSamplers(1, &sampler->id);
    const GLuint id = sampler->id;
    glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GLint(MinFilterOf(desc)));
    glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, desc.mag == Filter::kLinear ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GLint(ToGl(desc.u)));
    glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GLint(ToGl(desc.v)));
    glSamplerParameteri(id, GL_TEXTURE_WRAP_R, GLint(ToGl(desc.w)));
    glSamplerParameterf(id, GL_TEXTURE_MIN_LOD, 0.0f);
    glSamplerParameterf(id, GL_TEXTURE_MAX_LOD, 1000.0f);
    const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    const float transparent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    glSamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, desc.white_border ? white : transparent);
    return sampler;
  }

  Shader* MakeShader(Stage stage, std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    std::string source(reinterpret_cast<const char*>(code.data()), code.size());
    constexpr std::string_view kUnavailable = "// unavailable:";
    if (source.starts_with(kUnavailable)) {
      LogError("gl: shader {} is not in this tier's GLSL: {}", entry, std::string_view(source).substr(kUnavailable.size() + 1, source.find('\n') - kUnavailable.size() - 1));
      return nullptr;
    }
    // Defines after the #version line: glClipControl takes the place of the shaders' depth fixup.
    if (caps().clip_control) {
      const size_t line_end = source.find('\n');
      source.insert(line_end == std::string::npos ? source.size() : line_end + 1, "#define DETIP_CLIP_CONTROL\n");
    }
    const GLuint id = glCreateShader(stage == Stage::kVertex ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
    const char* text = source.c_str();
    glShaderSource(id, 1, &text, nullptr);
    glCompileShader(id);
    GLint compiled = GL_FALSE;
    glGetShaderiv(id, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
      LogError("gl: shader {} does not compile: {}", entry, ShaderLog(id));
      glDeleteShader(id);
      return nullptr;
    }
    Label(GL_SHADER, id, std::string(entry));
    auto* shader = new GlShader;
    shader->stage = stage;
    shader->resources = resources;
    shader->id = id;
    return shader;
  }

  GraphicsPipeline* MakePipeline(const GraphicsPipelineDesc& desc) override {
    const auto* vertex = static_cast<const GlShader*>(desc.vertex);
    const auto* fragment = static_cast<const GlShader*>(desc.fragment);
    const GlProgram* program = Program(vertex, fragment);
    if (!program) {
      return nullptr;
    }
    VertexLayout layout;
    layout.attributes = desc.attributes;
    layout.attribute_count = desc.attribute_count;
    layout.buffers = desc.buffers;
    layout.buffer_count = desc.buffer_count;
    auto* pipeline = new GlPipeline;
    pipeline->program = program;
    pipeline->vertex = vertex;
    pipeline->fragment = fragment;
    pipeline->layout = LayoutIndex(layout);
    pipeline->primitive = ToGl(desc.primitive);
    pipeline->raster = desc.raster;
    pipeline->depth_stencil = desc.depth_stencil;
    pipeline->blend = desc.blend;
    pipeline->colour_count = desc.colour_count;
    return pipeline;
  }

  void DestroySampler(Sampler* sampler) override {
    glDeleteSamplers(1, &static_cast<GlSampler*>(sampler)->id);
    delete static_cast<GlSampler*>(sampler);
  }

  void DestroyShader(Shader* shader) override {
    glDeleteShader(static_cast<GlShader*>(shader)->id);
    delete static_cast<GlShader*>(shader);
  }

  void DestroyPipeline(GraphicsPipeline* pipeline) override { delete static_cast<GlPipeline*>(pipeline); }

  // A compute shader's GLSL compiled and linked into a program of its own (the 4.3 tier), its uniform blocks bound by
  // the names shader_tool.cpp gave them (detip_cs_b<n>) to the vertex stage's binding points.
  ComputePipeline* MakeComputePipeline(std::string_view entry, std::span<const uint8_t> code, const ShaderResources& resources) override {
    if (!caps().core43) {
      return nullptr;
    }
    const std::string source(reinterpret_cast<const char*>(code.data()), code.size());
    constexpr std::string_view kUnavailable = "// unavailable:";
    if (source.starts_with(kUnavailable)) {
      LogError("gl: compute shader {} is not in this tier's GLSL", entry);
      return nullptr;
    }
    const GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
      LogError("gl: compute shader {} does not compile: {}", entry, ShaderLog(shader));
      glDeleteShader(shader);
      return nullptr;
    }
    const GLuint program = glCreateProgram();
    glAttachShader(program, shader);
    glLinkProgram(program);
    glDetachShader(program, shader);
    glDeleteShader(shader);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
      LogError("gl: compute program {} does not link", entry);
      glDeleteProgram(program);
      return nullptr;
    }
    auto* pipeline = new GlComputePipeline;
    pipeline->resources = resources;
    pipeline->program = program;
    for (uint32_t slot = 0; slot < kMaxUniformSlots; ++slot) {
      const GLuint block = glGetUniformBlockIndex(program, ("detip_cs_b" + std::to_string(slot)).c_str());
      if (block != GL_INVALID_INDEX) {
        glUniformBlockBinding(program, block, slot);
        glGetActiveUniformBlockiv(program, block, GL_UNIFORM_BLOCK_DATA_SIZE, &pipeline->block_bytes[slot]);
      }
    }
    Label(GL_PROGRAM, program, std::string(entry));
    commands_.ForgetProgram();
    return pipeline;
  }

  void DestroyComputePipeline(ComputePipeline* pipeline) override {
    glDeleteProgram(static_cast<GlComputePipeline*>(pipeline)->program);
    delete static_cast<GlComputePipeline*>(pipeline);
  }

 public:
  const VertexLayout& layout(uint32_t index) const { return layouts_[index]; }

 private:
  // A texture or buffer of this device, whose name goes to the graveyard when the last holder lets it go.
  template <typename T>
  std::shared_ptr<T> Adopt(T* object) {
    std::shared_ptr<Graveyard> graveyard = graveyard_;
    return std::shared_ptr<T>(object, [graveyard](T* dead) {
      {
        std::lock_guard lock(graveyard->mutex);
        if (graveyard->alive && dead->id) {
          if constexpr (std::is_same_v<T, GlTexture>) {
            graveyard->textures.push_back(dead->id);
          } else {
            graveyard->buffers.push_back(dead->id);
          }
        }
      }
      delete dead;
    });
  }

  // The names let go since the last frame deleted, and the framebuffers that held a texture among them.
  // The slot's last frame's timestamps, its fence waited for, kept for LastTimestamps.
  void ReadTimestamps(FrameSlot& slot) {
    last_timestamps_.clear();
    const uint32_t written = std::exchange(slot.timestamps_written, 0);
    GLuint64 first = 0;
    for (uint32_t i = 0; i < written; ++i) {
      GLuint64 nanoseconds = 0;
      glGetQueryObjectui64v(slot.timestamps[i], GL_QUERY_RESULT, &nanoseconds);
      if (i == 0) {
        first = nanoseconds;
      }
      last_timestamps_.push_back(nanoseconds >= first ? double(nanoseconds - first) / 1e6 : 0.0);
    }
  }

  void BuryTheDead() {
    std::vector<GLuint> textures, buffers;
    {
      std::lock_guard lock(graveyard_->mutex);
      textures.swap(graveyard_->textures);
      buffers.swap(graveyard_->buffers);
    }
    if (!textures.empty()) {
      for (auto it = framebuffers_.begin(); it != framebuffers_.end();) {
        if (std::any_of(textures.begin(), textures.end(), [&](GLuint texture) { return it->first.Holds(texture); })) {
          glDeleteFramebuffers(1, &it->second);
          it = framebuffers_.erase(it);
        } else {
          ++it;
        }
      }
      glDeleteTextures(GLsizei(textures.size()), textures.data());
    }
    if (!buffers.empty()) {
      glDeleteBuffers(GLsizei(buffers.size()), buffers.data());
    }
    if (!textures.empty() || !buffers.empty()) {
      commands_.ForgetBindings();  // a unit or binding point may have held one; its name may come back for another
    }
  }

  std::shared_ptr<GlBuffer> MakeBuffer(const BufferDesc& desc) {
    std::shared_ptr<GlBuffer> buffer = Adopt(new GlBuffer);
    buffer->desc = desc;
    glGenBuffers(1, &buffer->id);
    glBindBuffer(GL_COPY_WRITE_BUFFER, buffer->id);
    Label(GL_BUFFER, buffer->id, desc.name);
    return buffer;
  }

  bool MakeFrameBlock(FrameBlock& block, uint64_t capacity) {
    block.capacity = capacity;
    block.buffer = MakeBuffer({capacity + kFrameBlockSlack, kUsageVertex | kUsageIndex, "frame memory"});
    const GLsizeiptr bytes = GLsizeiptr(capacity + kFrameBlockSlack);
    if (persistent()) {
      const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
      glBufferStorage(GL_COPY_WRITE_BUFFER, bytes, nullptr, flags);
      block.mapped = static_cast<uint8_t*>(glMapBufferRange(GL_COPY_WRITE_BUFFER, 0, bytes, flags));
      if (!block.mapped) {
        LogError("gl: frame memory could not be mapped: error 0x{:X}", glGetError());
        return false;
      }
    } else {
      glBufferData(GL_COPY_WRITE_BUFFER, bytes, nullptr, GL_DYNAMIC_DRAW);
      block.copy.resize(size_t(capacity));
    }
    return true;
  }

  void Unmap(FrameBlock& block) {
    if (block.mapped) {
      glBindBuffer(GL_COPY_WRITE_BUFFER, block.buffer->id);
      glUnmapBuffer(GL_COPY_WRITE_BUFFER);
      block.mapped = nullptr;
    }
  }

  // Attaches a level and layer of a texture to the bound framebuffer.
  static void Attach(GLenum framebuffer, GLenum attachment, const GlTexture& texture, uint32_t layer, uint32_t level) {
    switch (texture.desc.type) {
      case TextureType::k2D: glFramebufferTexture2D(framebuffer, attachment, GL_TEXTURE_2D, texture.id, GLint(level)); break;
      case TextureType::kCube: glFramebufferTexture2D(framebuffer, attachment, GL_TEXTURE_CUBE_MAP_POSITIVE_X + layer, texture.id, GLint(level)); break;
      case TextureType::k2DArray:
      case TextureType::k3D: glFramebufferTextureLayer(framebuffer, attachment, texture.id, GLint(level), GLint(layer)); break;
    }
  }

  static void Detach(GLenum framebuffer, GLenum attachment) { glFramebufferTexture2D(framebuffer, attachment, GL_TEXTURE_2D, 0, 0); }

  // The program linking two shaders, made the first time the pair is seen: its textures given their units and its
  // uniform blocks their bindings by the names shader_tool.cpp gave them.
  const GlProgram* Program(const GlShader* vertex, const GlShader* fragment) {
    const auto key = std::make_pair(vertex, fragment);
    if (const auto it = programs_.find(key); it != programs_.end()) {
      return it->second.get();
    }
    const GLuint id = glCreateProgram();
    glAttachShader(id, vertex->id);
    glAttachShader(id, fragment->id);
    glLinkProgram(id);
    glDetachShader(id, vertex->id);
    glDetachShader(id, fragment->id);
    GLint linked = GL_FALSE;
    glGetProgramiv(id, GL_LINK_STATUS, &linked);
    if (!linked) {
      GLint length = 0;
      glGetProgramiv(id, GL_INFO_LOG_LENGTH, &length);
      std::string log(size_t(std::max(length, 1)), '\0');
      glGetProgramInfoLog(id, length, nullptr, log.data());
      LogError("gl: a program does not link: {}", log.c_str());
      glDeleteProgram(id);
      return nullptr;
    }
    auto program = std::make_unique<GlProgram>();
    program->id = id;
    glUseProgram(id);
    for (uint32_t s = 0; s < 2; ++s) {
      const char* prefix = s == 0 ? "detip_vs_" : "detip_fs_";
      for (uint32_t slot = 0; slot < kMaxTextureSlots; ++slot) {
        const GLint location = glGetUniformLocation(id, (prefix + std::string("t") + std::to_string(slot)).c_str());
        if (location >= 0) {
          glUniform1i(location, GLint(s == 0 ? kVertexUnitBase + slot : slot));
        }
      }
      for (uint32_t slot = 0; slot < kMaxUniformSlots; ++slot) {
        const GLuint block = glGetUniformBlockIndex(id, (prefix + std::string("b") + std::to_string(slot)).c_str());
        if (block != GL_INVALID_INDEX) {
          glUniformBlockBinding(id, block, s == 0 ? slot : kFragmentUniformBase + slot);
          glGetActiveUniformBlockiv(id, block, GL_UNIFORM_BLOCK_DATA_SIZE, &program->block_bytes[s][slot]);
        }
      }
    }
    commands_.ForgetProgram();
    const GlProgram* made = program.get();
    programs_.emplace(key, std::move(program));
    return made;
  }

  uint32_t LayoutIndex(const VertexLayout& layout) {
    for (uint32_t i = 0; i < layouts_.size(); ++i) {
      if (layouts_[i] == layout) {
        return i;
      }
    }
    layouts_.push_back(layout);
    return uint32_t(layouts_.size() - 1);
  }

  void Label(GLenum kind, GLuint id, const std::string& name) {
    if (validation_ && glObjectLabel && caps().debug_output && !name.empty()) {
      glObjectLabel(kind, id, GLsizei(name.size()), name.c_str());
    }
  }

  static std::string ShaderLog(GLuint shader) {
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::string log(size_t(std::max(length, 1)), '\0');
    glGetShaderInfoLog(shader, length, nullptr, log.data());
    return log.c_str();
  }

  const Surface& surface_;
  SDL_Window* window_ = nullptr;
  Context context_;
  bool made_ = false;
  bool validation_ = false;
  const char* shader_extension_ = "";
  std::atomic<bool> vsync_{true};
  bool swap_interval_vsync_ = true;
  GlCommandList commands_;
  std::shared_ptr<GlTexture> swapchain_;
  bool acquired_ = false;
  std::array<FrameSlot, kFrameSlots> slots_;
  uint32_t slot_index_ = 0;
  std::vector<double> last_timestamps_;
  GLuint vertex_array_ = 0;
  std::array<GLuint, 2> copy_framebuffers_{};  // a read back's and a blit's read and draw framebuffers
  std::map<FramebufferKey, GLuint> framebuffers_;
  std::map<std::pair<const GlShader*, const GlShader*>, std::unique_ptr<GlProgram>> programs_;
  std::vector<VertexLayout> layouts_;
  std::shared_ptr<Graveyard> graveyard_ = std::make_shared<Graveyard>();
};

// ---- The command list ----

void GlCommandList::BeginFrame() {
  in_pass_ = false;
  pipeline_ = nullptr;
  uniforms_ = {};  // the frame memory they were in is being written again
  compute_uniforms_ = {};
  compute_pipeline_ = nullptr;
  written_count_ = 0;
}

void GlCommandList::ForgetBindings() {
  ForgetProgram();
  active_unit_ = UINT32_MAX;
  unit_textures_.fill(UINT32_MAX);
  unit_samplers_.fill(UINT32_MAX);
  uniform_points_.fill({UINT32_MAX, 0, 0});
  storage_points_.fill(UINT32_MAX);
  element_buffer_ = UINT32_MAX;
  bound_vertices_.fill(UINT32_MAX);
  bound_strides_.fill(-1);
  pointers_valid_ = false;
}

void GlCommandList::Reset() {
  ForgetBindings();
  fixed_ = {};
  colour_masks_.fill(kWriteAll);
  layout_ = UINT32_MAX;
  in_pass_ = false;
  // What OpenGL holds by default where the cache above starts from an unknown state: set so they agree.
  glUseProgram(0);
  glDisable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glDisable(GL_STENCIL_TEST);
  glStencilFuncSeparate(GL_FRONT_AND_BACK, GL_ALWAYS, 0, 0xFF);
  glStencilOpSeparate(GL_FRONT_AND_BACK, GL_KEEP, GL_KEEP, GL_KEEP);
  glStencilMaskSeparate(GL_FRONT_AND_BACK, 0xFF);
  glDisable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(0.0f, 0.0f);
  for (uint32_t i = 0; i < kMaxColourTargets; ++i) {
    glDisablei(GL_BLEND, i);
    glColorMaski(i, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  }
  glBlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ZERO);
  glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
  for (uint32_t i = 0; i < 8; ++i) {
    glDisable(GL_CLIP_DISTANCE0 + i);
  }
  glDisable(GL_SCISSOR_TEST);
  scissor_test_ = false;
  enabled_attributes_ = 0;
  for (GLuint i = 0; i < kMaxVertexAttributes; ++i) {
    glDisableVertexAttribArray(i);
  }
}

void GlCommandList::BeginRenderPass(const RenderPassDesc& desc) {
  in_pass_ = false;
  const Texture* first = desc.colour_count ? desc.colours[0].texture : desc.depth.texture;
  if (!first) {
    return;
  }
  const uint32_t level = desc.colour_count ? desc.colours[0].level : 0;
  pass_width_ = LevelSize(first->desc.width, level);
  pass_height_ = LevelSize(first->desc.height, level);
  glBindFramebuffer(GL_FRAMEBUFFER, device_.Framebuffer(desc));
  // As SDL GPU begins a pass: the viewport and the scissor the whole target.
  glViewport(0, 0, GLsizei(pass_width_), GLsizei(pass_height_));
  glDepthRange(0.0, 1.0);
  SetScissorTest(true);
  glScissor(0, 0, GLsizei(pass_width_), GLsizei(pass_height_));
  for (uint32_t i = 0; i < desc.colour_count; ++i) {
    if (desc.colours[i].load == LoadOp::kClear) {
      SetColourMask(i, kWriteAll);
      glClearBufferfv(GL_COLOR, GLint(i), desc.colours[i].clear.data());
    }
  }
  if (desc.depth.texture) {
    const bool stencil = InfoOf(desc.depth.texture->desc.format).stencil;
    const bool clear_depth = desc.depth.load == LoadOp::kClear;
    const bool clear_stencil = stencil && desc.depth.stencil_load == LoadOp::kClear;
    if (clear_depth) {
      SetDepthWrite(true);
    }
    if (clear_stencil) {
      SetStencilWriteMask(0xFF);
    }
    if (clear_depth && clear_stencil) {
      glClearBufferfi(GL_DEPTH_STENCIL, 0, desc.depth.clear_depth, GLint(desc.depth.clear_stencil));
    } else if (clear_depth) {
      glClearBufferfv(GL_DEPTH, 0, &desc.depth.clear_depth);
    } else if (clear_stencil) {
      const GLint value = desc.depth.clear_stencil;
      glClearBufferiv(GL_STENCIL, 0, &value);
    }
  }
  in_pass_ = true;
  ++serial_;
}

void GlCommandList::SetViewport(const Viewport& viewport) {
  if (!in_pass_) {
    return;
  }
  if (device_.caps().core43) {
    glViewportIndexedf(0, viewport.x, viewport.y, viewport.width, viewport.height);
  } else {
    glViewport(GLint(viewport.x), GLint(viewport.y), GLsizei(viewport.width), GLsizei(viewport.height));
  }
  glDepthRange(viewport.min_depth, viewport.max_depth);
}

void GlCommandList::SetScissor(const Rect& rect) {
  if (in_pass_) {
    glScissor(rect.x, rect.y, std::max(rect.width, 0), std::max(rect.height, 0));
  }
}

void GlCommandList::SetBlendConstants(const std::array<float, 4>& constants) {
  glBlendColor(constants[0], constants[1], constants[2], constants[3]);
}

void GlCommandList::SetScissorTest(bool on) {
  if (scissor_test_ != on) {
    on ? glEnable(GL_SCISSOR_TEST) : glDisable(GL_SCISSOR_TEST);
    scissor_test_ = on;
  }
}

void GlCommandList::SetColourMask(uint32_t target, uint8_t mask) {
  if (colour_masks_[target] != mask) {
    glColorMaski(target, (mask & kWriteRed) != 0, (mask & kWriteGreen) != 0, (mask & kWriteBlue) != 0, (mask & kWriteAlpha) != 0);
    colour_masks_[target] = mask;
  }
}

void GlCommandList::SetDepthWrite(bool write) {
  if (fixed_.depth_write != write) {
    glDepthMask(write ? GL_TRUE : GL_FALSE);
    fixed_.depth_write = write;
  }
}

void GlCommandList::SetStencilWriteMask(GLuint mask) {
  if (fixed_.stencil_write_mask != mask) {
    glStencilMaskSeparate(GL_FRONT_AND_BACK, mask);
    fixed_.stencil_write_mask = mask;
  }
}

void GlCommandList::ActiveUnit(GLuint unit) {
  if (active_unit_ != unit) {
    glActiveTexture(GL_TEXTURE0 + unit);
    active_unit_ = unit;
  }
}

void GlCommandList::BindScratch(const GlTexture& texture) {
  ActiveUnit(kScratchUnit);
  glBindTexture(texture.target, texture.id);
  unit_textures_[kScratchUnit] = texture.id;
}

void GlCommandList::ApplyFixed(const GlPipeline& pipeline) {
  const RasterState& r = pipeline.raster;
  const bool cull = r.cull != CullMode::kNone;
  if (fixed_.cull != cull) {
    cull ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
    fixed_.cull = cull;
  }
  if (cull) {
    const GLenum face = r.cull == CullMode::kFront ? GL_FRONT : GL_BACK;
    if (fixed_.cull_face != face) {
      glCullFace(face);
      fixed_.cull_face = face;
    }
  }
  if (const GLenum front = FrontFaceOf(r.front); fixed_.front_face != front) {
    glFrontFace(front);
    fixed_.front_face = front;
  }
  const bool offset = r.depth_bias != 0.0f || r.slope_bias != 0.0f;
  if (fixed_.polygon_offset != offset) {
    offset ? glEnable(GL_POLYGON_OFFSET_FILL) : glDisable(GL_POLYGON_OFFSET_FILL);
    fixed_.polygon_offset = offset;
  }
  if (offset && (fixed_.slope_bias != r.slope_bias || fixed_.depth_bias != r.depth_bias)) {
    glPolygonOffset(r.slope_bias, r.depth_bias);
    fixed_.slope_bias = r.slope_bias;
    fixed_.depth_bias = r.depth_bias;
  }

  const DepthStencilState& d = pipeline.depth_stencil;
  if (fixed_.depth_test != d.depth_test) {
    d.depth_test ? glEnable(GL_DEPTH_TEST) : glDisable(GL_DEPTH_TEST);
    fixed_.depth_test = d.depth_test;
  }
  // Direct3D writes no depth with its test off; OpenGL neither, since a disabled test writes nothing.
  SetDepthWrite(d.depth_write);
  if (const GLenum func = ToGl(d.depth_compare); d.depth_test && fixed_.depth_func != func) {
    glDepthFunc(func);
    fixed_.depth_func = func;
  }
  if (fixed_.stencil != d.stencil) {
    d.stencil ? glEnable(GL_STENCIL_TEST) : glDisable(GL_STENCIL_TEST);
    fixed_.stencil = d.stencil;
  }
  if (d.stencil) {
    const StencilFace faces[2] = {d.front, d.back};
    const GLenum names[2] = {GL_FRONT, GL_BACK};
    for (uint32_t i = 0; i < 2; ++i) {
      // OpenGL's front faces are the interface's (FrontFaceOf mirrors the winding with the picture).
      const StencilFace& face = faces[i];
      const GLenum func = ToGl(face.compare);
      if (fixed_.stencil_func[i] != func || fixed_.stencil_reference != stencil_reference_ || fixed_.stencil_read_mask != d.read_mask) {
        glStencilFuncSeparate(names[i], func, stencil_reference_, d.read_mask);
        fixed_.stencil_func[i] = func;
      }
      const GLenum fail = ToGl(face.fail), depth_fail = ToGl(face.depth_fail), pass = ToGl(face.pass);
      if (fixed_.stencil_fail[i] != fail || fixed_.stencil_depth_fail[i] != depth_fail || fixed_.stencil_pass[i] != pass) {
        glStencilOpSeparate(names[i], fail, depth_fail, pass);
        fixed_.stencil_fail[i] = fail;
        fixed_.stencil_depth_fail[i] = depth_fail;
        fixed_.stencil_pass[i] = pass;
      }
    }
    fixed_.stencil_reference = stencil_reference_;
    fixed_.stencil_read_mask = d.read_mask;
    SetStencilWriteMask(d.write_mask);
  }

  const bool indexed = device_.caps().core43;
  for (uint32_t i = 0; i < pipeline.colour_count; ++i) {
    const BlendTarget& b = pipeline.blend[i];
    BlendTarget& held = fixed_.blend[i];
    if (held.enable != b.enable) {
      b.enable ? glEnablei(GL_BLEND, i) : glDisablei(GL_BLEND, i);
      held.enable = b.enable;
    }
    SetColourMask(i, b.write_mask);
    // OpenGL 3.3 has one blend function for every target: the first target's is used.
    if (!b.enable || (!indexed && i != 0)) {
      continue;
    }
    if (held.src != b.src || held.dst != b.dst || held.src_alpha != b.src_alpha || held.dst_alpha != b.dst_alpha) {
      if (indexed) {
        glBlendFuncSeparatei(i, ToGl(b.src), ToGl(b.dst), ToGl(b.src_alpha), ToGl(b.dst_alpha));
      } else {
        glBlendFuncSeparate(ToGl(b.src), ToGl(b.dst), ToGl(b.src_alpha), ToGl(b.dst_alpha));
      }
      held.src = b.src;
      held.dst = b.dst;
      held.src_alpha = b.src_alpha;
      held.dst_alpha = b.dst_alpha;
    }
    if (held.op != b.op || held.op_alpha != b.op_alpha) {
      if (indexed) {
        glBlendEquationSeparatei(i, ToGl(b.op), ToGl(b.op_alpha));
      } else {
        glBlendEquationSeparate(ToGl(b.op), ToGl(b.op_alpha));
      }
      held.op = b.op;
      held.op_alpha = b.op_alpha;
    }
  }

  const uint32_t clips = pipeline.vertex->resources.clip_distances;
  for (uint32_t i = std::min(clips, fixed_.clip_distances); i < std::max(clips, fixed_.clip_distances); ++i) {
    i < clips ? glEnable(GL_CLIP_DISTANCE0 + i) : glDisable(GL_CLIP_DISTANCE0 + i);
  }
  fixed_.clip_distances = clips;
}

void GlCommandList::ApplyVertexInput(const GlPipeline& pipeline) {
  const VertexLayout& layout = device_.layout(pipeline.layout);
  const uint32_t wanted_attributes = (1u << layout.attribute_count) - 1;
  if (enabled_attributes_ != wanted_attributes) {
    for (GLuint i = 0; i < kMaxVertexAttributes; ++i) {
      const bool wanted = (wanted_attributes >> i) & 1, enabled = (enabled_attributes_ >> i) & 1;
      if (wanted && !enabled) {
        glEnableVertexAttribArray(i);
      } else if (!wanted && enabled) {
        glDisableVertexAttribArray(i);
      }
    }
    enabled_attributes_ = wanted_attributes;
  }
  if (device_.caps().core43) {
    // Separate vertex formats: the layout once per pipeline change, the buffers as they change.
    if (layout_ != pipeline.layout) {
      for (GLuint i = 0; i < layout.attribute_count; ++i) {
        const VertexAttribute& attribute = layout.attributes[i];
        const AttributeFormat format = ToGl(attribute.format);
        if (format.integer) {
          glVertexAttribIFormat(i, format.size, format.type, attribute.offset);
        } else {
          glVertexAttribFormat(i, format.size, format.type, format.normalised, attribute.offset);
        }
        glVertexAttribBinding(i, attribute.buffer);
      }
      for (GLuint b = 0; b < layout.buffer_count; ++b) {
        glVertexBindingDivisor(b, layout.buffers[b].per_instance ? 1 : 0);
      }
      layout_ = pipeline.layout;
    }
    for (uint32_t b = 0; b < layout.buffer_count; ++b) {
      const GLuint id = IdOf(vertices_[b].buffer);
      const uint64_t offset = vertices_[b].offset;
      const GLsizei stride = layout.buffers[b].stride;
      if (bound_vertices_[b] != id || bound_offsets_[b] != offset || bound_strides_[b] != stride) {
        glBindVertexBuffer(b, id, GLintptr(offset), stride);
        bound_vertices_[b] = id;
        bound_offsets_[b] = offset;
        bound_strides_[b] = stride;
      }
    }
    return;
  }
  // OpenGL 3.3: every attribute's pointer again when the layout or a buffer changes.
  bool same = pointers_valid_ && layout_ == pipeline.layout;
  for (uint32_t b = 0; same && b < layout.buffer_count; ++b) {
    same = bound_vertices_[b] == IdOf(vertices_[b].buffer) && bound_offsets_[b] == vertices_[b].offset;
  }
  if (same) {
    return;
  }
  for (GLuint i = 0; i < layout.attribute_count; ++i) {
    const VertexAttribute& attribute = layout.attributes[i];
    const BufferBinding& buffer = vertices_[attribute.buffer];
    const VertexBufferLayout& layout_buffer = layout.buffers[attribute.buffer];
    const AttributeFormat format = ToGl(attribute.format);
    const auto* pointer = reinterpret_cast<const void*>(uintptr_t(buffer.offset + attribute.offset));
    if (!buffer.buffer) {
      continue;  // nothing to point into: the core profile refuses a pointer without a buffer
    }
    glBindBuffer(GL_ARRAY_BUFFER, IdOf(buffer.buffer));
    if (format.integer) {
      glVertexAttribIPointer(i, format.size, format.type, layout_buffer.stride, pointer);
    } else {
      glVertexAttribPointer(i, format.size, format.type, format.normalised, layout_buffer.stride, pointer);
    }
    glVertexAttribDivisor(i, layout_buffer.per_instance ? 1 : 0);
  }
  for (uint32_t b = 0; b < layout.buffer_count; ++b) {
    bound_vertices_[b] = IdOf(vertices_[b].buffer);
    bound_offsets_[b] = vertices_[b].offset;
  }
  layout_ = pipeline.layout;
  pointers_valid_ = true;
}

void GlCommandList::ApplyTextures(const GlPipeline& pipeline) {
  for (uint32_t s = 0; s < 2; ++s) {
    const GlShader* shader = s == 0 ? pipeline.vertex : pipeline.fragment;
    for (uint32_t slot = 0; slot < shader->resources.textures; ++slot) {
      const TextureBinding& binding = textures_[s][slot];
      if (!binding.texture) {
        continue;
      }
      const GLuint unit = s == 0 ? kVertexUnitBase + slot : slot;
      const auto* texture = static_cast<const GlTexture*>(binding.texture);
      if (unit_textures_[unit] != texture->id) {
        ActiveUnit(unit);
        glBindTexture(texture->target, texture->id);
        unit_textures_[unit] = texture->id;
      }
      const GLuint sampler = IdOf(binding.sampler);
      if (unit_samplers_[unit] != sampler) {
        glBindSampler(unit, sampler);
        unit_samplers_[unit] = sampler;
      }
    }
  }
}

void GlCommandList::ApplyBuffers(const GlPipeline& pipeline) {
  for (uint32_t s = 0; s < 2; ++s) {
    const GlShader* shader = s == 0 ? pipeline.vertex : pipeline.fragment;
    for (uint32_t slot = 0; slot < shader->resources.uniform_buffers; ++slot) {
      UniformRange range = uniforms_[s][slot];
      if (range.buffer == 0) {
        continue;
      }
      // Bound at least as wide as the program's block (the frame memory's slack covers the difference).
      range.size = std::max<GLsizeiptr>(range.size, pipeline.program->block_bytes[s][slot]);
      const GLuint point = s == 0 ? slot : kFragmentUniformBase + slot;
      if (uniform_points_[point] != range) {
        glBindBufferRange(GL_UNIFORM_BUFFER, point, range.buffer, range.offset, range.size);
        uniform_points_[point] = range;
      }
    }
    for (uint32_t slot = 0; slot < shader->resources.storage_buffers; ++slot) {
      const GLuint id = IdOf(storage_[s][slot]);
      const GLuint point = s == 0 ? slot : kFragmentStorageBase + slot;
      if (id && storage_points_[point] != id) {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, point, id);
        storage_points_[point] = id;
      }
    }
  }
}

bool GlCommandList::Prepare() {
  if (!in_pass_ || !pipeline_) {
    return false;
  }
  device_.FlushFrame();
  const GlPipeline& pipeline = *pipeline_;
  if (program_ != pipeline.program->id) {
    glUseProgram(pipeline.program->id);
    program_ = pipeline.program->id;
  }
  ApplyFixed(pipeline);
  ApplyVertexInput(pipeline);
  ApplyTextures(pipeline);
  ApplyBuffers(pipeline);
  return true;
}

void GlCommandList::PushUniforms(Stage stage, uint32_t slot, const void* data, uint32_t bytes) {
  if (slot >= kMaxUniformSlots || bytes == 0) {
    return;
  }
  uint64_t offset = 0;
  FrameBlock* block = device_.AllocateFrame(AlignUp(bytes, 16), uint64_t(device_.caps().uniform_alignment), &offset);
  if (!block) {
    return;
  }
  std::memcpy(block->host() + offset, data, bytes);
  const UniformRange range = {block->buffer->id, GLintptr(offset), GLsizeiptr(AlignUp(bytes, 16))};
  if (stage == Stage::kCompute) {
    compute_uniforms_[slot] = range;
  } else {
    uniforms_[size_t(stage)][slot] = range;
  }
}

void GlCommandList::BeginComputePass(std::span<const Buffer* const> written) {
  in_pass_ = false;
  written_count_ = uint32_t(std::min<size_t>(written.size(), kMaxStorageSlots));
  for (uint32_t i = 0; i < written_count_; ++i) {
    written_[i] = written[i];
  }
}

// A dispatch: the program, its uniform blocks (at the vertex stage's binding points) and its storage buffers (read only
// slot n at binding n, read write slot n at kFragmentStorageBase + n, as shader_tool.cpp binds them) set straight on
// OpenGL, then a barrier so the draws after read what it wrote. The bindings it overwrote are forgotten, so the next
// draw sets its own again.
void GlCommandList::Dispatch(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) {
  if (!compute_pipeline_ || !groups_x || !groups_y || !groups_z) {
    return;
  }
  device_.FlushFrame();
  const GlComputePipeline& pipeline = *compute_pipeline_;
  glUseProgram(pipeline.program);
  for (uint32_t slot = 0; slot < pipeline.resources.uniform_buffers; ++slot) {
    const UniformRange& range = compute_uniforms_[slot];
    if (range.buffer != 0) {
      glBindBufferRange(GL_UNIFORM_BUFFER, slot, range.buffer, range.offset, std::max<GLsizeiptr>(range.size, pipeline.block_bytes[slot]));
    }
  }
  for (uint32_t slot = 0; slot < pipeline.resources.storage_buffers; ++slot) {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, slot, IdOf(compute_storage_[slot]));
  }
  for (uint32_t slot = 0; slot < std::min(pipeline.resources.readwrite_storage_buffers, written_count_); ++slot) {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kFragmentStorageBase + slot, IdOf(written_[slot]));
  }
  glDispatchCompute(groups_x, groups_y, groups_z);
  glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT | GL_ELEMENT_ARRAY_BARRIER_BIT);
  ForgetProgram();
  uniform_points_.fill({UINT32_MAX, 0, 0});
  storage_points_.fill(UINT32_MAX);
}

void GlCommandList::Draw(uint32_t vertex_count, uint32_t first_vertex, uint32_t instance_count) {
  if (vertex_count && instance_count && Prepare()) {
    glDrawArraysInstanced(pipeline_->primitive, GLint(first_vertex), GLsizei(vertex_count), GLsizei(instance_count));
  }
}

void GlCommandList::DrawIndexed(uint32_t index_count, uint32_t first_index, int32_t vertex_offset, uint32_t instance_count) {
  if (!index_count || !instance_count || !indices_.buffer || !Prepare()) {
    return;
  }
  const GLuint elements = IdOf(indices_.buffer);
  if (element_buffer_ != elements) {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elements);
    element_buffer_ = elements;
  }
  const uint64_t index_bytes = index_format_ == IndexFormat::k16 ? 2 : 4;
  const auto* at = reinterpret_cast<const void*>(uintptr_t(indices_.offset + first_index * index_bytes));
  glDrawElementsInstancedBaseVertex(pipeline_->primitive, GLsizei(index_count), index_format_ == IndexFormat::k16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, at, GLsizei(instance_count), vertex_offset);
}

void GlCommandList::DrawIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) {
  if (!device_.caps().core43) {
    LogError("gl: an indirect draw on the OpenGL 3.3 tier, which has none (DeviceFeatures::indirect_draws)");
    return;
  }
  if (arguments && count && Prepare()) {
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, IdOf(arguments));
    glMultiDrawArraysIndirect(pipeline_->primitive, reinterpret_cast<const void*>(uintptr_t(offset)), GLsizei(count), 0);
  }
}

void GlCommandList::DrawIndexedIndirect(const Buffer* arguments, uint64_t offset, uint32_t count) {
  if (!device_.caps().core43) {
    LogError("gl: an indirect draw on the OpenGL 3.3 tier, which has none (DeviceFeatures::indirect_draws)");
    return;
  }
  if (!arguments || !count || !Prepare()) {
    return;
  }
  const GLuint elements = IdOf(indices_.buffer);
  if (element_buffer_ != elements) {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, elements);
    element_buffer_ = elements;
  }
  glBindBuffer(GL_DRAW_INDIRECT_BUFFER, IdOf(arguments));
  glMultiDrawElementsIndirect(pipeline_->primitive, index_format_ == IndexFormat::k16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, reinterpret_cast<const void*>(uintptr_t(offset)), GLsizei(count), 0);
}

void GlCommandList::CopyTexture(const TextureRegion& to, const TextureRegion& from) {
  if (!to.texture || !from.texture) {
    return;
  }
  EndRenderPass();
  const uint32_t width = from.width ? from.width : LevelSize(from.texture->desc.width, from.level);
  const uint32_t height = from.height ? from.height : LevelSize(from.texture->desc.height, from.level);
  const auto& source = *static_cast<const GlTexture*>(from.texture);
  const auto& destination = *static_cast<const GlTexture*>(to.texture);
  if (device_.caps().core43) {
    glCopyImageSubData(source.id, source.target, GLint(from.level), GLint(from.x), GLint(from.y), GLint(from.layer), destination.id, destination.target, GLint(to.level), GLint(to.x), GLint(to.y), GLint(to.layer), GLsizei(width), GLsizei(height), 1);
    return;
  }
  // OpenGL 3.3: a blit between two framebuffers, texel for texel.
  GLbitfield mask = 0;
  device_.BindCopyFramebuffers(to, from, &mask);
  SetScissorTest(false);
  const GLint x0 = GLint(from.x), y0 = GLint(from.y), x1 = GLint(to.x), y1 = GLint(to.y);
  glBlitFramebuffer(x0, y0, x0 + GLint(width), y0 + GLint(height), x1, y1, x1 + GLint(width), y1 + GLint(height), mask, GL_NEAREST);
  device_.UnbindCopyFramebuffers(from);
}

void GlCommandList::UploadTexture(const TextureRegion& to, std::span<const uint8_t> data) {
  if (!to.texture || data.empty()) {
    return;
  }
  const auto& texture = *static_cast<const GlTexture*>(to.texture);
  const TextureDesc& desc = texture.desc;
  const GLsizei width = GLsizei(to.width ? to.width : LevelSize(desc.width, to.level));
  const GLsizei height = GLsizei(to.height ? to.height : LevelSize(desc.height, to.level));
  const GLint level = GLint(to.level), x = GLint(to.x), y = GLint(to.y);
  const TextureFormat& format = texture.format;
  BindScratch(texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  if (desc.type == TextureType::k2DArray || desc.type == TextureType::k3D) {
    if (format.compressed) {
      glCompressedTexSubImage3D(texture.target, level, x, y, GLint(to.layer), width, height, 1, format.internal, GLsizei(data.size()), data.data());
    } else {
      glTexSubImage3D(texture.target, level, x, y, GLint(to.layer), width, height, 1, format.format, format.type, data.data());
    }
    return;
  }
  const GLenum image = desc.type == TextureType::kCube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + to.layer : GL_TEXTURE_2D;
  if (format.compressed) {
    glCompressedTexSubImage2D(image, level, x, y, width, height, format.internal, GLsizei(data.size()), data.data());
  } else {
    glTexSubImage2D(image, level, x, y, width, height, format.format, format.type, data.data());
  }
}

void GlCommandList::UploadBuffer(Buffer* to, uint64_t offset, std::span<const uint8_t> data) {
  if (to && !data.empty()) {
    glBindBuffer(GL_COPY_WRITE_BUFFER, IdOf(to));
    glBufferSubData(GL_COPY_WRITE_BUFFER, GLintptr(offset), GLsizeiptr(data.size()), data.data());
  }
}

void GlCommandList::WriteTimestamp(uint32_t index) {
  device_.Timestamp(index);
}

TransientSpan GlCommandList::Allocate(uint64_t size, uint64_t alignment) {
  if (size == 0) {
    return {};
  }
  uint64_t offset = 0;
  FrameBlock* block = device_.AllocateFrame(size, std::max<uint64_t>(alignment, 4), &offset);
  if (!block) {
    return {};
  }
  return {block->buffer.get(), offset, block->host() + offset, size};
}

// ---- The backend's entry ----

std::unique_ptr<Device> CreateDevice(const Surface& surface, const DeviceOptions& options, Driver driver, std::string* why) {
  auto device = std::make_unique<GlDevice>(surface, options, driver);
  if (!device->Create(options, why)) {
    return nullptr;
  }
  return device;
}

constexpr Driver kDrivers[] = {Driver::kOpenGL43, Driver::kOpenGL33};

}  // namespace

const BackendEntry& Backend() {
  static const BackendEntry entry{"gl", kDrivers, true, CreateDevice};
  return entry;
}

}  // namespace detip::native::render::rhi::gl
