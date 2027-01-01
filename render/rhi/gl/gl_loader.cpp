// The OpenGL function pointers (gl_loader.h) and their loading through SDL.

#include "render/rhi/gl/gl_loader.h"

#include <SDL3/SDL_video.h>

namespace detip::native::render::rhi::gl {

#define DETIP_GL_DEFINE(type, name) type name = nullptr;
DETIP_GL_CORE33(DETIP_GL_DEFINE)
DETIP_GL_CORE43(DETIP_GL_DEFINE)
DETIP_GL_OPTIONAL(DETIP_GL_DEFINE)
#undef DETIP_GL_DEFINE

namespace {

// One function by name into its pointer; false when the driver has none.
template <typename Function>
bool Load(Function& function, const char* name) {
  function = reinterpret_cast<Function>(SDL_GL_GetProcAddress(name));
  return function != nullptr;
}

}  // namespace

bool LoadFunctions(bool core43, std::string* missing) {
  missing->clear();
#define DETIP_GL_REQUIRED(type, name) if (!Load(name, #name) && missing->empty()) { *missing = #name; }
  DETIP_GL_CORE33(DETIP_GL_REQUIRED)
  if (core43) {
    DETIP_GL_CORE43(DETIP_GL_REQUIRED)
  }
#undef DETIP_GL_REQUIRED
  if (!core43) {
    // A driver hands out pointers for functions a context of a lower version may not call: none is kept.
#define DETIP_GL_CLEAR(type, name) name = nullptr;
    DETIP_GL_CORE43(DETIP_GL_CLEAR)
#undef DETIP_GL_CLEAR
  }
#define DETIP_GL_LOAD_OPTIONAL(type, name) Load(name, #name);
  DETIP_GL_OPTIONAL(DETIP_GL_LOAD_OPTIONAL)
#undef DETIP_GL_LOAD_OPTIONAL
  return missing->empty();
}

}  // namespace detip::native::render::rhi::gl
