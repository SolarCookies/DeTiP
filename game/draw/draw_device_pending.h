#pragma once

// draw, native: the render device interface the draw helpers, the render manager, the diggable surface and the effects
// of the wave 4 draw group call (docs/native_renderer.md). Declared only: the renderer gives each call a meaning of its
// own. Where the original wrote a field of the D3D device and marked its state group dirty, one call stands for the
// write and its dirty mark; where it called the D3D runtime, one call stands for that call. Each says what it stands
// for.

#include <cstdint>

#include "game/render/render_device_draw.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbMemTable_s;  // a model's memory table: its GPU data by lookup

}  // namespace detip::native::db

namespace detip::native::gpu {

struct D3DDevice;             // the Direct3D device
struct D3DIndexBuffer;        // an index buffer of the GPU layer
struct D3DPixelShader;        // a pixel shader
struct D3DTexture;            // a texture of the GPU layer
struct D3DVertexBuffer;       // a vertex buffer of the GPU layer
struct D3DVertexDeclaration;  // a vertex declaration
struct D3DVertexShader;       // a vertex shader

}  // namespace detip::native::gpu

namespace detip::native::render {

// The device the game draws with (D3DDevice_83DBD520). (As in the other pending headers.)
gpu::D3DDevice* renderGetDevice();

// The game's own shaders and declarations the draw helpers set (renderShaderId and renderDeclarationId,
// game/render/render_device_draw.h).
gpu::D3DVertexShader* renderGetVertexShader(renderShaderId id);
gpu::D3DPixelShader* renderGetPixelShader(renderShaderId id);
gpu::D3DVertexDeclaration* renderGetVertexDeclaration(renderDeclarationId id);

// Shader constants. D3DDevice_SetVertexShaderConstantFN(device, start, constants, count, groups) and the pixel
// shader's constants the original writes field by field (device +6016 on, the dirty groups at +8): count float4s from
// start, marked to send.
void renderDeviceSetVertexShaderConstantF(gpu::D3DDevice* device, uint32_t start, const float* constants, uint32_t count);
void renderDeviceSetPixelShaderConstantF(gpu::D3DDevice* device, uint32_t start, const float* constants, uint32_t count);
// A vertex shader constant written as four raw words (the memexport stream constant, c255), marked to send.
void renderDeviceSetVertexShaderConstantWords(gpu::D3DDevice* device, uint32_t index, const uint32_t* words);

// Shaders, declarations and streams: D3DDevice_SetVertexShader, D3DDevice_SetPixelShader, the vertex declaration word
// (device +11820, dirty 0x80000), D3DDevice_SetStreamSource, D3DDevice_DrawVertices, D3DDevice_BeginVertices (the
// vertex space of count vertices of stride bytes, null when there is none).
void renderDeviceSetVertexShader(gpu::D3DDevice* device, gpu::D3DVertexShader* shader);
void renderDeviceSetPixelShader(gpu::D3DDevice* device, gpu::D3DPixelShader* shader);
void renderDeviceSetVertexDeclaration(gpu::D3DDevice* device, gpu::D3DVertexDeclaration* declaration);
void renderDeviceSetStreamSource(gpu::D3DDevice* device, uint32_t stream, gpu::D3DVertexBuffer* buffer, uint32_t offset, uint32_t stride);
void renderDeviceDrawVertices(gpu::D3DDevice* device, uint32_t primitive, uint32_t start, uint32_t count);
void* renderDeviceBeginVertices(gpu::D3DDevice* device, uint32_t primitive, uint32_t count, uint32_t stride);

// Memexport: D3DDevice_BeginExport and D3DDevice_EndExport over a buffer.
void renderDeviceBeginExport(gpu::D3DDevice* device, uint32_t index, gpu::D3DVertexBuffer* buffer, uint32_t flags);
void renderDeviceEndExport(gpu::D3DDevice* device, uint32_t index, gpu::D3DVertexBuffer* buffer, uint32_t flags);

// The depth and stencil words the original writes by hand (the depth control word at device +10548: 0x2 the test,
// 0x4 the write, 0x70 the compare function; the depth enable word at +11876; the low three bits of the word at +10568,
// which stage 1 calls the stencil mode; the depth buffer set at +12456), each marked dirty as the original marks it.
void renderDeviceSetDepthTest(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetDepthWrite(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetDepthFunc(gpu::D3DDevice* device, uint32_t func);
void renderDeviceSetDepthEnable(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetStencilMode(gpu::D3DDevice* device, uint32_t mode);
uint32_t renderDeviceHasDepthBuffer(const gpu::D3DDevice* device);

// The blend words: the alpha test bit (0x8 of the colour control word at +10556) and the sprites' bit (0x10), the
// alpha reference (+10500), and the D3D runtime's D3D_SetAlphaBlendEnable, D3D_SetSrcBlend (0x82655D80),
// D3D_SetDestBlend, D3D_SetBlendOp, render_D3DRS_SRCBLENDALPHA, render_D3DRS_DESTBLENDALPHA, D3D_SetBlendOpAlpha and
// D3D_SetSeparateAlphaBlendEnable.
void renderDeviceSetAlphaTestEnable(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetSpriteBlendBit(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetAlphaRef(gpu::D3DDevice* device, float reference);
void renderDeviceSetAlphaBlendEnable(gpu::D3DDevice* device, uint32_t enable);
void renderDeviceSetSrcBlend(gpu::D3DDevice* device, uint32_t blend);
void renderDeviceSetDestBlend(gpu::D3DDevice* device, uint32_t blend);
void renderDeviceSetBlendOp(gpu::D3DDevice* device, uint32_t op);
void renderDeviceSetSrcBlendAlpha(gpu::D3DDevice* device, uint32_t blend);
void renderDeviceSetDestBlendAlpha(gpu::D3DDevice* device, uint32_t blend);
void renderDeviceSetBlendOpAlpha(gpu::D3DDevice* device, uint32_t op);
void renderDeviceSetSeparateAlphaBlendEnable(gpu::D3DDevice* device, uint32_t enable);

// D3DDevice_SetGammaRamp(device, flags, ramp): the display's gamma ramp, 256 red, then green, then blue entries.
void renderDeviceSetGammaRamp(gpu::D3DDevice* device, uint32_t flags, const uint16_t* ramp);

// Resources. The vertex and index buffer creation the original inlines (a header and physical data, null when either
// allocation fails; common and sizeWord the header's words as the original fills them), D3DDevice_CreateTexture, and
// D3DResource_Release.
gpu::D3DVertexBuffer* renderCreateVertexBuffer(uint32_t bytes, uint32_t common, uint32_t sizeWord);
gpu::D3DIndexBuffer* renderCreateIndexBuffer(uint32_t bytes);
gpu::D3DTexture* renderCreateTexture(uint32_t width, uint32_t height, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool);
void renderReleaseVertexBuffer(gpu::D3DVertexBuffer* buffer);
void renderReleaseIndexBuffer(gpu::D3DIndexBuffer* buffer);
void renderReleaseTexture(gpu::D3DTexture* texture);
// Native only. The render texture the GPU draws a texture into (render_resources.h, D3DTexture::gpu), made at the first
// call; none before the device runs.
TextureId renderTextureGetDrawTarget(gpu::D3DTexture* texture);

// An index buffer header over a vertex buffer's memory (glMemAlloc'd, XGSetIndexBufferHeader(bytes, usage, format, 0,
// 0, header), then XGOffsetResourceAddress at the buffer's locked data), freed with glMemFree, not released.
gpu::D3DIndexBuffer* renderCreateIndexBufferOver(gpu::D3DVertexBuffer* buffer, uint32_t bytes, uint32_t usage, uint32_t format);
void renderFreeIndexBufferOver(gpu::D3DIndexBuffer* buffer);

// D3D_LockResource over a whole buffer (the data for the CPU to write) and the unlock (D3D_UnlockResource or the
// inlined unlock, which flushes the written range), and an index buffer's GPU address as its lock returns it.
void* renderLockVertexBuffer(gpu::D3DVertexBuffer* buffer);
void renderUnlockVertexBuffer(gpu::D3DVertexBuffer* buffer);
uint16_t* renderLockIndexBuffer(gpu::D3DIndexBuffer* buffer);
void renderUnlockIndexBuffer(gpu::D3DIndexBuffer* buffer);
uint32_t renderIndexBufferGetGpuAddress(gpu::D3DIndexBuffer* buffer);

// D3D_LockSurface of a texture's top level (its pitch and a handle of its locked texels) and the unlock; the host
// memory a locked texel handle stands for. The texels keep the console's tiled layout (32 bit texels, the width
// folded to a multiple of 32), which the renderer untiles.
void renderLockTextureSurface(gpu::D3DTexture* texture, int32_t* pitch, uint32_t* bits);
void renderUnlockTexture(gpu::D3DTexture* texture);
uint8_t* renderLockedTexels(uint32_t bits);


// A loaded model's GPU data: the GPU address dbMemTableGetPhysicalAddressFromLookup gives a memory table lookup (the
// word the vertex and index fetches take), and a pixel shader node's shader given its 40 byte D3D header (common word
// 7, one reference, no fence, the dirty range 0xFFFF0000, the microcode).
uint32_t renderMemTableGetGpuAddress(const db::dbMemTable_s* table, uint32_t lookup);
void renderPixelShaderInitHeader(gpu::D3DPixelShader* shader, const void* microcode);

}  // namespace detip::native::render
