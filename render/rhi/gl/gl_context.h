#pragma once

// The OpenGL backend's context (docs/native_rhi.md 7): made through SDL on the window for a tier, its functions loaded,
// what the driver offers read once, the driver's debug messages into the log, and what the player is told about the
// tier.
//
// Two tiers, one backend:
//
// * Driver::kOpenGL43: an OpenGL 4.3 core context. Separate vertex formats, image copies, immutable texture storage,
//   storage buffers (the blend shapes), indirect draws, per target blending.
// * Driver::kOpenGL33: an OpenGL 3.3 core context, and none of the 4.3 tier's paths even on a newer driver: vertex
//   formats set by pointer, copies by blits, textures made level by level, one blend function for every target, and no
//   storage buffers, so no blend shapes.
//
// On both, where the driver offers them (an OpenGL 3.3 card's current driver often does, as extensions): frame memory
// persistently mapped (glBufferStorage, 4.4), else handed over with glBufferSubData before each draw; Direct3D's depth
// range (glClipControl, 4.5), else the shaders' fixup into OpenGL's. BC1 to BC3 need EXT_texture_compression_s3tc (BC4
// and BC5 are core), BC7 needs BPTC (core in 4.2 or its extension), the debug messages KHR_debug (core in 4.3). For
// tests, DETIP_GL_DISABLE=buffer_storage,clip_control makes the backend do without the first two.
//
// The context is current on one thread at a time (MakeCurrent, ReleaseCurrent). On Apple's systems OpenGL stops at 4.1
// (deprecated, no compute, no storage buffers), so a Mac runs the 3.3 tier at best, and needs a forward compatible
// context (asked for there); iOS has OpenGL ES 3.0 only, which this backend does not make yet.

#include <string>

#include "render/rhi/gl/gl_loader.h"
#include "render/rhi/rhi.h"

struct SDL_Window;
struct SDL_GLContextState;

namespace detip::native::render::rhi::gl {

// What the context offers the device.
struct Capabilities {
  bool core43 = false;              // the 4.3 tier's paths
  bool persistent_mapping = false;  // glBufferStorage: frame memory written where the GPU reads it
  bool clip_control = false;        // glClipControl: Direct3D's depth range without the shaders' fixup
  bool vertex_storage = false;      // 8 storage buffers in the vertex stage
  bool s3tc = false;                // BC1, BC2, BC3
  bool bptc = false;                // BC7
  bool astc = false;
  bool debug_output = false;        // KHR_debug
  GLint uniform_alignment = 256;    // GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT
  int major = 0;
  int minor = 0;
  std::string version;   // GL_VERSION
  std::string renderer;  // GL_RENDERER
};

class Context {
 public:
  Context() = default;
  ~Context();
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

  // A context of the tier on the window, current on this thread, its functions loaded. False with `why` for the player
  // when the window, the driver or the card cannot give it; nothing is left made then.
  bool Create(SDL_Window* window, Driver tier, bool validation, std::string* why);
  void Destroy();

  void MakeCurrent();
  void ReleaseCurrent();
  void SetSwapInterval(bool vsync);
  void Swap();

  const Capabilities& caps() const { return caps_; }
  // The tier's notice for the player (rhi.h DeviceNotice): a short warning for 4.3, the detailed list of what is lost
  // for 3.3, and on either anything this card lacks besides. `asked` when --render-driver asked for the tier.
  DeviceNotice Notice(Driver tier, bool asked) const;

 private:
  bool ReadCapabilities(Driver tier, bool validation, std::string* why);

  SDL_Window* window_ = nullptr;
  SDL_GLContextState* context_ = nullptr;
  Capabilities caps_;
};

}  // namespace detip::native::render::rhi::gl
