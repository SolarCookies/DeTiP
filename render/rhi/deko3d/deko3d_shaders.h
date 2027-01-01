#pragma once

// Compiled shaders on deko3d: DKSH files from uam (docs/native_rhi.md 7.5).

#include <cstdint>
#include <span>
#include <string_view>

#include "render/rhi/deko3d/deko3d_memory.h"

namespace detip::native::render::rhi::deko3d {

// The memory each group of the GPU's threads has for registers that do not fit (DkQueueMaker::perWarpScratchMemorySize):
// twice the most any of the renderer's shaders asks for. LoadShader refuses one that asks for more.
constexpr uint32_t kScratchBytesPerWarp = 4096;

// A DKSH file's program: its code copied into `code`, the shader made in `shader`. False (logged) when the file is no
// DKSH, needs what the queue does not have, or does not fit in memory. Its code reaches the GPU with the next submit
// whose shader cache is invalidated.
bool LoadShader(MemoryPool& pool, std::string_view entry, std::span<const uint8_t> file, DkShader* shader, Memory* code);

}  // namespace detip::native::render::rhi::deko3d
