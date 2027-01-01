#pragma once

// The backend registry (docs/native_rhi.md 7): what a backend module gives the interface, and the list of the modules
// the build holds.
//
// Each backend folder (rhi/<name>/backend.cmake) defines `const BackendEntry& <name>::Backend()` once. The build writes
// the list of the folders it compiled in (DETIP_RHI_BACKENDS, in fallback order) into rhi_backend_list.h, so a backend
// joins or leaves a platform's build by CMake alone. Device::Create (rhi.cpp) walks the list, each backend's drivers in
// the backend's own order, and takes the first device made: Vulkan, then Direct3D 12 (Metal on Apple's systems), then
// OpenGL 4.3, then OpenGL 3.3. The Switch's build holds deko3d alone.

#include <memory>
#include <span>
#include <string>

#include "render/rhi/rhi.h"
#include "render/rhi/rhi_backend_list.h"

namespace detip::native::render::rhi {

struct BackendEntry {
  // The folder's name ("sdlgpu", "gl"), for the log.
  const char* name = "";
  // The drivers it can run on here, in the order it tries them.
  std::span<const Driver> drivers;
  // Whether it draws through an OpenGL context on the window, which SDL makes only on a window made for OpenGL.
  bool opengl_window = false;
  // A device on `driver`, or null with `why` saying for the player why it cannot run here ("the graphics card or its
  // driver does not support it", ...). Called on the thread that owns the window.
  std::unique_ptr<Device> (*create)(const Surface& surface, const DeviceOptions& options, Driver driver, std::string* why) = nullptr;
};

#define DETIP_RHI_DECLARE_BACKEND(name) namespace name { const BackendEntry& Backend(); }
DETIP_RHI_BACKEND_LIST(DETIP_RHI_DECLARE_BACKEND)
#undef DETIP_RHI_DECLARE_BACKEND

}  // namespace detip::native::render::rhi
