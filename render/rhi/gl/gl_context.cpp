// The OpenGL backend's context, its capabilities, its debug messages and its notice (gl_context.h).

#include "render/rhi/gl/gl_context.h"

#include <algorithm>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include "render/render_log.h"

namespace detip::native::render::rhi::gl {

namespace {

// What the renderer needs of any context, whatever its tier: 16 textures a stage and the backend's scratch unit past
// the 32 the two stages bind, 4 uniform blocks a stage of up to the skinned palette's size, 16 vertex attributes, 4
// colour targets.
struct Limit {
  GLenum name;
  GLint least;
  const char* what;
};

constexpr Limit kLimits[] = {
    {GL_MAX_TEXTURE_IMAGE_UNITS, 16, "fragment texture units"},
    {GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS, 16, "vertex texture units"},
    {GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, 33, "texture units"},
    {GL_MAX_VERTEX_UNIFORM_BLOCKS, 4, "vertex uniform blocks"},
    {GL_MAX_FRAGMENT_UNIFORM_BLOCKS, 4, "fragment uniform blocks"},
    {GL_MAX_UNIFORM_BLOCK_SIZE, 16384, "bytes of a uniform block"},
    {GL_MAX_VERTEX_ATTRIBS, 16, "vertex attributes"},
    {GL_MAX_DRAW_BUFFERS, 4, "colour targets"},
};

// The debug messages: each message id logged its first few times, then counted silently, so a message a driver sends
// every draw does not drown the log.
constexpr uint32_t kDebugRepeats = 5;
std::mutex gDebugMutex;
std::unordered_map<GLuint, uint32_t> gDebugSeen;

const char* DebugSource(GLenum source) {
  switch (source) {
    case GL_DEBUG_SOURCE_API: return "api";
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM: return "window system";
    case GL_DEBUG_SOURCE_SHADER_COMPILER: return "shader compiler";
    case GL_DEBUG_SOURCE_THIRD_PARTY: return "third party";
    case GL_DEBUG_SOURCE_APPLICATION: return "application";
    default: return "other";
  }
}

const char* DebugType(GLenum type) {
  switch (type) {
    case GL_DEBUG_TYPE_ERROR: return "error";
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: return "deprecated";
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR: return "undefined behaviour";
    case GL_DEBUG_TYPE_PORTABILITY: return "portability";
    case GL_DEBUG_TYPE_PERFORMANCE: return "performance";
    case GL_DEBUG_TYPE_MARKER: return "marker";
    default: return "other";
  }
}

const char* DebugSeverity(GLenum severity) {
  switch (severity) {
    case GL_DEBUG_SEVERITY_HIGH: return "high";
    case GL_DEBUG_SEVERITY_MEDIUM: return "medium";
    case GL_DEBUG_SEVERITY_LOW: return "low";
    default: return "notification";
  }
}

void APIENTRY OnDebugMessage(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* user) {
  uint32_t seen = 0;
  {
    std::lock_guard lock(gDebugMutex);
    seen = ++gDebugSeen[id];
  }
  if (seen > kDebugRepeats) {
    return;
  }
  const std::string_view text(message, length > 0 ? size_t(length) : std::string_view(message).size());
  const char* more = seen == kDebugRepeats ? " (further ones with this id are not logged)" : "";
  if (type == GL_DEBUG_TYPE_ERROR || severity == GL_DEBUG_SEVERITY_HIGH) {
    LogError("gl: debug {} {} {} {}: {}{}", DebugSource(source), DebugType(type), DebugSeverity(severity), id, text, more);
  } else {
    LogWarn("gl: debug {} {} {} {}: {}{}", DebugSource(source), DebugType(type), DebugSeverity(severity), id, text, more);
  }
}

// For tests of the paths a card without them takes: DETIP_GL_DISABLE names optional features (buffer_storage,
// clip_control, by commas) the backend then does without.
bool DisabledForTest(std::string_view feature) {
  const char* disabled = SDL_getenv("DETIP_GL_DISABLE");
  std::string_view list = disabled ? disabled : "";
  while (!list.empty()) {
    const size_t comma = list.find(',');
    if (list.substr(0, comma) == feature) {
      return true;
    }
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  return false;
}

const char* String(GLenum name) {
  const auto* text = reinterpret_cast<const char*>(glGetString(name));
  return text ? text : "";
}

}  // namespace

Context::~Context() {
  Destroy();
}

bool Context::Create(SDL_Window* window, Driver tier, bool validation, std::string* why) {
  const bool core43 = tier == Driver::kOpenGL43;
  if ((SDL_GetWindowFlags(window) & SDL_WINDOW_OPENGL) == 0) {
    *why = "the window was not made for OpenGL";
    return false;
  }
  window_ = window;
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, core43 ? 4 : 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  int flags = validation ? SDL_GL_CONTEXT_DEBUG_FLAG : 0;
#if defined(__APPLE__)
  flags |= SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG;  // macOS makes core contexts only so
#endif
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, flags);
  SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
  context_ = SDL_GL_CreateContext(window);
  if (!context_) {
    *why = std::string("no OpenGL ") + (core43 ? "4.3" : "3.3") + " core context: " + SDL_GetError();
    return false;
  }
  std::string missing;
  if (!LoadFunctions(core43, &missing)) {
    *why = "the driver has no " + missing;
    Destroy();
    return false;
  }
  if (!ReadCapabilities(tier, validation, why)) {
    Destroy();
    return false;
  }
  return true;
}

void Context::Destroy() {
  if (context_) {
    SDL_GL_MakeCurrent(window_, nullptr);
    SDL_GL_DestroyContext(context_);
    context_ = nullptr;
  }
}

void Context::MakeCurrent() {
  if (!SDL_GL_MakeCurrent(window_, context_)) {
    LogError("gl: the context could not be made current: {}", SDL_GetError());
  }
}

void Context::ReleaseCurrent() {
  SDL_GL_MakeCurrent(window_, nullptr);
}

void Context::SetSwapInterval(bool vsync) {
  if (!SDL_GL_SetSwapInterval(vsync ? 1 : 0)) {
    LogWarn("gl: the swap interval could not be set: {}", SDL_GetError());
  }
}

void Context::Swap() {
  SDL_GL_SwapWindow(window_);
}

bool Context::ReadCapabilities(Driver tier, bool validation, std::string* why) {
  caps_ = {};
  caps_.core43 = tier == Driver::kOpenGL43;
  glGetIntegerv(GL_MAJOR_VERSION, &caps_.major);
  glGetIntegerv(GL_MINOR_VERSION, &caps_.minor);
  caps_.version = String(GL_VERSION);
  caps_.renderer = String(GL_RENDERER);
  const int need_major = caps_.core43 ? 4 : 3;
  if (caps_.major * 10 + caps_.minor < need_major * 10 + 3) {
    *why = "the driver made OpenGL " + std::to_string(caps_.major) + "." + std::to_string(caps_.minor) + " only";
    return false;
  }
  for (const Limit& limit : kLimits) {
    GLint value = 0;
    glGetIntegerv(limit.name, &value);
    if (value < limit.least) {
      *why = "the card has " + std::to_string(value) + " " + limit.what + ", fewer than the " + std::to_string(limit.least) + " needed";
      return false;
    }
  }

  std::unordered_set<std::string> extensions;
  GLint count = 0;
  glGetIntegerv(GL_NUM_EXTENSIONS, &count);
  for (GLint i = 0; i < count; ++i) {
    if (const auto* name = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, GLuint(i)))) {
      extensions.insert(name);
    }
  }
  const auto has = [&](const char* name) { return extensions.contains(name); };
  const int version = caps_.major * 10 + caps_.minor;
  caps_.s3tc = has("GL_EXT_texture_compression_s3tc");
  caps_.bptc = version >= 42 || has("GL_ARB_texture_compression_bptc");
  caps_.astc = has("GL_KHR_texture_compression_astc_ldr");
  caps_.debug_output = (version >= 43 || has("GL_KHR_debug")) && glDebugMessageCallback && glDebugMessageControl;
  // Both tiers write frame memory in place and keep Direct3D's depth range where the driver offers it (drivers of
  // OpenGL 3.3 cards often have both as extensions); the 4.3 features themselves the 3.3 tier never uses.
  caps_.persistent_mapping = (version >= 44 || has("GL_ARB_buffer_storage")) && glBufferStorage && !DisabledForTest("buffer_storage");
  caps_.clip_control = (version >= 45 || has("GL_ARB_clip_control")) && glClipControl && !DisabledForTest("clip_control");
  if (caps_.core43) {
    GLint blocks = 0;
    glGetIntegerv(GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS, &blocks);
    caps_.vertex_storage = blocks >= GLint(kMaxStorageSlots);
  }
  glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &caps_.uniform_alignment);
  caps_.uniform_alignment = std::max(caps_.uniform_alignment, 16);

  if (validation) {
    if (caps_.debug_output) {
      glEnable(GL_DEBUG_OUTPUT);
      glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
      glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
      glDebugMessageCallback(OnDebugMessage, nullptr);
      LogInfo("gl: the driver's debug messages go to the log (KHR_debug, a debug context)");
    } else {
      LogWarn("gl: --render-validation asked, but the driver has no KHR_debug: no debug messages");
    }
  }
  LogInfo("gl: {} on {} (OpenGL {}.{}, the {} tier); persistent mapping {}, clip control {}, vertex storage buffers {}, S3TC {}, BPTC {}, debug output {}", caps_.version, caps_.renderer, caps_.major, caps_.minor, caps_.core43 ? "4.3" : "3.3", caps_.persistent_mapping, caps_.clip_control, caps_.vertex_storage, caps_.s3tc, caps_.bptc, caps_.debug_output);
  return true;
}

DeviceNotice Context::Notice(Driver tier, bool asked) const {
  DeviceNotice notice;
  notice.title = "DeTiP: compatibility renderer";
  const bool core43 = tier == Driver::kOpenGL43;
  const char* why = asked ? "as asked for with --render-driver" : core43 ? "as neither Vulkan nor Direct3D 12 could be used" : "as neither Vulkan, Direct3D 12 nor OpenGL 4.3 could be used";
  std::string lost;
  if (!caps_.vertex_storage) {
    lost += "\n  * Blend shapes are off: the plants' heads do not open and close, and the pinatas' faces keep their modelled shape (no expressions or mouth movement). They read their shapes from storage buffers in the vertex shader, which need OpenGL 4.3 with 8 of them in the vertex stage.";
  }
  if (!caps_.persistent_mapping) {
    lost += "\n  * The vertices built every frame (particles, weather, the interface) and the shader constants are copied into the GPU's memory call by call (glBufferSubData) instead of written straight into it, which needs OpenGL 4.4: the game may run noticeably slower.";
  }
  if (!core43) {
    lost += "\n  * Vertex layouts are set again whenever a draw changes them, as OpenGL 3.3 has no separate vertex formats (4.3): slower again with many models on screen.";
  }
  if (!caps_.clip_control) {
    lost += "\n  * Depth is kept in OpenGL's own range of -1 to 1 rather than Direct3D's 0 to 1 (glClipControl, OpenGL 4.5): a little less precision for surfaces far away.";
  }
  if (!caps_.s3tc) {
    lost += "\n  * The card cannot read BC1 to BC3 compressed textures (EXT_texture_compression_s3tc): most of the game's textures are missing and draw black.";
  }
  if (!caps_.debug_output) {
    lost += "\n  * --render-validation shows no driver messages (KHR_debug).";
  }
  if (!core43) {
    lost += "\n  * There is no compute work: the pinatas' fur stands straight out without its physics (the tips do not sway or trail as the pinata moves). Nor are there indirect draws.";
  }
  if (core43) {
    notice.text = std::string("DeTiP is drawing with OpenGL 4.3, its compatibility renderer, ") + why + ". The game may run slower than on Vulkan or Direct3D 12.";
    if (!lost.empty()) {
      notice.text += "\n\nThis graphics card or its driver also lacks:" + lost;
    }
    notice.text += "\n\nA current driver for the graphics card may bring Vulkan.";
  } else {
    notice.text = std::string("DeTiP is drawing with OpenGL 3.3, its compatibility renderer for older graphics cards, ") + why + ". The game runs and draws everything else, but these do not work or are reduced:" + lost + "\n\nA current driver for the graphics card may bring Vulkan or OpenGL 4.3.";
  }
  return notice;
}

}  // namespace detip::native::render::rhi::gl
