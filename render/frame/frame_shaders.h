#pragma once

// Where the renderer's compiled shaders are: each entry point as files of its own in `shaders` beside the program,
// `<Entry>.dxil`, `<Entry>.spv` or `<Entry>.msl` with `<Entry>.meta` (render/CMakeLists.txt). The device reads the
// format its backend loads at an entry's first use (rhi.h, Device::GetShader).
//
// Files rather than headers compiled into the program, so that every source compiles without a build tree (the native
// check), and so that one build serves every driver a backend may pick at run time.

#include <filesystem>

namespace detip::native::render::frame {

// The folder the build puts the shaders in: `shaders` beside the running program.
std::filesystem::path DefaultShaderFolder();

}  // namespace detip::native::render::frame
