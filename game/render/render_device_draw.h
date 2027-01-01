#pragma once

// render device draws, native: the game's own draws on its device (docs/native_device_draw.md). Outside the modules
// that build records of their own (models, ground, weather, particles, post, UI), the game drew a few things by hand:
// it set the D3D device's shaders, vertex declaration, textures and render states one call at a time, then wrote
// vertices into BeginVertices' space and ended them. The journal's backdrop (drawScreenRect) is one.
//
// Natively those calls keep what they set in the device record (gpu::D3DDevice::draw), as the console's device held it,
// and ending the vertices turns the draw into a record of the renderer (render/device/device_work.h): the shader pair
// the device holds becomes a program of the renderer's port of it, with the state, constants and texture the device
// holds. A shader pair without a port draws nothing and says so once. The record goes where the device draws: into
// its job's command buffer, or for the main device into the pass the scene's draw has open (renderDeviceSetMainPass).

#include <cstdint>
#include <memory>
#include <vector>

#include "render/render_types.h"

namespace detip::native::gpu {
struct D3DVertexBuffer;  // render_resources.h
}  // namespace detip::native::gpu

namespace detip::native::render {

// The game's own shaders and declarations its draw helpers set (the guest globals holding them, made at start up).
enum class renderShaderId : uint32_t {
  kNone,
  kIconVertexShader,        // 0x82BF2364: the text icon's
  kIconPixelShader,         // 0x82BF3E60
  kQuadVertexShader,        // 0x82BF2334 g_vsPosColourUv: the screen quad's
  kQuadPixelShader,         // 0x82BF3E80 g_psTexDiffuse
  kTessFactorVertexShader,  // 0x82BF2614 g_vsTessFactorMemexport
  kTessFactorPixelShader,   // 0x82BF3E30 g_psTessFactorDummy
  kScreenQuadVertexShader,  // 0x82BF2354 g_vsScreenQuad: oPos = v0 * c0..c3, the uv passed on
  kCopyPixelShader,         // 0x82BF3E50 g_psCopy: s0
  kPosColourVertexShader,   // 0x82BF2384 g_vsPosColour
  kColourPixelShader,       // 0x82BF3E20 g_psColour
  kSprite2dVertexShader,                // 0x82BF2344 g_vsSprite2d: oPos = (v0 * c0..c3) * c4..c7, the uv passed on
  kSpriteBillboardVertexShader,         // 0x82BF2664 g_vsSpriteBillboard
  kSpriteOrientedVertexShader,          // 0x82BF2654 g_vsSpriteOriented
  kSpriteBillboardMaskVertexShader,     // 0x82BF2684 g_vsSpriteBillboardMask
  kSpriteOrientedMaskVertexShader,      // 0x82BF2674 g_vsSpriteOrientedMask
  kTexC0PixelShader,                    // 0x82BF3E90 g_psTexC0: s0 * c0
  kSpritePixelShader,                   // 0x82BF4070 g_psSprite
  kSpriteMaskPixelShader,               // 0x82BF4080 g_psSpriteMask
  kAvatarShatterVertexShader,           // 0x82BF23C4 g_vsAvatarShatter: oPos = (v0.xyz * c4.w + c4.xyz, 1) * c0..c3
  kFlatDistortWorldVertexShader,        // 0x82BF26B4 g_vsFlatDistortWorld: the flat effects' in the world
  kFlatDistortWorldPixelShader,         // 0x82BF4130 g_psFlatDistortWorld
  kFlatDistortScreenVertexShader,       // 0x82BF26C4 g_vsFlatDistortScreen: the flat effects' on the screen
  kFlatDistortScreenPixelShader,        // 0x82BF4140 g_psFlatDistortScreen
  kLightPillarVertexShader,             // 0x82BF26A4 g_vsLightPillar: the reform effect's shafts
  kLightPillarPixelShader,              // 0x82BF4050 g_psLightPillar
  kLightShaftVertexShader,              // 0x82BF2704: the volumetric light shafts' (oPos = v0 * c0..c3, oT0 = v0 * c8..c11
                                        // with z the vertex's texcoord)
  kLightShaftPixelShader,               // 0x82BF40A0: the light's colour texture projected (oT0.xy / oT0.w), times oT0.z and c0
  kCount,
};
enum class renderDeclarationId : uint32_t {
  kNone,
  kScreenQuad,             // 0x82BF2C54 g_declScreenPosColorUv: float2 position, D3DCOLOR, float2 uv (the screen quad's
                           // and the text icon's)
  kTerrainPatch,           // 0x82BF2C94 g_declTerrainPatch
  kScreenPos3ColourUv,     // 0x82BF2CCC g_declScreenPos3ColorUv: float3 position, D3DCOLOR, float2 uv
  kPos3Colour,             // 0x82BF2C74 g_declPos3Colour: float3 position, D3DCOLOR
  kPos3Uv,                 // 0x82BF2C64 g_declPos3Uv: float3 position, float2 uv
  kSprite24,               // 0x82BF2CEC g_declSprite24: the 3D sprites' 24 byte vertex
  kSprite32,               // 0x82BF2CE4 g_declSprite32: the oriented sprites' 32 byte vertex
  kAvatarShatter,          // 0x82BF2C6C g_declAvatarShatter: a packed position and a FLOAT16_2 uv (8 bytes)
  kPos3UvColour2,          // 0x82BF2CDC g_declPos3UvColor2: float3 position, float2 uv, two D3DCOLORs (28 bytes)
  kPos3UvColour,           // 0x82BF2CD4 g_declPos3UvColor: float3 position, float2 uv, a D3DCOLOR (24 bytes)
  kLightShaft,             // 0x82BF2CF4: float3 position, a FLOAT1 texcoord (16 bytes; the light shafts' points, ml::mlVec4)
  kCount,
};

// g_declScreenPos3ColorUv's vertex as the game writes it (24 bytes): the colour a D3DCOLOR (alpha in the top byte).
struct renderScreenPos3ColourUv_s {
  float x, y, z;
  uint32_t colour;
  float u, v;
};
static_assert(sizeof(renderScreenPos3ColourUv_s) == 24);

// g_declScreenPosColorUv's vertex as the game writes it (20 bytes): the colour a D3DCOLOR (alpha in the top byte).
struct renderScreenPosColourUv_s {
  float x, y;
  uint32_t colour;
  float u, v;
};
static_assert(sizeof(renderScreenPosColourUv_s) == 20);

// g_declPos3Uv's vertex as the game writes it (20 bytes).
struct renderPos3Uv_s {
  float x, y, z;
  float u, v;
};
static_assert(sizeof(renderPos3Uv_s) == 20);

// g_declAvatarShatter's vertex as the game writes it (8 bytes): the position in a box as three unsigned normalised 10 bit
// fields (x in bits 0 to 9, y 10 to 19, z 20 to 29; the declaration's type 0x002A2087, read as three components, w 1),
// and the uv as two halves (FLOAT16_2).
struct renderAvatarShatterVertex_s {
  uint32_t position;
  uint16_t uv[2];
};
static_assert(sizeof(renderAvatarShatterVertex_s) == 8);

// g_declPos3UvColor2's vertex as the game writes it (28 bytes): the flat effects' quads, each colour a D3DCOLOR (alpha
// in the top byte).
struct renderPos3UvColour2_s {
  float x, y, z;
  float u, v;
  uint32_t colour0;
  uint32_t colour1;
};
static_assert(sizeof(renderPos3UvColour2_s) == 28);

// g_declPos3UvColor's vertex as the game writes it (24 bytes): the colour a D3DCOLOR (alpha in the top byte).
struct renderPos3UvColour_s {
  float x, y, z;
  float u, v;
  uint32_t colour;
};
static_assert(sizeof(renderPos3UvColour_s) == 24);

// The light shafts' vertex (0x82BF2CF4's, 16 bytes): a position and one texcoord, 1 on the shaft's far face and 0 on
// its near one (the w of the points meCreateFrustumPlanes writes).
struct renderLightShaftVertex_s {
  float x, y, z;
  float u;
};
static_assert(sizeof(renderLightShaftVertex_s) == 16);

// The primitive types of the game's draws (D3DPRIMITIVETYPE on the Xbox 360).
inline constexpr uint32_t kPrimitiveTriangleList = 4;
inline constexpr uint32_t kPrimitiveTriangleStrip = 6;
inline constexpr uint32_t kPrimitiveQuadList = 13;

// The samplers a device draw may bind.
inline constexpr uint32_t kDeviceDrawSamplers = 16;

// What the game set on its device for the draws it makes by hand (D3DDevice's shader, declaration, texture and render
// state words). The defaults are the state drawCommonResetStateNoBlock leaves: alpha blending, the alpha test above
// 5 / 255, Z on with writes.
struct renderDeviceDrawState_s {
  renderShaderId vertexShader = renderShaderId::kNone;
  renderShaderId pixelShader = renderShaderId::kNone;
  renderDeclarationId declaration = renderDeclarationId::kNone;
  TextureRef textures[kDeviceDrawSamplers];
  BlendState blend{true, Blend::kSrcAlpha, Blend::kInvSrcAlpha};
  bool spriteBlend = false;  // the colour control word's 0x10 bit, which the sprites set
  bool alphaTest = true;     // the colour control word's 0x8 bit
  float alphaReference = 5.0f / 255.0f;
  Compare alphaFunc = Compare::kGreater;
  bool depthEnable = true;   // the depth enable word (+11876)
  bool depthTest = true;     // the depth control word's 0x2 bit
  bool depthWrite = true;    // its 0x4 bit
  Compare depthFunc = Compare::kLessEqual;  // its 0x70 bits
  uint32_t stencilMode = 0;  // the low three bits of +10568
  // The stencil the game sets by hand in RB_DEPTHCONTROL (+10548) and beside it: on (bit 0, with the word at +11880),
  // its compare (bits 8 to 10), its operations on a fail, a pass and a Z fail (11 to 13, 14 to 16, 17 to 19) and its
  // reference (the byte at +10499); and the colour write mask (+11860, with the low four bits of +10460).
  StencilState stencil;
  uint8_t colourWriteMask = kWriteAll;
  // While set, the models the device draws take its stencil, colour writes and depth in place of their pass's
  // (renderDeviceSetModelsTakeState).
  bool modelsTakeState = false;
  // The vertex shader constants the game set (c0 to c255).
  float vertexShaderConstants[256][4] = {};
  // Stream 0 (SetStreamSource): the vertex buffer the next DrawVertices reads, where in it its vertices start and
  // their stride.
  const gpu::D3DVertexBuffer* streamBuffer = nullptr;
  uint32_t streamOffset = 0;
  uint32_t streamStride = 0;
  // The vertices begun (BeginVertices, or copied from stream 0 by DrawVertices): their primitive type and stride, and
  // the space the game writes them into.
  uint32_t primitive = 0;
  uint32_t stride = 0;
  uint32_t count = 0;
  std::vector<uint8_t> vertices;
  // Where the main device's draws go (renderDeviceSetMainPass): a pass of the open frame, kCount for none.
  PassId mainPass = PassId::kCount;
};

}  // namespace detip::native::render

namespace detip::native::gpu {

// The game's shaders and declarations as handles: each names the renderer's port of it (renderGetVertexShader and its
// kin give the one for an id).
struct D3DVertexShader {
  render::renderShaderId id;
};
struct D3DPixelShader {
  render::renderShaderId id;
};
struct D3DVertexDeclaration {
  render::renderDeclarationId id;
};

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// D3DDevice_SetTexture(device, sampler, header, samplerMask) (0x8265C530): frame `frame` of the texture bound on the
// sampler for the device's next draws by hand. (As in db_pending.h.)
void renderDeviceSetTexture(gpu::D3DDevice* device, uint32_t sampler, TextureId texture, uint32_t frame, uint64_t samplerMask);

// Native only. The stencil and colour write words the original writes by hand (see renderDeviceDrawState_s): on, its
// compare (D3DCMPFUNC), its operations (D3DSTENCILOP on the Xbox 360, the renderer's StencilOp as it is), its reference,
// and the colour write mask (D3DCOLORWRITEENABLE's four bits).
void renderDeviceSetStencilEnable(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetStencilFunc(gpu::D3DDevice* device, uint32_t func);
void renderDeviceSetStencilFail(gpu::D3DDevice* device, uint32_t op);
void renderDeviceSetStencilZFail(gpu::D3DDevice* device, uint32_t op);
void renderDeviceSetStencilPass(gpu::D3DDevice* device, uint32_t op);
void renderDeviceSetStencilRef(gpu::D3DDevice* device, uint32_t reference);
void renderDeviceSetColourWriteMask(gpu::D3DDevice* device, uint32_t mask);

// Native only. Whether the models the device draws from here on take its stencil, colour writes and depth instead of
// their pass's: the original's models drew with whatever the device held, and a caller that set the device for them
// (the water container) turns this on around its draws.
void renderDeviceSetModelsTakeState(gpu::D3DDevice* device, uint32_t on);

// Native only. The alpha test's compare (D3DCMPFUNC, the colour control word's low three bits), which the original
// writes by hand (the disintegrate effect's draw set up, GREATER).
void renderDeviceSetAlphaFunc(gpu::D3DDevice* device, uint32_t func);

// Native only. How the sampler reads its texture (the address and filter words the original writes into the sampler's
// fetch constant by hand).
void renderDeviceSetSampling(gpu::D3DDevice* device, uint32_t sampler, Sampling sampling);

// Native only. The scene's colour bound on the sampler (the original's g_sceneColorTex, which the flat effects read):
// the renderer's copy of it the device's pass may read, kSceneColourCopy in the passes that draw into the main surface
// (stage 1's flat effects draw after it is copied) and kSceneColour in those that draw into the post surface (stage 4).
void renderDeviceSetSceneColourTexture(gpu::D3DDevice* device, uint32_t sampler, Sampling sampling);

// Native only. The render state drawCommonResetStateNoBlock (0x82202BD8) puts back on the device: the blend (source
// alpha, one less source alpha, added, on), the alpha test on above 5 / 255, the stencil mode 0, no shaders, no vertex
// declaration, no textures, and the depth words of Z mode 1 (tested and written). The original leaves the samplers'
// address words as they were; natively every sampler goes back to the sampling the device's draws by hand start from.
void renderDeviceResetState(gpu::D3DDevice* device);

// Native only. The device's stencil, colour writes and depth as a model record takes them, the compare turned to the
// scene's reversed sense when the game's depth is not (reversedDepth 0, the floatingPointDepth of the view captured for
// the job: the main thread turns the video workspace's own word off for its UI while the jobs still record); nothing
// (off) unless renderDeviceSetModelsTakeState is on.
namespace models {
struct ModelDeviceState;
}  // namespace models
void renderDeviceModelState(const gpu::D3DDevice* device, uint32_t reversedDepth, models::ModelDeviceState* out);

// Native only. D3DDevice_EndVertices, which the original inlines after writing the vertices BeginVertices gave: the
// vertices drawn with what the device holds (render_device_draw.cpp).
void renderDeviceEndVertices(gpu::D3DDevice* device);

// Native only. A record of the renderer's added where the device draws: its job's command buffer, or for the main
// device the pass renderDeviceSetMainPass opened; dropped outside both. For draws the game made with render targets
// of its own (the screen blur), which the renderer's own records carry.
class Work;
void renderDeviceAddWork(gpu::D3DDevice* device, std::shared_ptr<const Work> work);

// Native only. The pass of the open frame the main device's draws go into from here on (the scene's draw sets kOpaque
// around its controllers' draws before the opaque models); kCount for none, which drops them.
void renderDeviceSetMainPass(gpu::D3DDevice* device, PassId pass);

// Occlusion queries, by the renderer's query handle (a model's visQuery): D3DDevice_CreateQuery(device,
// D3DQUERYTYPE_OCCLUSION), the query's Issue(D3DISSUE_BEGIN) and Issue(D3DISSUE_END), GetData into four words (S_OK, 0,
// once the result is in; the visible samples the fourth word less the third) and D3DQuery_Release (0x82669800).
// Natively no query is made (docs/native_device_draw.md, the occlusion queries): the console's answers fed the
// simulation (a model found hidden costs a libcmt::rand() call), and real GPU answers read a frame late would make the
// random stream, and so the replays, depend on the GPU, the backend and the timing.
uint32_t renderDeviceCreateOcclusionQuery(gpu::D3DDevice* device);
void renderQueryBegin(uint32_t query);
void renderQueryEnd(uint32_t query);
uint32_t renderQueryGetData(uint32_t query, uint32_t* data, uint32_t flags);
void ReleaseQuery(uint32_t query);

}  // namespace detip::native::render
