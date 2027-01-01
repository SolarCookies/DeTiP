#include "render/frame/frame_shaders.h"

#include <string>

#include "core/program_folder.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace detip::native::render::frame {

namespace {

std::filesystem::path ProgramFolder() {
#if defined(_WIN32)
  std::wstring path(MAX_PATH, L'\0');
  for (;;) {
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (length == 0) {
      return std::filesystem::current_path();
    }
    if (length < path.size()) {
      path.resize(length);
      return std::filesystem::path(path).parent_path();
    }
    path.resize(path.size() * 2);
  }
#else
  return detip::native::ProgramFolder();
#endif
}

}  // namespace

std::filesystem::path DefaultShaderFolder() {
  return ProgramFolder() / "shaders";
}

}  // namespace detip::native::render::frame
