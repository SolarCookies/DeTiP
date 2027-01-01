#pragma once

// The interface's descriptions as SDL GPU's (rhi.h to SDL_gpu.h), one function a kind.

#include <SDL3/SDL_gpu.h>

#include "render/rhi/rhi.h"

namespace detip::native::render::rhi::sdlgpu {

SDL_GPUTextureFormat ToSdl(Format format);
Format FromSdl(SDL_GPUTextureFormat format);
SDL_GPUVertexElementFormat ToSdl(VertexFormat format);
SDL_GPUCompareOp ToSdl(Compare compare);
SDL_GPUStencilOp ToSdl(StencilOp op);
SDL_GPUBlendFactor ToSdl(BlendFactor factor);
SDL_GPUBlendOp ToSdl(BlendOp op);
SDL_GPUFilter ToSdl(Filter filter);
SDL_GPUSamplerAddressMode ToSdl(Address address);
SDL_GPUPrimitiveType ToSdl(Primitive primitive);
SDL_GPUCullMode ToSdl(CullMode cull);
SDL_GPUFrontFace ToSdl(FrontFace front);
SDL_GPULoadOp ToSdl(LoadOp load);
SDL_GPUTextureType ToSdl(TextureType type);
SDL_GPUTextureUsageFlags TextureUsageToSdl(uint8_t usage);
SDL_GPUBufferUsageFlags BufferUsageToSdl(uint8_t usage);
SDL_GPUStencilOpState ToSdl(const StencilFace& face);
SDL_GPUColorTargetBlendState ToSdl(const BlendTarget& blend);

}  // namespace detip::native::render::rhi::sdlgpu
