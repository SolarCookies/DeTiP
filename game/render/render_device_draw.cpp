// render device draws, native: the device calls the game makes by hand and the draws they end in (see the header and
// docs/native_device_draw.md). Each setter keeps what the original wrote into its D3D device; ending the vertices turns
// the draw into a record of the renderer with what the device holds then.

#include "game/render/render_device_draw.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <utility>

#include "core/native.h"
#include "game/draw/draw_device_pending.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_resources.h"
#include "platform/platform_log.h"
#include "ml/ml_half.h"
#include "render/device/device_work.h"
#include "render/models/model_work.h"

namespace detip::native::render {

namespace {

using device::DeviceDraw;
using device::DeviceProgram;
using device::DeviceTopology;
using device::DeviceVertex;
using device::DeviceWork;

// The handles renderGetVertexShader and its kin give, one an id.
template <typename Handle, typename Id>
std::array<Handle, size_t(Id::kCount)> MakeHandles() {
  std::array<Handle, size_t(Id::kCount)> handles{};
  for (size_t i = 0; i < handles.size(); ++i) {
    handles[i].id = static_cast<Id>(i);
  }
  return handles;
}

std::array<gpu::D3DVertexShader, size_t(renderShaderId::kCount)> gVertexShaders = MakeHandles<gpu::D3DVertexShader, renderShaderId>();
std::array<gpu::D3DPixelShader, size_t(renderShaderId::kCount)> gPixelShaders = MakeHandles<gpu::D3DPixelShader, renderShaderId>();
std::array<gpu::D3DVertexDeclaration, size_t(renderDeclarationId::kCount)> gDeclarations = MakeHandles<gpu::D3DVertexDeclaration, renderDeclarationId>();

// The device's blend factors and operations (D3DBLEND and D3DBLENDOP on the Xbox 360) as the renderer's; a factor or
// operation the renderer has no match for is taken as the D3D default (one, add).
Blend BlendOf(uint32_t blend) {
  switch (blend) {
    case 0: return Blend::kZero;
    case 4: return Blend::kSrcColor;
    case 5: return Blend::kInvSrcColor;
    case 6: return Blend::kSrcAlpha;
    case 7: return Blend::kInvSrcAlpha;
    case 8: return Blend::kDestColor;
    case 9: return Blend::kInvDestColor;
    case 10: return Blend::kDestAlpha;
    case 11: return Blend::kInvDestAlpha;
    case 12: return Blend::kBlendFactor;
    case 13: return Blend::kInvBlendFactor;
    case 16: return Blend::kSrcAlphaSat;
    default: return Blend::kOne;
  }
}

BlendOp BlendOpOf(uint32_t op) {
  constexpr BlendOp kOps[] = {BlendOp::kAdd, BlendOp::kSubtract, BlendOp::kMin, BlendOp::kMax, BlendOp::kRevSubtract};
  return op < std::size(kOps) ? kOps[op] : BlendOp::kAdd;
}

// D3DCMPFUNC (0 never to 7 always), which the renderer's Compare follows.
Compare CompareOf(uint32_t func) {
  return static_cast<Compare>(func & 7);
}

// The renderer's port of the device's shader pair; false for a pair without one.
bool ProgramOf(const renderDeviceDrawState_s& state, DeviceProgram* program) {
  if (state.vertexShader == renderShaderId::kScreenQuadVertexShader && state.pixelShader == renderShaderId::kCopyPixelShader) {
    *program = DeviceProgram::kScreenQuadCopy;
    return true;
  }
  if (state.vertexShader == renderShaderId::kSprite2dVertexShader && state.pixelShader == renderShaderId::kTexC0PixelShader) {
    *program = DeviceProgram::kSprite2dTexC0;
    return true;
  }
  if (state.vertexShader == renderShaderId::kAvatarShatterVertexShader && state.pixelShader == renderShaderId::kCopyPixelShader) {
    *program = DeviceProgram::kAvatarShatterCopy;
    return true;
  }
  if (state.vertexShader == renderShaderId::kFlatDistortWorldVertexShader && state.pixelShader == renderShaderId::kFlatDistortWorldPixelShader) {
    *program = DeviceProgram::kFlatDistortWorld;
    return true;
  }
  if (state.vertexShader == renderShaderId::kFlatDistortScreenVertexShader && state.pixelShader == renderShaderId::kFlatDistortScreenPixelShader) {
    *program = DeviceProgram::kFlatDistortScreen;
    return true;
  }
  if (state.vertexShader == renderShaderId::kLightPillarVertexShader && state.pixelShader == renderShaderId::kLightPillarPixelShader) {
    *program = DeviceProgram::kLightPillar;
    return true;
  }
  if (state.vertexShader == renderShaderId::kLightShaftVertexShader && state.pixelShader == renderShaderId::kLightShaftPixelShader) {
    *program = DeviceProgram::kLightShaft;
    return true;
  }
  return false;
}

// The primitive types the renderer draws; false for another.
bool TopologyOf(uint32_t primitive, DeviceTopology* topology) {
  switch (primitive) {
    case kPrimitiveTriangleList: *topology = DeviceTopology::kTriangleList; return true;
    case kPrimitiveTriangleStrip: *topology = DeviceTopology::kTriangleStrip; return true;
    case kPrimitiveQuadList: *topology = DeviceTopology::kQuadList; return true;
    default: return false;
  }
}

// Why a draw by hand is not drawn: the renderer has no port of its shader pair, its vertex declaration or its
// primitive type. Each is said once, with the values that were not drawn.
enum class NotDrawn : uint8_t { kShaders, kDeclaration, kPrimitive, kCount };

void SayNotDrawn(NotDrawn why, uint32_t a, uint32_t b) {
  constexpr const char* kWhy[] = {"its shaders", "its vertex declaration", "its primitive type"};
  static std::array<bool, size_t(NotDrawn::kCount)> said{};
  if (!std::exchange(said[size_t(why)], true)) {
    platform::LogWarn("render device: a draw by hand is not drawn, the renderer has no port of {} ({}, {})", kWhy[size_t(why)], a, b);
  }
}

// A D3DCOLOR (alpha in the top byte) as the renderer's colour bytes: red, green, blue, alpha.
void SetColour(uint8_t (&out)[4], uint32_t colour) {
  out[0] = static_cast<uint8_t>(colour >> 16);
  out[1] = static_cast<uint8_t>(colour >> 8);
  out[2] = static_cast<uint8_t>(colour);
  out[3] = static_cast<uint8_t>(colour >> 24);
}

// g_declScreenPos3ColorUv's vertices as the renderer's: the D3DCOLOR's bytes as red, green, blue, alpha.
void ConvertScreenVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderScreenPos3ColourUv_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = in.z;
    SetColour(v.colour, in.colour);
    v.uv[0] = in.u;
    v.uv[1] = in.v;
  }
}

// g_declScreenPosColorUv's vertices as the renderer's: z 0, the D3DCOLOR's bytes as red, green, blue, alpha.
void ConvertScreenPosColourUvVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderScreenPosColourUv_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = 0.0f;
    SetColour(v.colour, in.colour);
    v.uv[0] = in.u;
    v.uv[1] = in.v;
  }
}

// g_declPos3Uv's vertices as the renderer's: the colour white, as a declaration without one reads.
void ConvertPos3UvVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderPos3Uv_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = in.z;
    v.colour[0] = v.colour[1] = v.colour[2] = v.colour[3] = 0xFF;
    v.uv[0] = in.u;
    v.uv[1] = in.v;
  }
}

// g_declAvatarShatter's vertices as the renderer's, read as the GPU fetches them: each 10 bit field over 1023 (the
// position within the box the vertex shader scales by c4.w and moves to c4.xyz), the halves as floats, the colour white.
void ConvertAvatarShatterVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  constexpr uint32_t kField = 0x3FF;
  constexpr float kFieldMax = 1023.0f;
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderAvatarShatterVertex_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = static_cast<float>(in.position & kField) / kFieldMax;
    v.position[1] = static_cast<float>((in.position >> 10) & kField) / kFieldMax;
    v.position[2] = static_cast<float>((in.position >> 20) & kField) / kFieldMax;
    v.colour[0] = v.colour[1] = v.colour[2] = v.colour[3] = 0xFF;
    v.uv[0] = ml::mlHalfToFloat(in.uv[0]);
    v.uv[1] = ml::mlHalfToFloat(in.uv[1]);
  }
}

// g_declPos3UvColor2's vertices as the renderer's: both D3DCOLORs as red, green, blue, alpha.
void ConvertPos3UvColour2Vertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderPos3UvColour2_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = in.z;
    SetColour(v.colour, in.colour0);
    v.uv[0] = in.u;
    v.uv[1] = in.v;
    SetColour(v.colour1, in.colour1);
  }
}

// g_declPos3UvColor's vertices as the renderer's: the D3DCOLOR as red, green, blue, alpha.
void ConvertPos3UvColourVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderPos3UvColour_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = in.z;
    SetColour(v.colour, in.colour);
    v.uv[0] = in.u;
    v.uv[1] = in.v;
  }
}

// The light shafts' vertices as the renderer's: the texcoord in u.
void ConvertLightShaftVertices(const uint8_t* source, uint32_t count, std::vector<DeviceVertex>* out) {
  out->resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    renderLightShaftVertex_s in;
    std::memcpy(&in, source + size_t{i} * sizeof(in), sizeof(in));
    DeviceVertex& v = (*out)[i];
    v.position[0] = in.x;
    v.position[1] = in.y;
    v.position[2] = in.z;
    v.uv[0] = in.u;
  }
}

// The vertices begun as the renderer's, by the device's declaration; false for a declaration (or a stride) the renderer
// has no conversion for.
bool ConvertVertices(const renderDeviceDrawState_s& state, uint32_t count, std::vector<DeviceVertex>* out) {
  switch (state.declaration) {
    case renderDeclarationId::kScreenPos3ColourUv:
      if (state.stride != sizeof(renderScreenPos3ColourUv_s)) {
        return false;
      }
      ConvertScreenVertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kScreenQuad:
      if (state.stride != sizeof(renderScreenPosColourUv_s)) {
        return false;
      }
      ConvertScreenPosColourUvVertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kPos3Uv:
      if (state.stride != sizeof(renderPos3Uv_s)) {
        return false;
      }
      ConvertPos3UvVertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kAvatarShatter:
      if (state.stride != sizeof(renderAvatarShatterVertex_s)) {
        return false;
      }
      ConvertAvatarShatterVertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kPos3UvColour2:
      if (state.stride != sizeof(renderPos3UvColour2_s)) {
        return false;
      }
      ConvertPos3UvColour2Vertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kPos3UvColour:
      if (state.stride != sizeof(renderPos3UvColour_s)) {
        return false;
      }
      ConvertPos3UvColourVertices(state.vertices.data(), count, out);
      return true;
    case renderDeclarationId::kLightShaft:
      if (state.stride != sizeof(renderLightShaftVertex_s)) {
        return false;
      }
      ConvertLightShaftVertices(state.vertices.data(), count, out);
      return true;
    default:
      return false;
  }
}

// A record of the device's to where the device draws: its job's command buffer, or for the main device the pass the
// scene's draw has open; nowhere outside both.
void AddWork(gpu::D3DDevice* device, std::shared_ptr<const Work> work) {
  if (device->recording != 0) {
    renderCommandBufferAdd(device, std::move(work));
  } else if (device->draw.mainPass != PassId::kCount) {
    renderDeviceJoinFrame(device->draw.mainPass, {std::move(work)});
  }
}

}  // namespace

gpu::D3DVertexShader* renderGetVertexShader(renderShaderId id) {
  return id < renderShaderId::kCount ? &gVertexShaders[size_t(id)] : nullptr;
}

gpu::D3DPixelShader* renderGetPixelShader(renderShaderId id) {
  return id < renderShaderId::kCount ? &gPixelShaders[size_t(id)] : nullptr;
}

gpu::D3DVertexDeclaration* renderGetVertexDeclaration(renderDeclarationId id) {
  return id < renderDeclarationId::kCount ? &gDeclarations[size_t(id)] : nullptr;
}

void renderDeviceSetVertexShaderConstantF(gpu::D3DDevice* device, uint32_t start, const float* constants, uint32_t count) {
  auto& rows = device->draw.vertexShaderConstants;
  const uint32_t end = std::min<uint32_t>(start + count, std::size(rows));
  for (uint32_t i = start; i < end; ++i) {
    std::memcpy(rows[i], constants + size_t{i - start} * 4, sizeof(rows[i]));
  }
}

void renderDeviceSetPixelShaderConstantF(gpu::D3DDevice* device, uint32_t start, const float* constants, uint32_t count) {
  const uint32_t end = std::min<uint32_t>(start + count, gpu::kPixelShaderConstants);
  for (uint32_t i = start; i < end; ++i) {
    std::memcpy(&device->pixelShaderConstants[i], constants + size_t{i - start} * 4, sizeof(ml::mlVec4));
  }
}

void renderDeviceSetVertexShaderConstantWords(gpu::D3DDevice* device, uint32_t index, const uint32_t* words) {
  auto& rows = device->draw.vertexShaderConstants;
  if (index < std::size(rows)) {
    for (int i = 0; i < 4; ++i) {
      rows[index][i] = std::bit_cast<float>(words[i]);
    }
  }
}

void renderDeviceSetVertexShader(gpu::D3DDevice* device, gpu::D3DVertexShader* shader) {
  device->draw.vertexShader = shader != nullptr ? shader->id : renderShaderId::kNone;
}

void renderDeviceSetPixelShader(gpu::D3DDevice* device, gpu::D3DPixelShader* shader) {
  device->draw.pixelShader = shader != nullptr ? shader->id : renderShaderId::kNone;
}

void renderDeviceSetVertexDeclaration(gpu::D3DDevice* device, gpu::D3DVertexDeclaration* declaration) {
  device->draw.declaration = declaration != nullptr ? declaration->id : renderDeclarationId::kNone;
}

void renderDeviceSetTexture(gpu::D3DDevice* device, uint32_t sampler, TextureId texture, uint32_t frame, [[maybe_unused]] uint64_t samplerMask) {
  if (sampler < kDeviceDrawSamplers) {
    TextureRef& ref = device->draw.textures[sampler];
    ref.texture = texture;
    ref.frame = static_cast<uint16_t>(frame);
  }
}

// D3DDevice_BeginVertices: the space for count vertices of stride bytes, which the game writes and renderDeviceEndVertices
// draws; null for none.
void* renderDeviceBeginVertices(gpu::D3DDevice* device, uint32_t primitive, uint32_t count, uint32_t stride) {
  renderDeviceDrawState_s& state = device->draw;
  if (count == 0 || stride == 0) {
    return nullptr;
  }
  state.primitive = primitive;
  state.count = count;
  state.stride = stride;
  state.vertices.resize(size_t{count} * stride);
  return state.vertices.data();
}

void renderDeviceEndVertices(gpu::D3DDevice* device) {
  renderDeviceDrawState_s& state = device->draw;
  const uint32_t count = std::exchange(state.count, 0u);
  DeviceProgram program;
  DeviceTopology topology;
  if (count == 0) {
    return;
  }
  if (!ProgramOf(state, &program)) {
    SayNotDrawn(NotDrawn::kShaders, uint32_t(state.vertexShader), uint32_t(state.pixelShader));
    return;
  }
  if (!TopologyOf(state.primitive, &topology)) {
    SayNotDrawn(NotDrawn::kPrimitive, state.primitive, count);
    return;
  }
  auto work = std::make_shared<DeviceWork>();
  if (!ConvertVertices(state, count, &work->vertices)) {
    SayNotDrawn(NotDrawn::kDeclaration, uint32_t(state.declaration), state.stride);
    return;
  }
  DeviceDraw& draw = work->draws.emplace_back();
  draw.program = program;
  draw.topology = topology;
  draw.vertex_count = count;
  draw.blend = state.blend;
  draw.depth = DepthState{state.depthEnable && state.depthTest, state.depthEnable && state.depthWrite, state.depthFunc};
  std::copy_n(state.textures, device::kDeviceTextures, draw.textures);
  const renderViewport_s& viewport = device->viewport;
  draw.viewport = Viewport{float(viewport.x), float(viewport.y), float(viewport.width), float(viewport.height)};
  device::DeviceConstants& c = draw.constants;
  std::memcpy(c.vertex_rows, state.vertexShaderConstants, sizeof(c.vertex_rows));
  std::memcpy(c.vertex_rows_c4, state.vertexShaderConstants[4], sizeof(c.vertex_rows_c4));
  std::memcpy(c.vertex_rows_c8, state.vertexShaderConstants[8], sizeof(c.vertex_rows_c8));
  std::memcpy(c.pixel_c0, &device->pixelShaderConstants[0], sizeof(c.pixel_c0));
  std::memcpy(c.pixel_c5, &device->pixelShaderConstants[5], sizeof(c.pixel_c5));
  c.alpha_reference[0] = state.alphaReference;
  if (viewport.minZ > viewport.maxZ) {
    c.flags[0] |= device::kFlagReversedDepth;
  }
  if (state.alphaTest) {
    c.flags[0] |= device::kFlagAlphaTest;
    c.flags[1] = uint32_t(state.alphaFunc);
  }
  AddWork(device, std::move(work));
}

// D3DDevice_SetStreamSource(device, stream, buffer, offset, stride) (0x82658080): stream 0's vertex buffer, where its
// vertices start and their stride, for the next DrawVertices; null to let it go. The game draws from stream 0 only.
void renderDeviceSetStreamSource(gpu::D3DDevice* device, uint32_t stream, gpu::D3DVertexBuffer* buffer, uint32_t offset, uint32_t stride) {
  if (stream != 0) {
    return;
  }
  renderDeviceDrawState_s& state = device->draw;
  state.streamBuffer = buffer;
  state.streamOffset = offset;
  state.streamStride = stride;
}
DETIP_NATIVE(sub_82658080, renderDeviceSetStreamSource);

// D3DDevice_DrawVertices(device, primitive, start, count) (0x82664C00): count vertices of stream 0 from the start'th,
// drawn as the vertices a BeginVertices would have been given (their bytes are the buffer's, as the game wrote them).
// Nothing without a stream, or for a range past the buffer's end; a shader pair without a port (the ground's
// memexport pass) says so once before anything is copied.
void renderDeviceDrawVertices(gpu::D3DDevice* device, uint32_t primitive, uint32_t start, uint32_t count) {
  renderDeviceDrawState_s& state = device->draw;
  const gpu::D3DVertexBuffer* const buffer = state.streamBuffer;
  const size_t stride = state.streamStride;
  const size_t first = state.streamOffset + size_t{start} * stride;
  const size_t bytes = size_t{count} * stride;
  if (buffer == nullptr || bytes == 0 || first + bytes > buffer->bytes.size()) {
    return;
  }
  DeviceProgram program;
  if (!ProgramOf(state, &program)) {
    SayNotDrawn(NotDrawn::kShaders, uint32_t(state.vertexShader), uint32_t(state.pixelShader));
    return;
  }
  void* const space = renderDeviceBeginVertices(device, primitive, count, state.streamStride);
  std::memcpy(space, buffer->bytes.data() + first, bytes);
  renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_82664C00, renderDeviceDrawVertices);

void renderDeviceAddWork(gpu::D3DDevice* device, std::shared_ptr<const Work> work) {
  if (device != nullptr && work != nullptr) {
    AddWork(device, std::move(work));
  }
}

void renderDeviceSetMainPass(gpu::D3DDevice* device, PassId pass) {
  if (device != nullptr) {
    device->draw.mainPass = pass;
  }
}

// The depth words: the control word's test (0x2) and write (0x4) bits and compare function (0x70), and the enable
// word. The main device always has its depth buffer.
void renderDeviceSetDepthTest(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.depthTest = enable != 0;
}

void renderDeviceSetDepthWrite(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.depthWrite = enable != 0;
}

void renderDeviceSetDepthFunc(gpu::D3DDevice* device, uint32_t func) {
  device->draw.depthFunc = CompareOf(func);
}

void renderDeviceSetDepthEnable(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.depthEnable = enable != 0;
}

void renderDeviceSetStencilMode(gpu::D3DDevice* device, uint32_t mode) {
  device->draw.stencilMode = mode & 7;
}

void renderDeviceSetStencilEnable(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.stencil.enable = enable != 0;
}

void renderDeviceSetStencilFunc(gpu::D3DDevice* device, uint32_t func) {
  device->draw.stencil.func = CompareOf(func);
}

void renderDeviceSetStencilFail(gpu::D3DDevice* device, uint32_t op) {
  device->draw.stencil.fail = static_cast<StencilOp>(op & 7);
}

void renderDeviceSetStencilZFail(gpu::D3DDevice* device, uint32_t op) {
  device->draw.stencil.depth_fail = static_cast<StencilOp>(op & 7);
}

void renderDeviceSetStencilPass(gpu::D3DDevice* device, uint32_t op) {
  device->draw.stencil.pass = static_cast<StencilOp>(op & 7);
}

void renderDeviceSetStencilRef(gpu::D3DDevice* device, uint32_t reference) {
  device->draw.stencil.ref = static_cast<uint8_t>(reference);
}

void renderDeviceSetColourWriteMask(gpu::D3DDevice* device, uint32_t mask) {
  device->draw.colourWriteMask = static_cast<uint8_t>(mask & kWriteAll);
}

void renderDeviceSetSampling(gpu::D3DDevice* device, uint32_t sampler, Sampling sampling) {
  if (sampler < kDeviceDrawSamplers) {
    device->draw.textures[sampler].sampling = sampling;
  }
}

void renderDeviceSetSceneColourTexture(gpu::D3DDevice* device, uint32_t sampler, Sampling sampling) {
  if (sampler >= kDeviceDrawSamplers) {
    return;
  }
  const PassId pass = device->draw.mainPass;
  const bool post = pass == PassId::kSceneEffects3 || pass == PassId::kSceneEffects4;
  device->draw.textures[sampler] = TargetRef(post ? Target::kSceneColour : Target::kSceneColourCopy, sampling);
}

void renderDeviceResetState(gpu::D3DDevice* device) {
  if (device == nullptr) {
    return;
  }
  renderDeviceDrawState_s& state = device->draw;
  static const renderDeviceDrawState_s defaults;
  state.vertexShader = defaults.vertexShader;
  state.pixelShader = defaults.pixelShader;
  state.declaration = defaults.declaration;
  std::copy(std::begin(defaults.textures), std::end(defaults.textures), std::begin(state.textures));
  state.blend = defaults.blend;
  state.alphaTest = defaults.alphaTest;
  state.alphaReference = defaults.alphaReference;
  state.alphaFunc = defaults.alphaFunc;
  state.depthEnable = defaults.depthEnable;
  state.depthTest = defaults.depthTest;
  state.depthWrite = defaults.depthWrite;
  state.depthFunc = defaults.depthFunc;
  state.stencilMode = defaults.stencilMode;
}

void renderDeviceSetModelsTakeState(gpu::D3DDevice* device, uint32_t on) {
  device->draw.modelsTakeState = on != 0;
}

void renderDeviceModelState(const gpu::D3DDevice* device, uint32_t reversedDepth, models::ModelDeviceState* out) {
  *out = {};
  if (device == nullptr || !device->draw.modelsTakeState) {
    return;
  }
  const renderDeviceDrawState_s& state = device->draw;
  out->on = true;
  out->stencil = state.stencil;
  out->write_mask = state.colourWriteMask;
  // The models' depth runs reversed; the game's compare is in its own sense, which is reversed when its depth is.
  Compare func = state.depthFunc;
  if (reversedDepth == 0) {
    constexpr Compare kFlipped[] = {Compare::kNever, Compare::kGreater, Compare::kEqual, Compare::kGreaterEqual, Compare::kLess, Compare::kNotEqual, Compare::kLessEqual, Compare::kAlways};
    func = kFlipped[size_t(func)];
  }
  out->depth = DepthState{state.depthEnable && state.depthTest, state.depthEnable && state.depthWrite, func};
}

uint32_t renderDeviceHasDepthBuffer([[maybe_unused]] const gpu::D3DDevice* device) {
  return 1;
}

// The blend words.
void renderDeviceSetAlphaTestEnable(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.alphaTest = enable != 0;
}

void renderDeviceSetAlphaFunc(gpu::D3DDevice* device, uint32_t func) {
  device->draw.alphaFunc = CompareOf(func);
}

void renderDeviceSetSpriteBlendBit(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.spriteBlend = enable != 0;
}

void renderDeviceSetAlphaRef(gpu::D3DDevice* device, float reference) {
  device->draw.alphaReference = reference;
}

void renderDeviceSetAlphaBlendEnable(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.blend.enable = enable != 0;
}

void renderDeviceSetSrcBlend(gpu::D3DDevice* device, uint32_t blend) {
  device->draw.blend.src = BlendOf(blend);
}

void renderDeviceSetDestBlend(gpu::D3DDevice* device, uint32_t blend) {
  device->draw.blend.dst = BlendOf(blend);
}

void renderDeviceSetBlendOp(gpu::D3DDevice* device, uint32_t op) {
  device->draw.blend.op = BlendOpOf(op);
}

void renderDeviceSetSrcBlendAlpha(gpu::D3DDevice* device, uint32_t blend) {
  device->draw.blend.src_alpha = BlendOf(blend);
}

void renderDeviceSetDestBlendAlpha(gpu::D3DDevice* device, uint32_t blend) {
  device->draw.blend.dst_alpha = BlendOf(blend);
}

void renderDeviceSetBlendOpAlpha(gpu::D3DDevice* device, uint32_t op) {
  device->draw.blend.op_alpha = BlendOpOf(op);
}

void renderDeviceSetSeparateAlphaBlendEnable(gpu::D3DDevice* device, uint32_t enable) {
  device->draw.blend.separate_alpha = enable != 0;
}

// The occlusion queries: none is made (render_device_draw.h), so a model's visQuery stays 0 and the screen mask never
// begins, ends or reads one. Were one asked for anyway, its result would never be in, so no model is ever found hidden.
uint32_t renderDeviceCreateOcclusionQuery([[maybe_unused]] gpu::D3DDevice* device) {
  return 0;
}

void renderQueryBegin([[maybe_unused]] uint32_t query) {}

void renderQueryEnd([[maybe_unused]] uint32_t query) {}

uint32_t renderQueryGetData([[maybe_unused]] uint32_t query, [[maybe_unused]] uint32_t* data, [[maybe_unused]] uint32_t flags) {
  constexpr uint32_t kResultNotIn = 1;  // S_FALSE
  return kResultNotIn;
}

void ReleaseQuery([[maybe_unused]] uint32_t query) {}

}  // namespace detip::native::render
